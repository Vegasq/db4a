/* Interactive frontend: SDL2 window, input, 49.70 Hz PAL pacing.
 *
 * The headless harness in main.c stays as the batch/diff tool; this is the
 * playable build.
 */
#include "m68k.h"
#include "hal.h"
#include "frame_clock.h"
#include "config.h"
#include "splash.h"
#include "settings.h"
#include "vdp.h"
#include "render.h"
#include "psg.h"
#include "ym2612.h"
#include "savestate.h"
#include "save_menu.h"
#include "battle.h"
#include "mouse.h"
#include "battle_mouse.h"
#include "cursor.h"
#include "buildmenu.h"
#include "menus.h"
#include "menu_mouse.h"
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
static Uint8 custom_binding[PAD_COUNT];

static int custom_key(const SDL_Event *e) {
    if (e->type != SDL_KEYDOWN) return 0;
    for (int i = 0; i < NBINDINGS; i++) {
        const binding_t *b = &BINDINGS[i];
        if (custom_binding[b->pad] && b->key != SDLK_UNKNOWN &&
            (b->key == e->key.keysym.sym || b->scan == e->key.keysym.scancode)) return 1;
    }
    return 0;
}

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
                custom_binding[pad] = 1;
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

/* Legacy width for fixed-scale, recorded and keyboard-only sessions. */
#define WIDE_DEFAULT 400

static void reset_audio(SDL_AudioDeviceID audio) {
    if (!audio) return;
    SDL_PauseAudioDevice(audio, 1);
    SDL_ClearQueuedAudio(audio);
}

int main(int argc, char **argv) {
#ifdef DB4A_LINKED
    if (argc > 2 || (argc == 2 && (!*argv[1] || argv[1][strspn(argv[1], "0123456789")]))) {
        fprintf(stderr, "usage: %s [scale]\n", argv[0]);
        return 2;
    }
    int explicit_scale = argc > 1;
    int scale = explicit_scale ? atoi(argv[1]) : 3;
#else
    if (argc < 2) { fprintf(stderr, "usage: %s <rom> [scale]\n", argv[0]); return 2; }
    int explicit_scale = argc > 2;
    int scale = explicit_scale ? atoi(argv[2]) : 3;

    size_t romlen;
    uint8_t *rom = load_rom(argv[1], &romlen);
    if (!rom) return 1;
#endif
    if (scale < 1) scale = 1;
    if (scale > 32) scale = 32;

    /* Give a new mouse session room to zoom both ways. Keep the
       original view for explicit sizes, scales and recorded input. */
    int default_zoom = !cfg("DB4A_TALL") && !cfg("DB4A_WIDE") &&
                       !getenv("DB4A_REPLAY") && !getenv("DB4A_RECORD") &&
                       !explicit_scale && cfg_bool("DB4A_MOUSE", 1);
    if (default_zoom) {
        fb_height = MAP_HEIGHT_100;
        scale = 2;  /* keep the initial window at 1200 by 672 */
    }
    { const char *t = cfg("DB4A_TALL");
      if (t) { int v = atoi(t);
               if (v >= 224 && v <= FB_H) fb_height = v;
               else printf("DB4A_TALL must be 224..%d\n", FB_H); } }
    { const char *w = cfg("DB4A_WIDE");
      fb_width = default_zoom ? 600 : WIDE_DEFAULT;
      if (w) { int v = atoi(w);
               if (v >= 320 && v <= FB_W) fb_width = v;
               else printf("DB4A_WIDE must be 320..%d, using %d\n", FB_W, fb_width); }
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
    int width, height;
    settings_window_size(scale, explicit_scale, &width, &height);
    printf("view: %dx%d window %dx%d\n", fb_width, fb_height, width, height);
    SDL_Window *win = SDL_CreateWindow("Dune: The Battle for Arrakis",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, SDL_WINDOW_RESIZABLE);
    if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); SDL_Quit(); return 1; }
    /* Fullscreen uses the DESKTOP flavour: it keeps the current display mode
       and scales into it rather than changing the monitor's resolution, so
       there is no mode switch and alt-tab behaves. */
    if (cfg_bool("DB4A_FULLSCREEN", 0) && settings_fullscreen(win, 1))
        fprintf(stderr, "fullscreen: %s\n", SDL_GetError());

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "renderer: %s\n", SDL_GetError()); SDL_Quit(); return 1; }
    /* The first screen is always the splash or a menu. */
    SDL_RenderSetLogicalSize(ren, 320, 224);
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STREAMING, FB_W, FB_H);

    if (!tex) { fprintf(stderr, "texture: %s\n", SDL_GetError()); SDL_Quit(); return 1; }
    if (display_init_hud(ren)) {
        fprintf(stderr, "HUD texture: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    display_upload(tex);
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
    Uint32 audio_block = 0;
    unsigned long skipped_pictures = 0;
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
            /* Start playback only once we have a small cushion for vsync. */
            audio_block = have.size;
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
        menus_enable(1);
        printf("mouse control: left selects, drag selects a group, right moves or attacks\n");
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
    printf("controls: arrows = D-pad, Q/W/E = A/B/C, Enter = Start, Esc = menu / back\n");
    printf("          also accepted: Z/X/C, Space = A, Alt = B, Tab = Start\n");
    printf("          Battle: Shift adds or queues, Ctrl+number sets a group, A attack-moves, S stops\n");
    printf("          remap with DB4A_KEYS=\"a=q,b=w,c=e\"\n");
    printf("          F5 saves a state, F8 loads it (DB4A_STATE sets the path)\n");
    printf("          Mouse wheel zooms the battlefield\n");
    printf("          F6 opens Save Game, F7 opens Load Game\n");
    printf("          F9 opens settings, F11 toggles fullscreen\n");
    printf("          P pauses, ` or F fast-forwards while held\n");
    if (skipintro_armed())
        printf("          Click or press Start to skip the intro (skipintro = 0 to sit through it)\n");
    printf("          DB4A_LOG_PAD=1 names every key SDL reports\n");

    /* DB4A_RECORD=<file> captures play; DB4A_REPLAY=<file> plays it back. */
    const char *recpath = getenv("DB4A_RECORD");
    const char *reppath = getenv("DB4A_REPLAY");
    if (recpath) inputlog_record_open(recpath);
    int replaying = reppath ? inputlog_replay_open(reppath) : 0;
    if (replaying && inputlog_replay_has_mouse()) {
        mouse_enable(1); menus_enable(1);
        printf("recording contains mouse motion -- steering enabled for replay\n");
    }
    if (replaying)
        printf("replaying -- keyboard input is ignored\n");

    /* Say what this build is before the cartridge's own title appears. Held
       for a few seconds or until a key, and skipped entirely by splash = 0. */
    int dialog = 0;
    for (int sf = 0, hold = splash_frames(); sf < hold; sf++) {
        SDL_Event se;
        int skip = 0;
        while (SDL_PollEvent(&se)) {
            if (se.type == SDL_QUIT) { SDL_Quit(); return 0; }
            if (se.type == SDL_MOUSEBUTTONDOWN && !replaying && mouse_enabled())
                skipintro_request();
            if (se.type == SDL_KEYDOWN && !se.key.repeat &&
                (se.key.keysym.sym == SDLK_F9 || se.key.keysym.sym == SDLK_ESCAPE)) {
                dialog = se.key.keysym.sym == SDLK_F9 ? MENU_DISPLAY : MENU_PAUSE;
                skip = 1;
                break;
            }
            if (se.type == SDL_KEYDOWN || se.type == SDL_MOUSEBUTTONDOWN ||
                se.type == SDL_CONTROLLERBUTTONDOWN) skip = 1;
        }
        if (skip) break;
        splash_draw((unsigned)sf);
        display_upload(tex);
        display_game(ren, tex);
        SDL_RenderPresent(ren);
        SDL_Delay(20);
    }

    int running = 1;
    unsigned frames = 0;
    uint8_t key_state[PAD_COUNT] = {0};   /* keyboard and mouse last frame */
    int paused = 0;
    Uint8 blocked[SDL_NUM_SCANCODES] = {0};
    static uint8_t held_scan[SDL_NUM_SCANCODES];   /* for the DB4A_LOG_PAD dump */
    /* Resume a state at startup, so a session can begin mid-mission rather
       than replaying from boot. */
    { const char *lp = getenv("DB4A_LOAD");
      if (lp) { uint32_t npc = 0, nf = 0;
                int r = savestate_read(lp, &npc, &nf);
                if (r == 0) { pc = npc; frames = nf; skipintro_resume(frames);
                              printf("resumed %s at frame %u\n", lp, nf); }
                else printf("could not load %s (code %d)\n", lp, r); } }

    /* A loaded mission still has the previous view's camera limits.
       Fit it before the first input poll overwrites those limits. */
    if (!replaying && !recpath) display_fit_map(ren);

    double deadline = SDL_GetTicks64();
    double draw_ms = 0;
    double last_present = deadline;
    int was_fast = 0;
    /* The title reads its controller every other frame. Keep fast taps
       visible through that poll, even when 4K presentation took longer
       than the physical press. Live input only, before recording. */
    Uint8 pulse[PAD_COUNT] = {0}, mouse_down[PAD_COUNT] = {0};
    while (running) {
        double zoom_steps = 0;
        SDL_Event e;
        while (!dialog && SDL_PollEvent(&e)) {
            /* Only the press starts a menu gesture. Swallow it here even
             * when the pointer is already over a title button. */
            if (!replaying && !paused && mouse_enabled() && skipintro_armed() &&
                e.type == SDL_MOUSEBUTTONDOWN) {
                skipintro_request();
                continue;
            }
            if (!replaying && !paused &&
                (menu_mouse_event(ren, &e, frames, &dialog) ||
                 (!custom_key(&e) && battle_mouse_event(ren, &e, frames)))) {
                /* Consumed hotkeys must also bypass held-key pad polling. */
                if (e.type == SDL_KEYDOWN) blocked[e.key.keysym.scancode] = 1;
                continue;
            }
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
                /* Poll held keys below to avoid false releases on repeat.
                   Only a physical press should start a new pulse. */
                if (e.type == SDL_KEYUP) blocked[e.key.keysym.scancode] = 0;
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    if (e.key.keysym.sym == SDLK_ESCAPE) {
                        blocked[e.key.keysym.scancode] = 1;
                        dialog = replaying || paused ? MENU_PAUSE : menu_escape(frames);
                        continue;
                    }
                    for (int i = 0; i < NBINDINGS; i++)
                        if (BINDINGS[i].key == e.key.keysym.sym ||
                            BINDINGS[i].scan == e.key.keysym.scancode)
                            pulse[BINDINGS[i].pad] = 2;
                    if (e.key.keysym.sym == SDLK_F9) { dialog = MENU_DISPLAY; break; }
                }
                if (e.type == SDL_KEYDOWN && !e.key.repeat &&
                    e.key.keysym.sym == SDLK_F11) {
                    int fs = settings_is_fullscreen(win);
                    if (settings_fullscreen(win, !fs))
                        fprintf(stderr, "fullscreen: %s\n", SDL_GetError());
                    else printf(fs ? "windowed\n" : "fullscreen\n");
                }
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    if (e.key.keysym.sym == SDLK_p) {
                        battle_mouse_cancel();
                        menu_mouse_cancel();
                        paused = !paused;
                        deadline = SDL_GetTicks64();
                        printf(paused ? "paused\n" : "resumed\n");
                        reset_audio(audio);
                    }
                }
                /* Save states. The cartridge has no SRAM, so without these a
                   mission has to be played in one sitting. Emulation is
                   unaffected either way -- this is convenience, not fidelity. */
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    const char *sp = quick_path();
                    if (!replaying && e.key.keysym.sym == SDLK_F6 &&
                        (battle_active() || (menus_ready() && menus_screen() == MENU_MISSION))) {
                        dialog = MENU_SAVE;
                        break;
                    }
                    if (!replaying && e.key.keysym.sym == SDLK_F7) {
                        dialog = MENU_LOAD;
                        break;
                    }
                    if (e.key.keysym.sym == SDLK_F5) {
                        printf(savestate_write(sp, pc, frames) == 0
                               ? "state saved to %s\n" : "could not save to %s\n", sp);
                    } else if (e.key.keysym.sym == SDLK_F8) {
                        uint32_t npc = 0;
                        uint32_t nf = 0;
                        int r = savestate_read(sp, &npc, &nf);
                        if (r == 0) { battle_mouse_cancel(); menu_mouse_cancel(); menus_close(); pc = npc; frames = nf;
                                      skipintro_resume(frames);
                                      if (!replaying && !recpath) display_fit_map(ren);
                                      deadline = SDL_GetTicks64();
                                      reset_audio(audio);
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
            } else if (e.type == SDL_MOUSEWHEEL) {
                if (!replaying && !recpath && mouse_steering_active() && !buildmenu_open())
                    zoom_steps += wheel_steps(&e.wheel);
            } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                /* Placement, special targeting and noninteractive pages use pad actions. */
                if (mouse_enabled() && !replaying) {
                    int down = (e.type == SDL_MOUSEBUTTONDOWN);
                    if (down && paused) continue;
                    int w, h;
                    SDL_RenderGetLogicalSize(ren, &w, &h);
                    if (down && (e.button.x < 0 || e.button.y < 0 ||
                                 e.button.x >= w || e.button.y >= h)) continue;
                    int pad = -1;
                    if (e.button.button == SDL_BUTTON_LEFT)   pad = PAD_A;
                    else if (e.button.button == SDL_BUTTON_RIGHT)  pad = PAD_B;
                    else if (e.button.button == SDL_BUTTON_MIDDLE) pad = PAD_C;
                    if (pad >= 0) {
                        mouse_down[pad] = down;
                        if (down) pulse[pad] = 2;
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

        if (!running || dialog == MENU_EXIT) break;
        if (dialog) {
            battle_mouse_cancel();
            menu_mouse_cancel();
            memset(pulse, 0, sizeof pulse);
            memset(mouse_down, 0, sizeof mouse_down);
            reset_audio(audio);
            /* The dialog consumes releases from all devices. Release live
               buttons now, while preserving the replay's own held inputs. */
            if (!replaying) {
                for (int i = 0; i < PAD_COUNT; i++) {
                    if (pad_pressed(i)) inputlog_record(frames, i, 0);
                    pad_set(i, 0);
                }
                memset(key_state, 0, sizeof key_state);
            }
            if (dialog == MENU_PAUSE) {
                running = pause_dialog(ren);
                display_game(ren, tex);
                SDL_RenderPresent(ren);
            } else if (dialog == MENU_DISPLAY) {
                running = settings_dialog(win, ren, tex, replaying || recpath != NULL);
            } else if (dialog == MENU_SKIRMISH) {
                running = skirmish_dialog(ren, frames);
                display_game(ren, tex);
                SDL_RenderPresent(ren);
            } else {
                enum save_result result = save_dialog(ren, dialog == MENU_SAVE,
                    menus_screen() == MENU_MISSION, recpath != NULL, &pc, &frames);
                running = result != SAVE_QUIT;
                if (result == SAVE_LOADED || result == SAVE_RESUME_MISSION) {
                    menus_close();
                    paused = 0;
                    skip_fade = 0;
                    skipintro_resume(frames);
                    /* Resume through the game's normal Options exit. Its
                     * return stack restores the battlefield and palette. */
                    if (result == SAVE_RESUME_MISSION) {
                        menus_open(MENU_MISSION);
                        menus_queue(MENU_BACK, 160, 196);
                    }
                    if (!replaying && !recpath) display_fit_map(ren);
                    display_frame(ren, tex);
                }
                display_game(ren, tex);
                SDL_RenderPresent(ren);
            }
            dialog = 0;
            /* A held Enter must not skip the intro or issue a command. */
            int count;
            const Uint8 *down = SDL_GetKeyboardState(&count);
            memcpy(blocked, down, SDL_min(count, SDL_NUM_SCANCODES));
            deadline = SDL_GetTicks64();
            continue;
        }

        /* Sample the real keyboard state for this frame. A key that went up and
           back down within one frame (exactly what auto-repeat does) reads as
           held, which is correct: the user never let go. */
        if (!replaying) {
            int nks = 0;
            const Uint8 *ks = SDL_GetKeyboardState(&nks);
            int want[PAD_COUNT];
            for (int p = 0; p < PAD_COUNT; p++) {
                want[p] = mouse_down[p] || pulse[p];
                if (pulse[p]) pulse[p]--;
            }
            /* Walk the keys that are actually down and ask SDL what symbol each
               one produces, rather than guessing which scancode a symbol lives
               on. SDL_GetScancodeFromKey answers that second question and can
               disagree with what the key event reported, which is how a key
               that worked event-driven stopped matching when polled. Matching
               on either the produced symbol or the physical position covers
               every layout. */
            for (int i = 0; i < nks && i < SDL_NUM_SCANCODES; i++) {
                if (!ks[i]) { blocked[i] = 0; continue; }
                if (blocked[i]) continue;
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
        int fast = (ks_ff[SDL_SCANCODE_GRAVE] && !blocked[SDL_SCANCODE_GRAVE]) ||
                   (ks_ff[SDL_SCANCODE_F] && !blocked[SDL_SCANCODE_F]);

        if (paused) { SDL_Delay(16); continue; }
        if (fast != was_fast) {
            reset_audio(audio);
            deadline = SDL_GetTicks64();
            was_fast = fast;
        }

        /* SDL events are logical already. Polled positions are window
           coordinates and must use the exact same viewport as presentation. */
        int wx, wy, px, py;
        SDL_GetMouseState(&wx, &wy);
        if (zoom_steps) display_zoom(ren, wx, wy, zoom_steps);
        int inside = display_pointer(ren, wx, wy, &px, &py);
        int on_button = !replaying && menu_mouse_hover(ren, wx, wy, px, py);
        if (mouse_enabled()) {
            static int keep = -1;
            if (keep < 0) keep = cfg_bool("DB4A_SYSCURSOR", 0);
            int want_hidden = inside && !keep && !on_button && !menus_screen() && mouse_steering_active();
            static int hidden = -1;
            if (want_hidden != hidden) {
                hidden = want_hidden;
                SDL_ShowCursor(hidden ? SDL_DISABLE : SDL_ENABLE);
            }
        }

        if (mouse_enabled() && !replaying) {
            int kbd_dir = key_state[PAD_UP] || key_state[PAD_DOWN] ||
                          key_state[PAD_LEFT] || key_state[PAD_RIGHT];
            if (!kbd_dir && !on_button) {
                if (!menus_steer(px, py) && inside) mouse_steer(px, py);
                /* Recorded in GAME pixels too, so a session recorded at one
                   width replays correctly at another. */
                if (inside || menus_screen()) inputlog_record_mouse(frames, px, py);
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
                if (!menus_steer(mx, my)) mouse_steer(mx, my);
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
              deadline = SDL_GetTicks64();
              reset_audio(audio);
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
        Uint32 queued = 0;
        unsigned reserve = audio_reserve(draw_ms, audio_block);
        if (audio) {
            /* Mix both chips, same as the headless WAV path. The YM2612 is
               stereo with per-channel panning; the PSG is mono and goes to
               both sides. Reading only the PSG -- which this did at first --
               plays silence, because Dune mutes it and drives everything
               through the FM chip. */
            static unsigned long audio_clears, audio_truncations, empty;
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
            if (frames_out && !fast) {
                Uint32 bytes = (Uint32)(frames_out * 2 * sizeof mix[0]);
                SDL_QueueAudio(audio, mix, bytes);
                queued = SDL_GetQueuedAudioSize(audio);
                if (SDL_GetAudioDeviceStatus(audio) == SDL_AUDIO_PAUSED) {
                    if (queued >= reserve + 2 * audio_block) SDL_PauseAudioDevice(audio, 0);
                } else if (queued <= bytes) empty++;
            }
            if (getenv("DB4A_LOG_AUDIO")) {
                static unsigned long tot, calls;
                tot += frames_out; calls++;
                if ((calls % 100) == 0)
                    fprintf(stderr, "[audio] %lu samples over %lu frames (%.1f/frame), "
                            "queue=%u B, pending ym=%zu psg=%zu, clears=%lu trunc=%lu skipped=%lu empty=%lu view=%dx%d\n",
                            tot, calls, (double)tot / calls, queued,
                            ym_available(), psg_available(), audio_clears, audio_truncations,
                            skipped_pictures, empty, fb_width, fb_height);
            }
            /* Drop a backlog rather than let latency grow without bound. */
            if (queued > reserve + PSG_RATE * 2 * sizeof(int16_t) / 4) {
                audio_clears++;
                reset_audio(audio);
                queued = 0;
            }
            if (frames_out >= 4096) audio_truncations++;
        }

        if (!replaying && !recpath) display_fit_map(ren);
        /* A slow render or vsync must never cost a simulation or audio tick. */
        double start = SDL_GetTicks64();
        /* Keep the UI responsive even if simulation alone is too slow
         * to refill the audio reserve. */
        if (fast || frame_due_for_display(&deadline, start, queued, audio_block, reserve) ||
            start - last_present >= 500) {
            display_frame(ren, tex);
            display_game(ren, tex);
            battle_mouse_draw(ren);
            SDL_RenderPresent(ren);
            /* Cover slow swaps immediately, then lower latency as they improve. */
            last_present = SDL_GetTicks64();
            double elapsed = last_present - start;
            draw_ms = SDL_max(draw_ms * 0.9, SDL_min(elapsed, 500.0));
        } else {
            render_prepare();
            skipped_pictures++;
        }
        frames++;
        double wait = deadline - SDL_GetTicks64();
        if (!fast && wait >= 1) SDL_Delay((Uint32)wait);
    }

    inputlog_record_close();
    printf("ran %u frames, %lu blocks\n", frames, m68k_blocks_run);
    invariant_report();
    pad_report();
    menu_mouse_close();
    display_close_hud();
    SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
