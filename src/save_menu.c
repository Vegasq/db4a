/* The SDL save library. The file begins with an regular machine state.
 * A small trailer supplies labels without loading the machine to list it. */
#include "save_menu.h"
#include "skirmish.h"
#include "config.h"
#include "m68k.h"
#include "menu_art.h"
#include "menu_mouse.h"
#include "menus.h"
#include "savestate.h"
#include "settings.h"
#include "unit_fields.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#endif

enum { NAME_LEN = 16, ROWS = 4, TOP = 32, STEP = 24 };
typedef struct {
    char magic[4], name[NAME_LEN + 1];
    uint8_t house, mission, in_options;
} Label;

typedef struct {
    char *path;
    Label label;
    time_t modified;
} Entry;

typedef struct {
    Entry *items;
    int count, selected, saving, mission_menu;
    unsigned next;
    const char *error;
    char name[NAME_LEN + 1];
    int editing, replace_text, hover;
} Browser;

const char *quick_path(void) {
    const char *p = cfg("DB4A_STATE");
    return p && *p ? p : "build/state.db4a";
}

static const char *directory(void) {
    const char *p = cfg("DB4A_SAVES");
    return p && *p ? p : "saves";
}

static int newest(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    if (x->modified != y->modified) return x->modified > y->modified ? -1 : 1;
    return strcmp(y->path, x->path);
}

static int read_label(const char *path, Label *label) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = !fseek(f, -(long)sizeof *label, SEEK_END) &&
             fread(label, sizeof *label, 1, f) == 1 && !memcmp(label->magic, "D4SG", 4);
    fclose(f);
    label->name[NAME_LEN] = 0;
    return ok;
}

static void add(Browser *b, const char *path, const char *file, int quick) {
    struct stat st;
    if (stat(path, &st) || !S_ISREG(st.st_mode)) return;
    Entry e = {.modified = st.st_mtime};
    int managed = !quick && read_label(path, &e.label);
    if (!managed) {
        if (b->saving) return; /* Never offer quicksaves or imports for overwrite. */
        e.label = (Label){.house = 255};
        if (quick) strcpy(e.label.name, "QUICKSAVE");
        else {
            size_t n = strrchr(file, '.') - file;
            for (size_t i = 0; i < n && i < NAME_LEN; i++) {
                int c = SDL_toupper((unsigned char)file[i]);
                e.label.name[i] = SDL_isalnum(c) ? c : ' ';
            }
        }
    }
    Entry *items = realloc(b->items, (b->count + 1) * sizeof e);
    if (!items) { b->error = "OUT OF MEMORY"; return; }
    b->items = items;
    e.path = SDL_strdup(path);
    if (!e.path) { b->error = "OUT OF MEMORY"; return; }
    b->items[b->count++] = e;
}

static void scan(Browser *b) {
    const char *dir = directory();
    b->next = 1;
    /* A null path is the New Save row. */
    if (b->saving) {
        b->items = calloc(1, sizeof *b->items);
        if (!b->items) { b->error = "OUT OF MEMORY"; return; }
        b->count = 1;
    } else add(b, quick_path(), NULL, 1);

    DIR *d = opendir(dir);
    if (!d) {
        if (errno != ENOENT) b->error = "CANNOT OPEN SAVE FOLDER";
        return;
    }
    struct dirent *ent;
    while ((ent = readdir(d))) {
        const char *file = ent->d_name, *ext = strrchr(file, '.');
        if (!ext || (SDL_strcasecmp(ext, ".db4a") && SDL_strcasecmp(ext, ".state"))) continue;
        unsigned id;
        int end = 0;
        if (sscanf(file, "game-%6u.db4a%n", &id, &end) == 1 && end && !file[end] && id >= b->next)
            b->next = id + 1;
        char path[4096];
        if (snprintf(path, sizeof path, "%s/%s", dir, file) >= (int)sizeof path) continue;
        if (strcmp(path, quick_path())) add(b, path, file, 0);
    }
    closedir(d);
    if (b->count - b->saving > 1)
        qsort(b->items + b->saving, b->count - b->saving, sizeof *b->items, newest);
}

static int write_game(Browser *b, uint32_t pc, unsigned frames) {
    const char *path = b->items[b->selected].path;
    char temp[4096];
    if (path) {
        if (snprintf(temp, sizeof temp, "%s.tmp", path) >= (int)sizeof temp) return 0;
    } else {
#ifdef _WIN32
        if (_mkdir(directory()) && errno != EEXIST) return 0;
#else
        if (mkdir(directory(), 0700) && errno != EEXIST) return 0;
#endif
        if (b->next > 999999 ||
            snprintf(temp, sizeof temp, "%s/game-%06u.db4a", directory(), b->next) >= (int)sizeof temp ||
            !strcmp(temp, quick_path())) return 0;
    }
    FILE *f = fopen(temp, "wbx");
    if (!f) return 0;
    Label label = {.magic = {'D','4','S','G'}, .house = m68k_read16(PLAYER_HOUSE),
                   .mission = 1 + m68k_read16(0xffc050), .in_options = b->mission_menu};
    if (skirmish.active) label.mission = 0x80 | skirmish.map;
    strcpy(label.name, b->name);
    int ok = !savestate_stream(f, pc, frames) && fwrite(&label, sizeof label, 1, f) == 1;
    if (fclose(f)) ok = 0;
    if (ok && path) {
#ifdef _WIN32
        ok = MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
        ok = !rename(temp, path);
#endif
    }
    if (!ok) remove(temp);
    else printf("game saved to %s (frame %u)\n", path ? path : temp, frames);
    return ok;
}

enum { BLANK = -1, BACK = -2, PREV = -3, NEXT = -4, ACCEPT = -5 };
static uint32_t pixels[224][320];

static void pixel(int x, int y, unsigned rgb) { pixels[y][x] = rgb; }

static int first(const Browser *b) { return b->selected / ROWS * ROWS; }

static int hit(const Browser *b, int x, int y) {
    if ((unsigned)x >= 320 || (unsigned)y >= 224) return BLANK;
    if (y >= 184 && y < 208) {
        if (x >= 12 && x < 124) return BACK;
        if (b->editing) return x >= 168 && x < 312 ? ACCEPT : BLANK;
        if (first(b) && x >= 148 && x < 188) return PREV;
        if (first(b) + ROWS < b->count && x >= 272 && x < 312) return NEXT;
    }
    if (!b->editing && x >= 8 && x < 312 && y >= TOP - 4 && y < TOP - 4 + ROWS * STEP) {
        int row = first(b) + (y - TOP + 4) / STEP;
        if (row < b->count) return row;
    }
    return BLANK;
}

static void draw_entry(const Entry *e, int y, int selected) {
    if (selected) menu_arrow(pixel, 8, y);
    if (!e->path) {
        menu_text(pixel, 28, y + 4, "NEW SAVE", MENU_CYAN);
        return;
    }
    char date[32] = "", details[36] = "";
    struct tm *tm = localtime(&e->modified);
    if (tm) strftime(date, sizeof date, "%Y-%m-%d %H:%M", tm);
    if (e->label.house < 3 && (e->label.mission & 0x80))
        snprintf(details, sizeof details, "%s  SKIRMISH  %s", house_names[e->label.house],
                 skirmish_map_name(e->label.mission & 127));
    else if (e->label.house < 3 && e->label.mission <= 9)
        snprintf(details, sizeof details, "%s  MISSION %u", house_names[e->label.house], e->label.mission);
    menu_text(pixel, 28, y, e->label.name, selected ? MENU_CYAN : MENU_WHITE);
    menu_text(pixel, 176, y, date, MENU_WHITE);
    menu_text(pixel, 28, y + 9, details, MENU_CYAN);
}

static void paint(const Browser *b) {
    menu_background(pixels);
    menu_center(pixel, 160, 12, b->saving ? "SAVE GAME" : "LOAD GAME", MENU_WHITE);
    if (b->editing) {
        const Entry *e = &b->items[b->selected];
        const char *prompt = !b->saving ? "LEAVE THIS GAME AND LOAD" :
                             e->path ? "OVERWRITE SAVED GAME" : "ENTER A NAME";
        menu_center(pixel, 160, 40, prompt, MENU_WHITE);
        if (e->path) draw_entry(e, 60, 0);
        if (b->saving) {
            menu_center(pixel, 160, 96, b->name, MENU_CYAN);
            if (!b->replace_text && strlen(b->name) < NAME_LEN)
                menu_text(pixel, 160 + 4 * (int)strlen(b->name), 96, "<", MENU_WHITE);
        }
        menu_center(pixel, 240, 192, b->saving ? (e->path ? "OVERWRITE" : "SAVE") : "LOAD",
                    b->hover == ACCEPT ? MENU_CYAN : MENU_WHITE);
    } else {
        if (!b->count && !b->error) menu_center(pixel, 160, 72, "NO SAVED GAMES", MENU_WHITE);
        int start = first(b);
        for (int i = start; i < b->count && i < start + ROWS; i++)
            draw_entry(&b->items[i], TOP + STEP * (i - start), i == b->selected);
        if (b->count > ROWS) {
            char page[32];
            snprintf(page, sizeof page, "%d / %d", start / ROWS + 1, (b->count + ROWS - 1) / ROWS);
            menu_center(pixel, 230, 192, page, MENU_WHITE);
            if (start) menu_center(pixel, 168, 192, "<", b->hover == PREV ? MENU_CYAN : MENU_WHITE);
            if (start + ROWS < b->count)
                menu_center(pixel, 292, 192, ">", b->hover == NEXT ? MENU_CYAN : MENU_WHITE);
        }
    }
    if (b->error) menu_center(pixel, 160, 152, b->error, MENU_WHITE);
    menu_center(pixel, 64, 192, b->editing ? "< CANCEL" : "< BACK",
                b->hover == BACK ? MENU_CYAN : MENU_WHITE);
}

static void edit(Browser *b, const char *input) {
    for (; *input; input++) {
        int c = SDL_toupper((unsigned char)*input);
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-')) continue;
        if (b->replace_text) b->name[0] = 0;
        b->replace_text = 0;
        size_t n = strlen(b->name);
        if (n < NAME_LEN && (n || c != ' ')) {
            b->name[n] = c;
            b->name[n+1] = 0;
        }
    }
}

static int keyboard(Browser *b, SDL_Keycode key) {
    b->hover = BLANK;
    if (key == SDLK_ESCAPE) return BACK;
    if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
        return b->editing ? ACCEPT : b->count ? b->selected : BACK;
    if (b->editing) {
        if (b->saving && key == SDLK_BACKSPACE && *b->name) {
            b->name[b->replace_text ? 0 : strlen(b->name)-1] = 0;
            b->replace_text = 0;
        }
    } else {
        if (key == SDLK_UP && b->selected) b->selected--;
        if (key == SDLK_DOWN && b->selected + 1 < b->count) b->selected++;
        if (key == SDLK_LEFT || key == SDLK_PAGEUP) return PREV;
        if (key == SDLK_RIGHT || key == SDLK_PAGEDOWN) return NEXT;
    }
    return BLANK;
}

enum save_result save_dialog(SDL_Renderer *ren, int saving, int mission_menu,
                             int recording, uint32_t *pc, unsigned *frames) {
    Browser b = {.saving = saving, .mission_menu = mission_menu, .hover = BLANK};
    enum save_result result = SAVE_BACK;
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888,
                                         SDL_TEXTUREACCESS_STREAMING, 320, 224);
    if (!tex) { fprintf(stderr, "save menu: %s\n", SDL_GetError()); return result; }
    if (recording && !saving) b.error = "LOAD UNAVAILABLE DURING RECORDING";
    else scan(&b);
    int cursor = SDL_ShowCursor(SDL_QUERY), typing = SDL_IsTextInputActive();
    SDL_ShowCursor(SDL_ENABLE);
    int pressed = BLANK, dirty = 1;
    for (;;) {
        if (dirty) {
            if (display_menu_viewport(ren)) break;
            paint(&b);
            SDL_UpdateTexture(tex, NULL, pixels, sizeof pixels[0]);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, tex, NULL, NULL);
            SDL_RenderPresent(ren);
        }
        SDL_Event e;
        if (!SDL_WaitEvent(&e)) break;
        int action = BLANK;
        dirty = e.type != SDL_MOUSEMOTION || b.hover != hit(&b, e.motion.x, e.motion.y);
        if (e.type == SDL_QUIT) { result = SAVE_QUIT; break; }
        if (e.type == SDL_KEYDOWN && (!e.key.repeat || e.key.keysym.sym == SDLK_BACKSPACE))
            action = keyboard(&b, e.key.keysym.sym);
        if (e.type == SDL_TEXTINPUT && b.editing && saving) {
            b.error = NULL;
            edit(&b, e.text.text);
        }
        if (e.type == SDL_MOUSEMOTION) {
            b.hover = hit(&b, e.motion.x, e.motion.y);
            if (b.hover >= 0) b.selected = b.hover;
        }
        if (e.type == SDL_MOUSEBUTTONDOWN) {
            if (e.button.button == SDL_BUTTON_RIGHT) action = BACK;
            if (e.button.button == SDL_BUTTON_LEFT) pressed = hit(&b, e.button.x, e.button.y);
        }
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            if (pressed == hit(&b, e.button.x, e.button.y)) action = pressed;
            pressed = BLANK;
        }
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            pressed = b.hover = BLANK;
        if (e.type == SDL_MOUSEWHEEL && !b.editing) {
            double steps = wheel_steps(&e.wheel);
            if (steps) action = steps > 0 ? PREV : NEXT;
        }
        menu_mouse_cursor(b.hover != BLANK);
        if (action == BLANK) continue;
        pressed = b.hover = BLANK;
        menu_mouse_cursor(0);
        if (action == BACK) {
            if (!b.editing) break;
            b.editing = 0;
            b.error = NULL;
            continue;
        }
        if (action == PREV || action == NEXT) {
            int page = first(&b) + (action == NEXT ? ROWS : -ROWS);
            if (page >= 0 && page < b.count) b.selected = page;
            continue;
        }
        b.error = NULL;
        if (action >= 0) {
            b.selected = action;
            if (saving || (menus_screen() != MENU_TITLE && menus_screen() != MENU_OPTIONS)) {
                b.editing = b.replace_text = 1;
                if (saving) {
                    if (b.selected) strcpy(b.name, b.items[b.selected].label.name);
                    else snprintf(b.name, sizeof b.name, "GAME %03u", b.next);
                    SDL_StartTextInput();
                }
                continue;
            }
        }
        if (saving) {
            if (!*b.name) { b.error = "ENTER A NAME"; continue; }
            if (!write_game(&b, *pc, *frames)) { b.error = "COULD NOT SAVE GAME"; continue; }
            menu_mouse_saved();
            break;
        }
        Entry *entry = &b.items[b.selected];
        uint32_t frame;
        if (savestate_read(entry->path, pc, &frame)) {
            b.error = "CANNOT LOAD THIS SAVE";
            continue;
        }
        *frames = frame;
        printf("game loaded from %s (frame %u)\n", entry->path, frame);
        result = entry->label.in_options ? SAVE_RESUME_MISSION : SAVE_LOADED;
        break;
    }
    if (!typing && saving) SDL_StopTextInput();
    menu_mouse_cursor(0);
    SDL_ShowCursor(cursor);
    SDL_DestroyTexture(tex);
    for (int i = 0; i < b.count; i++) SDL_free(b.items[i].path);
    free(b.items);
    return result;
}
