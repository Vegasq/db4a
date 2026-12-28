/* Interactive frontend: SDL2 window, input, 49.70 Hz PAL pacing.
 *
 * The headless harness in main.c stays as the batch/diff tool; this is the
 * playable build.
 */
#include "m68k.h"
#include "hal.h"
#include "config.h"
#include "splash.h"
#include "vdp.h"
#include "render.h"
#include "psg.h"
#include "ym2612.h"
#include "savestate.h"
#include "mouse.h"
#include "cursor.h"
#include "buildmenu.h"
#include "menus.h"
#include "skipintro.h"

/* The FM mix peaks well below full scale; lift it to a usable level.
   DB4A_GAIN overrides for anyone who wants it louder or quieter. */
#define AUDIO_GAIN audio_gain
static int audio_gain = 4;
/* Stereo frames of ramp applied after an intro skip lands -- see the landing
   site for why. A second reaches full level long before the player's next
   input matters, and is long enough to read as a fade rather than a glitch. */
#define SKIP_FADE_FRAMES (PSG_RATE)
static unsigned skip_fade;
#include "input.h"
#include "system.h"
#include "invariant.h"
#include "inputlog.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern unsigned long m68k_blocks_run;
extern uint32_t m68k_last_unknown;

/* Default bindings. Kept as a table so remapping is a data change, not a code
   change -- the arrow keys and Z/X/C are only defaults. */
/* Matched on the layout-dependent keycode OR the physical scancode. A keycode
   alone is what the CURRENT layout produces, so on a non-US layout the letter
   keys move and a binding silently stops working -- Z/X/C are exactly the keys
   that shift on QWERTZ and AZERTY. Accepting either means the key labelled Z
   works and so does the key in the US-layout Z position. */
typedef struct {
    SDL_Keycode  key;
    SDL_Scancode scan;
    int          pad;
    const char  *name;
} binding_t;
static binding_t BINDINGS[] = {
    { SDLK_UP,     SDL_SCANCODE_UP,     PAD_UP,    "Up"    },
    { SDLK_DOWN,   SDL_SCANCODE_DOWN,   PAD_DOWN,  "Down"  },
    { SDLK_LEFT,   SDL_SCANCODE_LEFT,   PAD_LEFT,  "Left"  },
    { SDLK_RIGHT,  SDL_SCANCODE_RIGHT,  PAD_RIGHT, "Right" },
    { SDLK_q,      SDL_SCANCODE_Q,      PAD_A,     "A"     },
    { SDLK_w,      SDL_SCANCODE_W,      PAD_B,     "B"     },
    { SDLK_e,      SDL_SCANCODE_E,      PAD_C,     "C"     },
    { SDLK_RETURN, SDL_SCANCODE_RETURN, PAD_START, "Start" },
    /* Alternates. Several, deliberately: Z and C went unrecognised on one
       machine while X on the same row worked, and the cause was never pinned
       down, so no single key is allowed to be the only way to press a button. */
    { SDLK_z,      SDL_SCANCODE_Z,      PAD_A,     "A"     },
    { SDLK_x,      SDL_SCANCODE_X,      PAD_B,     "B"     },
    { SDLK_c,      SDL_SCANCODE_C,      PAD_C,     "C"     },
    { SDLK_SPACE,  SDL_SCANCODE_SPACE,  PAD_A,     "A"     },
    { SDLK_LALT,   SDL_SCANCODE_LALT,   PAD_B,     "B"     },
    { SDLK_LSHIFT, SDL_SCANCODE_LSHIFT, PAD_C,     "C"     },
    { SDLK_TAB,    SDL_SCANCODE_TAB,    PAD_START, "Start" },
};
#define NBINDINGS ((int)(sizeof BINDINGS / sizeof BINDINGS[0]))

static const char *PADNAME[PAD_COUNT] = {
    "up", "down", "left", "right", "a", "b", "c", "start"
};

/* DB4A_KEYS="a=q,b=w,start=space" replaces the default key for those buttons.
   Any button named here drops its built-in bindings entirely, so a key that
   the machine will not deliver can be routed around without a rebuild. */
static void apply_key_overrides(void) {
    const char *spec = cfg("DB4A_KEYS");
    if (!spec) return;
    char buf[512];
    snprintf(buf, sizeof buf, "%s", spec);
    for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
        char *eq = strchr(tok, '=');
        if (!eq) { fprintf(stderr, "DB4A_KEYS: ignoring '%s'\n", tok); continue; }
        *eq = 0;
        while (*tok == ' ') tok++;
        int pad = -1;
        for (int p = 0; p < PAD_COUNT; p++)
            if (SDL_strcasecmp(tok, PADNAME[p]) == 0) pad = p;
        if (pad < 0) { fprintf(stderr, "DB4A_KEYS: unknown button '%s'\n", tok); continue; }
        SDL_Keycode k = SDL_GetKeyFromName(eq + 1);
        if (k == SDLK_UNKNOWN) {
            fprintf(stderr, "DB4A_KEYS: unknown key '%s'\n", eq + 1);
            continue;
        }
        for (int i = 0; i < NBINDINGS; i++)
            if (BINDINGS[i].pad == pad) {          /* clear the defaults */
                BINDINGS[i].key  = SDLK_UNKNOWN;
                BINDINGS[i].scan = SDL_SCANCODE_UNKNOWN;
            }
        for (int i = 0; i < NBINDINGS; i++)
            if (BINDINGS[i].pad == pad) {
                BINDINGS[i].key  = k;
                BINDINGS[i].scan = SDL_GetScancodeFromKey(k);
                break;
            }
        printf("binding %s -> %s\n", PADNAME[pad], SDL_GetKeyName(k));
    }
}

static const struct { SDL_GameControllerButton b; int pad; } GC_MAP[] = {
    { SDL_CONTROLLER_BUTTON_DPAD_UP,    PAD_UP    },
    { SDL_CONTROLLER_BUTTON_DPAD_DOWN,  PAD_DOWN  },
    { SDL_CONTROLLER_BUTTON_DPAD_LEFT,  PAD_LEFT  },
    { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PAD_RIGHT },
    { SDL_CONTROLLER_BUTTON_A,          PAD_A     },
    { SDL_CONTROLLER_BUTTON_B,          PAD_B     },
    { SDL_CONTROLLER_BUTTON_X,          PAD_C     },
    { SDL_CONTROLLER_BUTTON_START,      PAD_START },
};
#define NGC ((int)(sizeof GC_MAP / sizeof GC_MAP[0]))

#ifndef DB4A_LINKED
static uint8_t *load_rom(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return NULL; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc((size_t)n);
    if (fread(d, 1, (size_t)n, f) != (size_t)n) { fclose(f); return NULL; }
    fclose(f); *len = (size_t)n; return d;
}
#endif

/* The view this branch comes up at. 320 is the cartridge's; see the block in
   main() for why the default lives here rather than in render.c. */
#define WIDE_DEFAULT 400

int main(int argc, char **argv) {
#ifdef DB4A_LINKED
    if (argc > 2 || (argc == 2 && (!*argv[1] || argv[1][strspn(argv[1], "0123456789")]))) {
        fprintf(stderr, "usage: %s [scale]\n", argv[0]);
        return 2;
    }
    int scale = argc > 1 ? atoi(argv[1]) : 3;
#else
    if (argc < 2) { fprintf(stderr, "usage: %s <rom> [scale]\n", argv[0]); return 2; }
    int scale = (argc > 2) ? atoi(argv[2]) : 3;

    size_t romlen;
    uint8_t *rom = load_rom(argv[1], &romlen);
    if (!rom) return 1;
#endif
    if (scale < 1) scale = 1;

    /* Widescreen (docs/widescreen.md), ON by default on this branch -- it is
       what remaster is for. `wide = 320` in db4a.conf gives back the
       cartridge's own view, and the cartridge's own 320 pixels are identical
       either way, so that is a real off switch rather than an approximation.
       400 rather than more because it is the width the play-testing and the
       recordings are at; the ceiling is the map itself at FB_W.

       Menus, the mentat and the cutscenes are 320-wide compositions with
       nothing to anchor a wider one, but they do not need excluding here:
       render.c gates the widened strip on the gameplay scene handlers and
       centres the 320 composition everywhere else.

       Read through cfg() so it can live in db4a.conf -- it is a player
       setting. The headless binary deliberately keeps its own getenv AND its
       own 320 default: a stray `wide =` line in a config file must not be able
       to change the size of the frames the comparison tests render, and
       neither must this default. That is why the flip lives here and not in
       render.c's initialiser, which both binaries share. */
    { const char *t = cfg("DB4A_TALL");
      if (t) { int v = atoi(t);
               if (v >= 224 && v <= FB_H) fb_height = v;
               else printf("DB4A_TALL must be 224..%d\n", FB_H); } }
    { const char *w = cfg("DB4A_WIDE");
      fb_width = WIDE_DEFAULT;
      if (w) { int v = atoi(w);
               if (v >= 320 && v <= FB_W) fb_width = v;
               else printf("DB4A_WIDE must be 320..%d, using %d\n", FB_W, fb_width); }
      printf("view: %dx%d window %dx%d%s\n", fb_width, fb_height,
             fb_width * scale, fb_height * scale,
             fb_width == 320 ? " (the cartridge's own)" : "");
      if (fb_width > 320) {
          printf("      widescreen: %d px of extra map on the left during play;\n",
                 fb_width - 320);
          printf("      `wide = 320` in db4a.conf gives back the original view\n");
          /* Say which way the units switch resolved. It changes what the game
             DOES, not just how it looks, so it should not be something you
             have to guess at from the picture.
             getenv, not cfg: widescreen.c reads it that way because it is a
             comparison control rather than a player setting, and a banner that
             consults a different source than the code does is worse than no
             banner. */
          { const char *u = getenv("DB4A_WIDE_UNITS");
            printf("      units in the widened strip: %s\n",
                   (u && atoi(u)) ? "on (widescreen run diverges)"
                                  : "off (identical to a 320 run)"); } } }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1;
    }
    SDL_Window *win = SDL_CreateWindow("Dune: The Battle for Arrakis",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        /* fb_width, NOT FB_W: the latter is the ALLOCATION width (512, enough
           for the widest supported view), so sizing the window from it left a
           fixed 512-wide window on every setting with the real content
           letterboxed inside. */
        fb_width * scale, fb_height * scale, SDL_WINDOW_RESIZABLE);
    /* Fullscreen uses the DESKTOP flavour: it keeps the current display mode
       and scales into it rather than changing the monitor's resolution, so
       there is no mode switch and alt-tab behaves. */
    if (cfg_bool("DB4A_FULLSCREEN", 0))
        SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN_DESKTOP);

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    /* Logical size makes SDL scale and letterbox, so aspect holds at any window
       size or screen shape. It scales FRACTIONALLY though, which on pixel art
       shows as uneven edges -- most obvious in fullscreen, where the factor is
       rarely whole. DB4A_INTEGER=1 restricts it to whole multiples: cleaner,
       at the cost of a wider border.

       fb_width, not FB_W: FB_W is the ALLOCATION width (the widest view we
       support), so sizing from it letterboxes the real content inside a
       permanently 512-wide window. */
    SDL_RenderSetLogicalSize(ren, fb_width, fb_height);
    if (cfg_bool("DB4A_INTEGER", 0)) {
        SDL_RenderSetIntegerScale(ren, SDL_TRUE);
        printf("integer scaling: on\n");
    }
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STREAMING, fb_width, fb_height);

    SDL_GameController *gc = NULL;
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i)) { gc = SDL_GameControllerOpen(i); break; }
    if (gc) printf("gamepad: %s\n", SDL_GameControllerName(gc));

#ifdef DB4A_LINKED
    uint32_t pc = system_reset();
#else
    uint32_t pc = system_reset(rom, romlen);
#endif

    /* Audio is queued rather than pulled from a callback: the emulator already
       produces samples in frame-sized bursts, and queueing keeps all the state
       on this thread. DB4A_MUTE=1 skips opening the device entirely. */
    SDL_AudioDeviceID audio = 0;
    if (!cfg_bool("DB4A_MUTE", 0)) {
        SDL_AudioSpec want, have;
        SDL_zero(want);
        want.freq     = PSG_RATE;
        want.format   = AUDIO_S16SYS;
        want.channels = 2;
        want.samples  = 1024;
        audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (!audio)
            fprintf(stderr, "audio: %s (continuing silent)\n", SDL_GetError());
        else {
            SDL_PauseAudioDevice(audio, 0);
            printf("audio: %d Hz, %d channel(s)\n", have.freq, have.channels);
        }
    }

    { const char *g = cfg("DB4A_GAIN"); if (g) { int n = atoi(g); if (n > 0 && n <= 64) audio_gain = n; } }
    /* Mouse control ON by default on this branch, for the same reason as
       widescreen: opt-in meant most people never saw the thing the branch
       exists for. `mouse = 0` turns it off and hands the cartridge's own
       three-pixels-a-frame cursor back to the keyboard and the pad.

       This also makes the cursor native override (src/cursor.c) the default
       path, because it is gated on mouse control -- see docs/natives.md for
       what that costs at the Z80 interleave. */
    if (cfg_bool("DB4A_MOUSE", 1)) {
        mouse_enable(1);
        menu_enable(1);
        menus_enable(1);
        printf("mouse control: on -- left=A, right=B, middle=C\n");
        printf("               the cursor goes where you point; the outer %d px\n",
               cursor_scroll_band());
        printf("               scroll the map (DB4A_MOUSE_EDGE, DB4A_SCROLL_MAX)\n");
        printf("               `mouse = 0` in db4a.conf turns it off\n");
    } else {
        printf("mouse control: off -- keyboard and pad only, as the cartridge\n");
    }

    skipintro_enable(1);

    apply_key_overrides();
    { /* What the file and the environment actually resolved to, so a player
         editing db4a.conf can see whether it was picked up. */
      const char *st = cfg("DB4A_STATE"), *ky = cfg("DB4A_KEYS");
      printf("settings: gain=%d mute=%s state=%s keys=%s skipintro=%s\n",
             audio_gain, cfg_bool("DB4A_MUTE", 0) ? "yes" : "no",
             st ? st : "build/state.db4a", ky ? ky : "(default)",
             skipintro_armed() ? "yes" : "no"); }
    printf("controls: arrows = D-pad, Q/W/E = A/B/C, Enter = Start, Esc = quit\n");
    printf("          also accepted: Z/X/C, Space = A, Alt = B, Shift = C, Tab = Start\n");
    printf("          remap with DB4A_KEYS=\"a=q,b=w,c=e\"\n");
    printf("          F5 saves a state, F9 loads it (DB4A_STATE sets the path)\n");
    printf("          P pauses, ` or F fast-forwards while held\n");
    if (skipintro_armed())
        printf("          Start skips the intro (skipintro = 0 to sit through it)\n");
    printf("          DB4A_LOG_PAD=1 names every key SDL reports\n");

    /* DB4A_RECORD=<file> captures play; DB4A_REPLAY=<file> plays it back. */
    const char *recpath = getenv("DB4A_RECORD");
    const char *reppath = getenv("DB4A_REPLAY");
    if (recpath) inputlog_record_open(recpath);
    int replaying = reppath ? inputlog_replay_open(reppath) : 0;
    if (replaying && inputlog_replay_has_mouse()) {
        mouse_enable(1); menu_enable(1); menus_enable(1);
        printf("recording contains mouse motion -- steering enabled for replay\n");
    }
    if (replaying)
        printf("replaying -- keyboard input is ignored\n");

    /* Say what this build is before the cartridge's own title appears. Held
       for a few seconds or until a key, and skipped entirely by splash = 0. */
    for (int sf = 0, hold = splash_frames(); sf < hold; sf++) {
        SDL_Event se;
        int skip = 0;
        while (SDL_PollEvent(&se)) {
            if (se.type == SDL_QUIT) { SDL_Quit(); return 0; }
            if (se.type == SDL_KEYDOWN || se.type == SDL_MOUSEBUTTONDOWN ||
                se.type == SDL_CONTROLLERBUTTONDOWN) skip = 1;
        }
        if (skip) break;
        splash_draw((unsigned)sf);
        SDL_UpdateTexture(tex, NULL, FB, FB_W * 3);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        SDL_Delay(20);
    }

    int running = 1;
    unsigned frames = 0;
    uint8_t key_state[PAD_COUNT] = {0};   /* what the keyboard asked for last frame */
    int paused = 0;
    static uint8_t held_scan[SDL_NUM_SCANCODES];   /* for the DB4A_LOG_PAD dump */
    /* Resume a state at startup, so a session can begin mid-mission rather
       than replaying from boot. */
    { const char *lp = getenv("DB4A_LOAD");
      if (lp) { uint32_t npc = 0, nf = 0;
                int r = savestate_read(lp, &npc, &nf);
                if (r == 0) { pc = npc; frames = nf;
                              printf("resumed %s at frame %u\n", lp, nf); }
                else printf("could not load %s (code %d)\n", lp, r); } }

    /* Anchor pacing to the frame we are STARTING from, not to zero. The frame
       delay is computed as t0 + frames/PAL_HZ, so resuming a state at frame
       6001 without this puts the first target two minutes in the future and
       the window sleeps instead of running -- which looks exactly like a
       hang. */
    Uint64 t0 = SDL_GetTicks64() - (Uint64)(frames * 1000.0 / PAL_HZ);
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
                /* Pad state is POLLED once per frame below, not derived from
                   these events. Auto-repeat emits a KEYUP/KEYDOWN pair per
                   repeat: the repeat flag marks the KEYDOWN but NOT the KEYUP,
                   so an event-driven binding released the button mid-hold and
                   never pressed it again -- "A" logged DOWN then immediately up
                   while the key was still held. Polling cannot see repeat at
                   all. Events are still used for quit and for diagnostics. */
                if (e.key.keysym.sym == SDLK_ESCAPE) running = 0;
                if (e.type == SDL_KEYDOWN && !e.key.repeat &&
                    e.key.keysym.sym == SDLK_F11) {
                    Uint32 fs = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                    printf(fs ? "windowed\n" : "fullscreen\n");
                }
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    if (e.key.keysym.sym == SDLK_p) {
                        paused = !paused;
                        printf(paused ? "paused\n" : "resumed\n");
                        if (audio) SDL_ClearQueuedAudio(audio);
                    }
                }
                /* Save states. The cartridge has no SRAM, so without these a
                   mission has to be played in one sitting. Emulation is
                   unaffected either way -- this is convenience, not fidelity. */
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    const char *sp = cfg("DB4A_STATE");
                    if (!sp) sp = "build/state.db4a";
                    if (e.key.keysym.sym == SDLK_F5) {
                        printf(savestate_write(sp, pc, frames) == 0
                               ? "state saved to %s\n" : "could not save to %s\n", sp);
                    } else if (e.key.keysym.sym == SDLK_F9) {
                        uint32_t npc = 0;
                        uint32_t nf = 0;
                        int r = savestate_read(sp, &npc, &nf);
                        if (r == 0) { pc = npc; frames = nf;
                                      t0 = SDL_GetTicks64() - (Uint64)(frames * 1000.0 / PAL_HZ);
                                      printf("state loaded from %s (frame %u)\n", sp, nf); }
                        else printf("could not load %s (%s)\n", sp,
                                    r == -2 ? "not a db4a state, or a different version"
                                            : r == -3 ? "truncated or built by a different binary"
                                                      : "no such file");
                    }
                }
                if (e.type == SDL_KEYDOWN && !e.key.repeat && getenv("DB4A_LOG_PAD")) {
                    int known = 0;
                    for (int i = 0; i < NBINDINGS; i++)
                        if (BINDINGS[i].key  == e.key.keysym.sym ||
                            BINDINGS[i].scan == e.key.keysym.scancode) known = 1;
                    if (!known)
                        fprintf(stderr, "[key] unmapped: sym=%s scancode=%s\n",
                                SDL_GetKeyName(e.key.keysym.sym),
                                SDL_GetScancodeName(e.key.keysym.scancode));
                }
            } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                /* Left is A, right is B, middle is C -- the arrangement a modern
                   RTS player expects, mapped onto the three-button pad. */
                if (mouse_enabled() && !replaying) {
                    int down = (e.type == SDL_MOUSEBUTTONDOWN);
                    int pad = -1;
                    if (e.button.button == SDL_BUTTON_LEFT)   pad = PAD_A;
                    else if (e.button.button == SDL_BUTTON_RIGHT)  pad = PAD_B;
                    else if (e.button.button == SDL_BUTTON_MIDDLE) pad = PAD_C;
                    if (pad >= 0) {
                        pad_set(pad, down);
                        inputlog_record(frames, pad, down);
                    }
                }
            } else if (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) {
                int down = (e.type == SDL_CONTROLLERBUTTONDOWN);
                for (int i = 0; i < NGC; i++)
                    if (GC_MAP[i].b == e.cbutton.button && !replaying) {
                        /* Start belongs to the intro skip while there is an
                           intro left to skip, and to the game after that. */
                        if (GC_MAP[i].pad == PAD_START && down && skipintro_armed()) {
                            skipintro_request();
                            continue;
                        }
                        pad_set(GC_MAP[i].pad, down);
                        inputlog_record(frames, GC_MAP[i].pad, down);
                    }
            }
        }

        /* Sample the real keyboard state for this frame. A key that went up and
           back down within one frame (exactly what auto-repeat does) reads as
           held, which is correct: the user never let go. */
        if (!replaying) {
            int nks = 0;
            const Uint8 *ks = SDL_GetKeyboardState(&nks);
            int want[PAD_COUNT];
            for (int p = 0; p < PAD_COUNT; p++) want[p] = 0;
            /* Walk the keys that are actually down and ask SDL what symbol each
               one produces, rather than guessing which scancode a symbol lives
               on. SDL_GetScancodeFromKey answers that second question and can
               disagree with what the key event reported, which is how a key
               that worked event-driven stopped matching when polled. Matching
               on either the produced symbol or the physical position covers
               every layout. */
            for (int i = 0; i < nks && i < SDL_NUM_SCANCODES; i++) {
                if (!ks[i]) continue;
                SDL_Keycode k = SDL_GetKeyFromScancode((SDL_Scancode)i);
                for (int j = 0; j < NBINDINGS; j++)
                    if (BINDINGS[j].scan == (SDL_Scancode)i || BINDINGS[j].key == k)
                        want[BINDINGS[j].pad] = 1;
            }
            if (getenv("DB4A_LOG_PAD"))
                for (int i = 0; i < nks && i < SDL_NUM_SCANCODES; i++) {
                    if (ks[i] == held_scan[i]) continue;
                    held_scan[i] = ks[i];
                    fprintf(stderr, "[key] %-4s scancode=%s sym=%s\n",
                            ks[i] ? "down" : "up",
                            SDL_GetScancodeName((SDL_Scancode)i),
                            SDL_GetKeyName(SDL_GetKeyFromScancode((SDL_Scancode)i)));
                }
            /* Start skips the intro instead of reaching the cartridge, so the
               press is swallowed: marked as held without pressing the pad. The
               game therefore sees nothing until the player lets go and presses
               again, which is what stops the still-held key from picking START
               GAME the instant the menu appears. */
            if (want[PAD_START] && !key_state[PAD_START] && skipintro_armed()) {
                skipintro_request();
                key_state[PAD_START] = 1;      /* held, as far as the loop below cares */
            }
            for (int p = 0; p < PAD_COUNT; p++)
                if (want[p] != key_state[p]) {
                    key_state[p] = (uint8_t)want[p];
                    pad_set(p, want[p]);
                    inputlog_record(frames, p, want[p]);
                }
        }

        /* Fast-forward while held: skip the frame delay and drop audio rather
           than queue minutes of it. Purely a frontend convenience -- the
           emulation runs exactly the same frames either way. */
        const Uint8 *ks_ff = SDL_GetKeyboardState(NULL);
        int fast = ks_ff[SDL_SCANCODE_GRAVE] || ks_ff[SDL_SCANCODE_F];

        if (paused) { SDL_Delay(16); continue; }


        /* Mouse steering runs after the keyboard has been applied, and only
           when the keyboard is not asking for a direction. The keyboard always
           wins: menus the steering does not recognise -- the construction yard
           build list, for one -- are navigated with the d-pad, and suppressing
           it whenever mouse mode was on made those unusable. */
        /* Hide the system pointer exactly while the game is drawing its own,
           so there is never a second cursor on screen. Menus and cutscenes have
           no game cursor, so the pointer comes back there -- otherwise the
           window looks broken when the mouse does nothing. SDL only hides it
           over our window, so the desktop is unaffected. */
        if (mouse_enabled()) {
            static int keep = -1;
            if (keep < 0) keep = cfg_bool("DB4A_SYSCURSOR", 0);
            int want_hidden = !keep && mouse_steering_active();
            static int hidden = -1;
            if (want_hidden != hidden) {
                hidden = want_hidden;
                SDL_ShowCursor(hidden ? SDL_DISABLE : SDL_ENABLE);
            }
        }

        if (mouse_enabled() && !replaying) {
            const Uint8 *kd = SDL_GetKeyboardState(NULL);
            int kbd_dir = 0;
            for (int i = 0; i < NBINDINGS; i++) {
                int p = BINDINGS[i].pad;
                if (p > PAD_RIGHT) continue;
                SDL_Scancode sc = SDL_GetScancodeFromKey(BINDINGS[i].key);
                if (kd[BINDINGS[i].scan] ||
                    (sc != SDL_SCANCODE_UNKNOWN && kd[sc])) { kbd_dir = 1; break; }
            }
            if (!kbd_dir) {
                int wx, wy;
                SDL_GetMouseState(&wx, &wy);
                float gx = 0, gy = 0;
                SDL_RenderWindowToLogical(ren, wx, wy, &gx, &gy);
                /* The console owns the d-pad while it is open. Running both
                   would have them fight over the same four buttons, and would
                   have mouse_steer writing map-cursor variables underneath a
                   screen that is not the map. */
                /* Both are called unconditionally -- each consumes its own
                   screen probe every frame, and a probe read late reports a
                   stale screen. Each touches the pad only while its own screen
                   is up, so they cannot collide. */
                /* Into GAME coordinates.
                 *
                 * SDL hands back logical coordinates, which span the whole
                 * framebuffer -- 0..399 in widescreen. Every steering routine
                 * works in the cartridge's own 0..319 space, because that is
                 * what the cell layouts and cursor variables are expressed in.
                 * Widescreen draws the picture shifted right by
                 * render_world_offset(), so the two differ by exactly that,
                 * and passing the logical value straight through puts the
                 * pointer in the wrong cell. */
                int px = (int)gx - render_world_offset();
                int py = (int)gy;
                int on_console = buildmenu_steer(px, py);
                int on_menu    = menus_steer(px, py);
                if (!on_console && !on_menu)
                    mouse_steer(px, py);
                /* Recorded in GAME pixels too, so a session recorded at one
                   width replays correctly at another. */
                inputlog_record_mouse(frames, px, py);
            }
        }

        /* Replaying a session that was steered with the pointer. Buttons alone
           bring back the clicks and leave the camera where it started, which
           is why mouse-driven bug reports used to be unreproducible. */
        if (replaying && inputlog_replay_has_mouse()) {
            /* A recorded session that used BOTH pointer and keys must not
               have the pointer win after the player let go of it.
               .
               A pointer position HOLDS between events -- that is what a
               pointer does -- so once the mouse stops moving we keep steering
               to its last position forever. The player, meanwhile, moved on to
               the arrow keys, and steering pins the cursor mid-screen where it
               can never reach the scroll band. The session then replays with
               the camera stuck: artifacts_new_render.txt records a westward
               scroll driven by LEFT held from frame 2911, and the replay went
               east instead.
               .
               The frontend already suppresses steering while a key is held.
               Replay has to do the same against the REPLAYED pad, or a mixed
               session cannot be reproduced at all. */
            extern int pad_dir_held(void);
            int dir_held = pad_dir_held();
            int mx, my;
            if (!dir_held && inputlog_replay_mouse(frames, &mx, &my)) {
                int on_console = buildmenu_steer(mx, my);
                int on_menu    = menus_steer(mx, my);
                if (!on_console && !on_menu) mouse_steer(mx, my);
            }
        }

        if (replaying) inputlog_replay_frame(frames);
        /* Before stepping, and unconditionally: this is what consumes the
           title-menu probe, so it has to run every frame, not only when a skip
           is pending. It advances `frames` by however many it simulated, which
           keeps a recording made across a skip replayable frame for frame. */
        { unsigned before = frames;
          pc = skipintro_step(pc, &frames);
          if (frames != before) {
              /* The pacing deadline is measured from t0 in frames, so a jump
                 of 2000-odd would put the next target 40 seconds out and the
                 loop would sleep through it. Rebase onto the frame we landed
                 on, and drop the audio already handed to the device -- it is
                 the last quarter-second of the intro. */
              t0 = SDL_GetTicks64() - (Uint64)(frames * 1000.0 / PAL_HZ);
              if (audio) SDL_ClearQueuedAudio(audio);
              /* The soundtrack is part of the fast-forwarded state, so the piece
                 scoring the title sequence is joined 43-odd seconds in: whatever
                 was playing at the press cuts to silence for the 0.7 s the skip
                 takes, then the theme snaps back mid-phrase at full mix, with
                 notes keyed during the skipped span entering without their
                 attacks.
                 .
                 The music itself is provably right -- capture a skipped run and
                 an unattended one and the samples after the landing are
                 bit-identical, prefix and suffix accounting for every byte -- so
                 this belongs in the output stage and not in the emulation.
                 Ramping the mix in also removes the step-click where the new
                 stream starts at a non-zero sample. */
              skip_fade = SKIP_FADE_FRAMES;
          } }
        pc = system_frame(pc);
        if (m68k_last_unknown) {
            fprintf(stderr, "no block for PC %06X -- stopping\n", m68k_last_unknown);
            running = 0;
        }

        /* Drain the chip into the device. If the queue runs long -- the
           window was dragged, or a frame took too long -- drop the backlog
           rather than let latency grow without bound. */
        if (audio) {
            /* Mix both chips, same as the headless WAV path. The YM2612 is
               stereo with per-channel panning; the PSG is mono and goes to
               both sides. Reading only the PSG -- which this did at first --
               plays silence, because Dune mutes it and drives everything
               through the FM chip. */
            static unsigned long audio_clears, audio_truncations;
            int16_t ybuf[8192], pbuf[4096], mix[8192];
            size_t yn = ym_read_samples(ybuf, 8192);
            size_t pn = psg_read_samples(pbuf, 4096);
            size_t frames_out = yn / 2;
            if (pn > frames_out) frames_out = pn;
            if (frames_out > 4096) frames_out = 4096;
            for (size_t i = 0; i < frames_out; i++) {
                int32_t l = (i * 2 + 1 < yn) ? ybuf[i * 2]     : 0;
                int32_t r = (i * 2 + 1 < yn) ? ybuf[i * 2 + 1] : 0;
                int32_t p = (i < pn) ? pbuf[i] : 0;
                l = (l + p) * AUDIO_GAIN;
                r = (r + p) * AUDIO_GAIN;
                if (skip_fade) {            /* ramp up after an intro skip */
                    unsigned done = SKIP_FADE_FRAMES - skip_fade;
                    l = (int32_t)((int64_t)l * done / SKIP_FADE_FRAMES);
                    r = (int32_t)((int64_t)r * done / SKIP_FADE_FRAMES);
                    skip_fade--;
                }
                if (l >  32767) l =  32767;
                if (l < -32768) l = -32768;
                if (r >  32767) r =  32767;
                if (r < -32768) r = -32768;
                mix[i * 2]     = (int16_t)l;
                mix[i * 2 + 1] = (int16_t)r;
            }
            if (frames_out && !fast)
                SDL_QueueAudio(audio, mix, (Uint32)(frames_out * 2 * sizeof mix[0]));
            if (getenv("DB4A_LOG_AUDIO")) {
                static unsigned long tot, calls;
                tot += frames_out; calls++;
                if ((calls % 100) == 0)
                    fprintf(stderr, "[audio] %lu samples over %lu frames (%.1f/frame), "
                            "queue=%u B, pending ym=%zu psg=%zu, clears=%lu trunc=%lu\n",
                            tot, calls, (double)tot / calls, SDL_GetQueuedAudioSize(audio),
                            ym_available(), psg_available(), audio_clears, audio_truncations);
            }
            /* Drop a backlog rather than let latency grow without bound. */
            if (SDL_GetQueuedAudioSize(audio) > PSG_RATE * 2 * sizeof(int16_t) / 4) {
                audio_clears++;
                SDL_ClearQueuedAudio(audio);
            }
            if (frames_out >= 4096) audio_truncations++;
        }

        render_frame();
        SDL_UpdateTexture(tex, NULL, FB, FB_W * 3);   /* pitch is the allocation */
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        frames++;

        /* Pace to PAL rate when vsync is not doing it for us. */
        /* PAL is 49.7015 Hz, not 50: pacing at 50 runs the game 0.6% fast. */
        Uint64 target = fast ? 0 : t0 + (Uint64)(frames * 1000.0 / PAL_HZ);
        Uint64 now = SDL_GetTicks64();
        if (now < target) SDL_Delay((Uint32)(target - now));
    }

    inputlog_record_close();
    printf("ran %u frames, %lu blocks\n", frames, m68k_blocks_run);
    invariant_report();
    pad_report();
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
