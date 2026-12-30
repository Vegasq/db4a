/* SDL supplies logical coordinates for events. Keep both ends in world
 * space so an edge scroll during a drag moves the box with the terrain. */
#include "battle_mouse.h"
#include "battle.h"
#include "inputlog.h"
#include "render.h"

static struct {
    int held, dragging, press_x, press_y, add, same;
    struct map_point start, end;
} drag;

static int targeting, last_group = -1;
static Uint32 last_press;
static struct map_point marker;
static Uint32 marked_at;
static int marked, hostile;

void battle_mouse_cancel(void) {
    drag.held = drag.dragging = targeting = marked = 0;
    last_group = -1;
}

static struct map_point origin(void) {
    struct map_point p = battle_origin();
    p.x -= render_world_offset();
    return p;
}

static struct map_point world(int x, int y) {
    struct map_point p = origin();
    p.x += SDL_clamp(x, 0, fb_width - 1);
    p.y += SDL_clamp(y, 0, fb_height - 1);
    return p;
}

static void motion(SDL_Renderer *ren, int x, int y) {
    drag.end = world(x, y);
    /* Allow five window pixels of hand jitter, independent of map zoom. */
    int wx, wy;
    SDL_RenderLogicalToWindow(ren, x, y, &wx, &wy);
    if (abs(wx - drag.press_x) >= 5 || abs(wy - drag.press_y) >= 5) drag.dragging = 1;
}

static void submit(unsigned frame, enum battle_action action, struct map_point a,
                   struct map_point b) {
    struct battle_event e = {action, a.x, a.y, b.x, b.y};
    battle_queue(e);
    inputlog_record_battle(frame, e);
    if (action == ORDER_AT || action == ATTACK_MOVE || action == QUEUE_ORDER || action == QUEUE_ATTACK) {
        marker = a;
        marked_at = SDL_GetTicks();
        marked = 1;
        hostile = action == ATTACK_MOVE || action == QUEUE_ATTACK;
    }
}

static int shortcut(const SDL_KeyboardEvent *key, unsigned frame) {
    SDL_Keycode k = key->keysym.sym;
    SDL_Scancode sc = key->keysym.scancode;
    int mod = key->keysym.mod;
    if (k == SDLK_LSHIFT || k == SDLK_RSHIFT) return 1;
    if (key->repeat || (mod & (KMOD_ALT | KMOD_GUI))) return 0;
    struct map_point p = {0};
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0) {
        p.x = (sc - SDL_SCANCODE_1 + 1) % 10;
        enum battle_action action = mod & KMOD_CTRL ? SET_GROUP :
            mod & KMOD_SHIFT ? ADD_GROUP : RECALL_GROUP;
        if (action == RECALL_GROUP && last_group == p.x && key->timestamp - last_press <= 350)
            action = CENTER_GROUP;
        last_group = action == RECALL_GROUP ? p.x : -1;
        last_press = key->timestamp;
        drag.held = drag.dragging = targeting = 0;
        submit(frame, action, p, p);
        return 1;
    }
    if (mod & KMOD_CTRL) return 0;
    if (k == SDLK_ESCAPE && (targeting || drag.held)) {
        battle_mouse_cancel();
        return 1;
    }
    if (k != SDLK_a && k != SDLK_s && k != SDLK_F2) return 0;
    battle_mouse_cancel();
    if (k == SDLK_a) targeting = 1;
    else submit(frame, k == SDLK_F2 ? SELECT_ARMY : STOP_UNITS, p, p);
    return 1;
}

int battle_mouse_event(SDL_Renderer *ren, const SDL_Event *e, unsigned frame) {
    if (e->type == SDL_WINDOWEVENT && e->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
        battle_mouse_cancel();
    if (!battle_active()) {
        battle_mouse_cancel();
        return 0;
    }
    if (e->type == SDL_KEYDOWN) return shortcut(&e->key, frame);
    if (e->type == SDL_MOUSEWHEEL && drag.held) return 1;
    if (e->type == SDL_MOUSEMOTION && drag.held) {
        motion(ren, e->motion.x, e->motion.y);
        return 1;
    }
    if (e->type != SDL_MOUSEBUTTONDOWN && e->type != SDL_MOUSEBUTTONUP) return 0;
    const SDL_MouseButtonEvent *b = &e->button;
    if (b->button != SDL_BUTTON_LEFT && b->button != SDL_BUTTON_RIGHT) return 0;
    if (e->type == SDL_MOUSEBUTTONUP) {
        if (b->button != SDL_BUTTON_LEFT || !drag.held) return 0;
        motion(ren, b->x, b->y);
        enum battle_action action = drag.dragging ? (drag.add ? ADD_BOX : BOX_SELECT) :
            drag.same ? (drag.add ? ADD_TYPE : PICK_TYPE) : (drag.add ? TOGGLE_UNIT : PICK);
        submit(frame, action, drag.start, drag.dragging ? drag.end : drag.start);
        drag.held = drag.dragging = 0;
        return 1;
    }
    if (b->x < 0 || b->y < 0 || b->x >= fb_width || b->y >= fb_height) return 1;
    struct map_point p = world(b->x, b->y);
    int mod = SDL_GetModState();
    last_group = -1;
    if (b->button == SDL_BUTTON_RIGHT) {
        if (drag.held || targeting) battle_mouse_cancel();
        else submit(frame, mod & KMOD_SHIFT ? QUEUE_ORDER : ORDER_AT, p, p);
    } else if (targeting) {
        submit(frame, mod & KMOD_SHIFT ? QUEUE_ATTACK : ATTACK_MOVE, p, p);
        targeting = 0;
    } else {
        drag.held = 1;
        drag.dragging = 0;
        drag.add = mod & KMOD_SHIFT;
        drag.same = (mod & KMOD_CTRL) || b->clicks >= 2;
        SDL_RenderLogicalToWindow(ren, b->x, b->y, &drag.press_x, &drag.press_y);
        drag.start = drag.end = p;
    }
    return 1;
}

static void brackets(SDL_Renderer *ren, int x, int y, int radius) {
    for (int dx = -1; dx <= 1; dx += 2)
        for (int dy = -1; dy <= 1; dy += 2) {
            int u = x + dx * radius, v = y + dy * radius;
            SDL_Point corner[] = {{u - dx * 5, v}, {u, v}, {u, v - dy * 5}};
            SDL_RenderDrawLines(ren, corner, 3);
        }
}

static void draw_path(SDL_Renderer *ren, struct map_point o) {
    struct map_point points[WAYPOINTS + 2];
    unsigned n = battle_path(points);
    SDL_SetRenderDrawColor(ren, 148, 255, 172, 210);
    for (unsigned i = 1; i < n; i++) {
        int x = points[i].x - o.x, y = points[i].y - o.y;
        int dx = points[i-1].x - points[i].x, dy = points[i-1].y - points[i].y;
        int steps = SDL_max(abs(dx), abs(dy)) / 7;
        for (int j = 1; j < steps; j++) {
            SDL_Rect dot = {x + dx * j / steps, y + dy * j / steps, 2, 2};
            SDL_RenderFillRect(ren, &dot);
        }
        SDL_Rect target = {x - 3, y - 3, 7, 7};
        SDL_RenderDrawRect(ren, &target);
    }
}

void battle_mouse_draw(SDL_Renderer *ren) {
    if (!battle_active()) {
        battle_mouse_cancel();
        return;
    }
    struct battle_member members[BATTLE_UNITS];
    struct map_point o = origin();
    if (drag.dragging) {
        /* Edge scrolling changes the world under a stationary pointer. */
        int wx, wy;
        float x, y;
        SDL_GetMouseState(&wx, &wy);
        SDL_RenderWindowToLogical(ren, wx, wy, &x, &y);
        drag.end = world((int)x, (int)y);
    }
    unsigned count = battle_members(members);
    Uint32 age = SDL_GetTicks() - marked_at;
    if (age >= 360) marked = 0;
    if (!count && !drag.dragging && !targeting) return;
    Uint8 r, g, b, a;
    SDL_BlendMode blend;
    SDL_GetRenderDrawColor(ren, &r, &g, &b, &a);
    SDL_GetRenderDrawBlendMode(ren, &blend);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    if (count && (SDL_GetModState() & KMOD_SHIFT)) draw_path(ren, o);
    for (unsigned i = 0; i < count; i++) {
        int x = members[i].position.x - o.x, y = members[i].position.y - o.y;
        SDL_SetRenderDrawColor(ren, 8, 28, 24, 255);
        brackets(ren, x, y, 15);
        if (render_hud && render_hud->roster_hover == members[i].id + 1) {
            SDL_SetRenderDrawColor(ren, 80, 238, 255, 255);
            brackets(ren, x, y, 16);
        } else SDL_SetRenderDrawColor(ren, 112, 255, 154, 255);
        brackets(ren, x, y, 14);
    }
    if (targeting || marked) {
        int x = marker.x - o.x, y = marker.y - o.y;
        int radius = 14 - (int)(age / 40);
        if (targeting) {
            int wx, wy;
            float px, py;
            SDL_GetMouseState(&wx, &wy);
            SDL_RenderWindowToLogical(ren, wx, wy, &px, &py);
            x = (int)px;
            y = (int)py;
            radius = 12;
        }
        SDL_SetRenderDrawColor(ren, 32, 18, 16, 255);
        brackets(ren, x, y, radius + 1);
        if (targeting || hostile) SDL_SetRenderDrawColor(ren, 255, 80, 48, 255);
        else SDL_SetRenderDrawColor(ren, 144, 255, 112, 255);
        brackets(ren, x, y, radius);
    }
    if (drag.dragging) {
        SDL_Rect rect = {SDL_min(drag.start.x, drag.end.x) - o.x,
                         SDL_min(drag.start.y, drag.end.y) - o.y,
                         abs(drag.start.x - drag.end.x) + 1, abs(drag.start.y - drag.end.y) + 1};
        SDL_SetRenderDrawColor(ren, 74, 234, 142, 38);
        SDL_RenderFillRect(ren, &rect);
        SDL_SetRenderDrawColor(ren, 136, 255, 178, 255);
        SDL_RenderDrawRect(ren, &rect);
    }
    SDL_SetRenderDrawBlendMode(ren, blend);
    SDL_SetRenderDrawColor(ren, r, g, b, a);
}
