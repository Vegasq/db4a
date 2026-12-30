/* Mouse selection and group orders. Only one unit owns the original HUD
 * and targeting state. Feed each recipient through the normal mission
 * command and order routines, without running another simulation tick. */
#include "battle.h"
#include "buildmenu.h"
#include "cursor.h"
#include "render.h"
#include "mouse.h"
#include "m68k.h"
#include "unit_fields.h"
#include <string.h>

enum {
    ACTIVE = 0xffc578, HANDLER = 0xffe002, PLAY = 0x6d0c,
    MODE = 0xffc264, PALACE_ARMED = 0xffdc4c, MISSILE = 0xffc1a0,
    SELECTED = 0x8000, TARGETING = 0x2000, QUEUE_SIZE = 32,
    PRODUCT = 0x52, ICON_ID = 0x14, YARD = 8, STARPORT = 11
};
static struct {
    struct battle_event queue[QUEUE_SIZE];
    unsigned first, queued;
    uint32_t units[BATTLE_UNITS];
    unsigned count, next;
    uint16_t goals[BATTLE_UNITS];
    int issuing;
} group;

static struct battle_controls controls;

void battle_reset(void) {
    memset(&group, 0, sizeof group);
    memset(&controls, 0, sizeof controls);
}

void battle_forget(unsigned id) {
    if (id >= BATTLE_UNITS) return;
    controls.groups[id] = 0;
    memset(&controls.plans[id], 0, sizeof controls.plans[id]);
}

size_t battle_save(struct battle_state *state) {
    int extended = controls.phase != 0;
    for (unsigned i = 0; !extended && i < BATTLE_UNITS; i++)
        extended = controls.groups[i] || controls.plans[i].count || controls.plans[i].goal;
    if (!group.count && !extended) return 0;
    memset(state, 0, sizeof *state);
    state->count = group.count;
    state->issuing = group.issuing;
    if (group.issuing) state->next = group.next;
    for (unsigned i = 0; i < group.count; i++) {
        state->ids[i] = m68k_read16(group.units[i] + OBJECT_ID);
        if (group.issuing) state->goals[i] = group.goals[i];
    }
    state->controls = controls;
    return extended ? sizeof *state : offsetof(struct battle_state, controls);
}

int battle_valid(const struct battle_state *state) {
    if (!state) return 1;
    if (state->count > BATTLE_UNITS || state->next > state->count ||
        state->issuing > 1) return 0;
    const struct battle_controls *c = &state->controls;
    if (c->phase > 2 || c->recipient >= BATTLE_UNITS || c->action > 3) return 0;
    for (unsigned i = 0; i < BATTLE_UNITS; i++)
        if (c->plans[i].count > WAYPOINTS) return 0;
    for (unsigned i = 0; i < state->count; i++)
        if (state->ids[i] >= BATTLE_UNITS || state->goals[i] >= 4096) return 0;
    return 1;
}

int battle_load(const struct battle_state *state) {
    if (!battle_valid(state)) return 0;
    battle_reset();
    if (!state) return 1;
    for (unsigned i = 0; i < state->count; i++) {
        group.units[i] = m68k_read32(UNIT_TABLE + 4 * state->ids[i]);
        group.goals[i] = state->goals[i];
    }
    group.count = state->count;
    group.next = state->next;
    group.issuing = state->issuing;
    controls = state->controls;
    return 1;
}

int battle_active(void) {
    if (!mouse_enabled() || buildmenu_open() || m68k_read32(HANDLER) != PLAY) return 0;
    unsigned mode = m68k_read16(MODE);
    return (mode == 3 || mode == 4) && !m68k_read16(PALACE_ARMED) && !m68k_read32(MISSILE);
}

struct map_point battle_origin(void) {
    return (struct map_point){m68k_read16(0xffe3ec), m68k_read16(0xffe3ee)};
}

static int in_map(int x, int y) {
    return (unsigned)x < 2048 && (unsigned)y < 2048;
}

void battle_queue(struct battle_event event) {
    if (group.queued == QUEUE_SIZE || !in_map(event.x, event.y) ||
        !in_map(event.x2, event.y2)) return;
    group.queue[(group.first + group.queued++) % QUEUE_SIZE] = event;
}

static struct map_point position(uint32_t unit) {
    uint32_t p = m68k_read32(unit + POSITION);
    return (struct map_point){(uint16_t)p >> 3, p >> 19};
}

static int commandable(uint32_t u) {
    if (!u || m68k_read8(u + HOUSE) != m68k_read16(PLAYER_HOUSE) ||
        (m68k_read16(u + OBJECT_FLAGS) & 3) != 3 || !m68k_read16(u + HIT_POINTS) ||
        !m68k_read16(u + UNIT_SPRITE) ||
        !(m68k_read8(u + VISIBILITY) & (1u << (m68k_read8(u + HOUSE) & 7)))) return 0;
    unsigned type = m68k_read8(u + OBJECT_TYPE);
    /* Aircraft, the autonomous saboteur, projectiles and worms do not
     * accept ordinary orders. See $27F28 and $282D0. */
    struct map_point p = position(u);
    return type >= 2 && type <= 17 && type != 6 && in_map(p.x, p.y);
}

static void set_leader(uint32_t unit) {
    uint32_t old = m68k_read32(SELECTED_UNIT);
    if (old && old != unit)
        m68k_write16(old + OBJECT_FLAGS2, m68k_read16(old + OBJECT_FLAGS2) & ~(SELECTED | TARGETING));
    m68k_write32(SELECTED_UNIT, unit);
    if (unit)
        m68k_write16(unit + OBJECT_FLAGS2, m68k_read16(unit + OBJECT_FLAGS2) | SELECTED | TARGETING);
}

static void clear_building(void) {
    uint32_t b = m68k_read32(ACTIVE);
    if (b) {
        m68k_write16(b + OBJECT_FLAGS2, m68k_read16(b + OBJECT_FLAGS2) & ~SELECTED);
        /* $28776 would select the old building again on the next idle poll. */
        m68k_write32(ACTIVE, 0);
    }
}

static void prune(void) {
    unsigned keep = 0;
    for (unsigned i = 0; i < group.count; i++)
        if (commandable(group.units[i])) group.units[keep++] = group.units[i];
    group.count = keep;
}

unsigned battle_members(struct battle_member members[BATTLE_UNITS]) {
    unsigned n = 0;
    if (!group.count || !battle_active()) return 0;
    for (unsigned i = 0; i < group.count; i++) {
        uint32_t u = group.units[i];
        if (!commandable(u)) continue;
        unsigned type = m68k_read8(u + OBJECT_TYPE);
        uint32_t info = m68k_read32(UNIT_TYPES + type * 4);
        members[n++] = (struct battle_member){
            position(u), m68k_read16(u + OBJECT_ID), type, m68k_read16(info + ICON_ID),
            m68k_read16(u + HIT_POINTS), m68k_read16(info + MAX_HIT_POINTS)
        };
    }
    return n;
}

static int between(int v, int a, int b) {
    return a <= b ? v >= a && v <= b : v >= b && v <= a;
}

static unsigned tile_at(int x, int y) { return (y >> 5) * 64 + (x >> 5); }

/* The terrain mask at $4590 excludes unrevealed cells. Never let a
 * selection reveal an object just because it has a map record. */
static int revealed(unsigned tile) {
    int terrain = m68k_read8(MAP_CELLS + 4 * tile) >> 1;
    int fog = m68k_read16(0xffc224);
    return !terrain || terrain > fog || terrain < fog - 15 ||
           m68k_read8(0x45cc + terrain - (fog - 15));
}

/* A move to one tile would leave all but the first unit trying to enter
 * occupied ground. Reserve nearby destinations for ordinary ground moves.
 * Keep the original target for attacks, structures and resource orders. */
static int terrain(unsigned tile) {
    uint16_t cell = m68k_read16(MAP_CELLS + 4 * tile);
    if (m68k_read8(TERRAIN_TABLE + (cell >> 9)) == 13) return 13;
    return m68k_read8(TERRAIN_TABLE + (cell & 511));
}

static void destinations(unsigned goal) {
    for (unsigned i = 0; i < group.count; i++) group.goals[i] = goal;
    if (group.count < 2 || !revealed(goal) ||
        (m68k_read8(MAP_CELLS + 4 * goal + 2) & 0x30) || terrain(goal) >= 11) return;
    /* Scenario bounds from $5798, terrain speeds from $571C. */
    uint32_t bounds = 0x6ce7a + 8 * m68k_read16(0xffc068);
    int left = m68k_read16(bounds), top = m68k_read16(bounds + 2);
    int right = left + m68k_read16(bounds + 4), bottom = top + m68k_read16(bounds + 6);
    uint8_t taken[4096] = {0};
    for (unsigned i = 0; i < group.count; i++) {
        unsigned type = m68k_read8(group.units[i] + OBJECT_TYPE);
        if (type == HARVESTER && (terrain(goal) == 8 || terrain(goal) == 9)) continue;
        unsigned movement = m68k_read16(m68k_read32(UNIT_TYPES + type * 4) + MOVEMENT_CLASS);
        struct map_point p = position(group.units[i]);
        int best = 0x7fffffff;
        for (int dy = -6; dy <= 6; dy++) {
            int y = (int)(goal >> 6) + dy;
            if (y < top || y >= bottom) continue;
            for (int dx = -6; dx <= 6; dx++) {
                int x = (int)(goal & 63) + dx;
                if (x < left || x >= right) continue;
                unsigned tile = y * 64 + x;
                if (tile >= 4096 || taken[tile] || !revealed(tile) ||
                    (m68k_read8(MAP_CELLS + 4 * tile + 2) & 0x30)) continue;
                int land = terrain(tile);
                if (land >= 11 || !m68k_read8(TERRAIN_INFO + 28 * land + movement)) continue;
                /* Prefer the closest ring, then the side facing this unit. */
                int ux = x - (p.x >> 5), uy = y - (p.y >> 5);
                int score = (dx * dx + dy * dy) * 8192 + ux * ux + uy * uy;
                if (score < best) { best = score; group.goals[i] = tile; }
            }
        }
        taken[group.goals[i]] = 1;
    }
}

static uint32_t unit_at(unsigned i) { return m68k_read32(UNIT_TABLE + 4 * i); }

static void include_unit(uint32_t u, int toggle) {
    for (unsigned i = 0; i < group.count; i++) {
        if (group.units[i] != u) continue;
        if (toggle) {
            group.count--;
            memmove(group.units + i, group.units + i + 1, (group.count - i) * sizeof u);
        }
        return;
    }
    if (group.count < BATTLE_UNITS) group.units[group.count++] = u;
}

static void adopt_selection(void) {
    uint32_t u = m68k_read32(SELECTED_UNIT);
    if (!group.count && commandable(u)) include_unit(u, 0);
}

/* The unit can move or die between drawing its portrait and the input
 * poll. Only narrow the current selection, never pick a new occupant. */
static void narrow_selection(struct battle_event e) {
    if ((unsigned)e.x >= BATTLE_UNITS) return;
    uint32_t chosen = unit_at(e.x);
    unsigned i = 0;
    while (i < group.count && group.units[i] != chosen) i++;
    if (i == group.count) return;
    unsigned keep = 0;
    for (i = 0; i < group.count; i++) {
        uint32_t u = group.units[i];
        if (e.action == REMOVE_UNIT ? u != chosen :
            e.action == ISOLATE_UNIT ? u == chosen :
            m68k_read8(u + OBJECT_TYPE) == m68k_read8(chosen + OBJECT_TYPE))
            group.units[keep++] = u;
    }
    group.count = keep;
    set_leader(keep ? group.units[0] : 0);
}

static void control_group(struct battle_event e) {
    if ((unsigned)e.x >= BATTLE_GROUPS) return;
    unsigned mask = 1u << e.x;
    if (e.action == SET_GROUP || e.action == ADD_GROUP) {
        adopt_selection();
        if (e.action == SET_GROUP)
            for (unsigned i = 0; i < BATTLE_UNITS; i++) controls.groups[i] &= ~mask;
        for (unsigned i = 0; i < group.count; i++) {
            unsigned id = m68k_read16(group.units[i] + OBJECT_ID);
            if (id < BATTLE_UNITS) controls.groups[id] |= mask;
        }
        return;
    }
    unsigned n = 0;
    int x = 0, y = 0;
    for (unsigned i = 0; i < BATTLE_UNITS; i++) {
        if (!(controls.groups[i] & mask)) continue;
        uint32_t u = unit_at(i);
        if (!commandable(u)) continue;
        struct map_point p = position(u);
        group.units[n++] = u;
        x += p.x;
        y += p.y;
    }
    if (!n) return;
    group.count = n;
    clear_building();
    set_leader(group.units[0]);
    if (e.action == CENTER_GROUP) {
        struct map_point o = battle_origin();
        cursor_zoom(x / (int)n - o.x + render_world_offset() - fb_width / 2,
                    y / (int)n - o.y - fb_height / 2);
    }
}

static void select_units(struct battle_event e, uint16_t tile, uint8_t *button) {
    int add = e.action == ADD_BOX || e.action == TOGGLE_UNIT || e.action == ADD_TYPE;
    int same = e.action == PICK_TYPE || e.action == ADD_TYPE;
    int type = -1;
    struct map_point o = battle_origin();
    o.x -= render_world_offset();
    if (same && revealed(tile)) {
        for (unsigned i = 0; i < BATTLE_UNITS; i++) {
            uint32_t u = unit_at(i);
            if (!commandable(u)) continue;
            struct map_point p = position(u);
            if (tile_at(p.x, p.y) == tile) {
                type = m68k_read8(u + OBJECT_TYPE);
                break;
            }
        }
    }
    /* A double click on a building still opens the original console. */
    if (same && type < 0) e.action = add ? TOGGLE_UNIT : PICK;
    if (add) adopt_selection();
    else {
        group.count = 0;
        set_leader(0);
    }
    uint32_t cell = MAP_CELLS + 4 * tile;
    if (e.action == PICK && revealed(tile) &&
        (m68k_read8(cell + 2) & 0x20) && m68k_read8(cell + 3)) {
        *button = 'A';
        return;
    }
    int single = e.action == PICK || e.action == TOGGLE_UNIT;
    for (unsigned i = 0; i < BATTLE_UNITS; i++) {
        uint32_t u = unit_at(i);
        if (!commandable(u)) continue;
        struct map_point p = position(u);
        unsigned here = tile_at(p.x, p.y);
        if (single) {
            if (here != tile) continue;
        } else if (e.action == SELECT_ARMY) {
            if (m68k_read8(u + OBJECT_TYPE) >= HARVESTER) continue;
        } else if (type >= 0) {
            if (m68k_read8(u + OBJECT_TYPE) != type ||
                (unsigned)(p.x - o.x) >= (unsigned)fb_width ||
                (unsigned)(p.y - o.y) >= (unsigned)fb_height) continue;
        } else if (!between(p.x, e.x, e.x2) || !between(p.y, e.y, e.y2)) continue;
        if (!revealed(here)) continue;
        include_unit(u, e.action == TOGGLE_UNIT);
        if (single) break;
    }
    if (!add || group.count) clear_building();
    if (group.count) set_leader(group.units[0]);
    else if (add && commandable(m68k_read32(SELECTED_UNIT))) set_leader(0);
    else if (e.action == PICK && revealed(tile)) {
        unsigned id = m68k_read8(cell + 3);
        if ((m68k_read8(cell + 2) & 0x10) && id && id <= BATTLE_UNITS)
            *button = 'A';
    }
}

/* Ground waypoints use a 12-bit map tile. Explicit attacks keep the
 * game's object handle so a moving target can leave the clicked tile. */
enum { ADVANCE = 0x1000, HALT = 0x2000, ATTACK = 0, MOVE = 1, GUARD = 3 };

static struct map_point tile_center(unsigned tile) {
    return (struct map_point){(tile & 63) * 32 + 16, ((tile >> 6) & 63) * 32 + 16};
}

unsigned battle_path(struct map_point points[WAYPOINTS + 2]) {
    if (!group.count || !commandable(group.units[0])) return 0;
    uint32_t u = group.units[0];
    unsigned id = m68k_read16(u + OBJECT_ID);
    if (id >= BATTLE_UNITS) return 0;
    const struct unit_plan *plan = &controls.plans[id];
    unsigned n = 0, move = m68k_read16(u + MOVE_TARGET);
    points[n++] = position(u);
    if (plan->goal) points[n++] = tile_center(plan->goal);
    else if ((move & TILE_TAG) == TILE_TAG)
        points[n++] = tile_center(((move >> 2) & 0xfc0) | ((move >> 1) & 63));
    for (unsigned i = 0; i < plan->count; i++)
        if (plan->targets[i] < HALT) points[n++] = tile_center(plan->targets[i]);
    return n;
}

static int hostile(uint32_t obj) {
    unsigned player = m68k_read16(PLAYER_HOUSE), house = m68k_read8(obj + HOUSE);
    /* $23720 with the player as one of the two houses. */
    return player < 6 && house < 6 && player != house &&
           (int8_t)m68k_read8(0x23750 + player) + (int8_t)m68k_read8(0x23750 + house) <= 0 &&
           m68k_read16(obj + HIT_POINTS) && (m68k_read16(obj + OBJECT_FLAGS) & 1) &&
           (m68k_read8(obj + VISIBILITY) & (1u << player));
}

static uint32_t target_object(unsigned handle) {
    unsigned id = handle & HANDLE_MASK;
    if ((handle & TILE_TAG) == UNIT_TAG && id < BATTLE_UNITS) return unit_at(id);
    if ((handle & TILE_TAG) == BUILDING_TAG && id < 73)
        return m68k_read32(BUILDING_TABLE + 4 * id);
    return 0;
}

static unsigned enemy_at(unsigned tile) {
    if (!revealed(tile)) return 0;
    unsigned cell = MAP_CELLS + 4 * tile, flags = m68k_read8(cell + 2);
    unsigned id = m68k_read8(cell + 3);
    if (!id || !(flags & 0x30)) return 0;
    unsigned handle = (flags & 0x10 ? UNIT_TAG : BUILDING_TAG) | (id - 1);
    uint32_t obj = target_object(handle);
    return obj && hostile(obj) ? handle : 0;
}

/* Restrict B to its repeat-production role at $2838E. On a ready
 * yard the same button would dismiss placement. Starports use a cart. */
static int can_repeat(uint32_t b) {
    if (!b || m68k_read8(b + HOUSE) != m68k_read16(PLAYER_HOUSE) ||
        !(m68k_read16(b + OBJECT_FLAGS) & 1) || !m68k_read16(b + HIT_POINTS) ||
        (m68k_read16(b + OBJECT_FLAGS2) & 0x6002) ||
        m68k_read8(b + LINKED_UNIT) != 255) return 0;
    unsigned type = m68k_read8(b + OBJECT_TYPE);
    return type < 19 && type != STARPORT &&
           (m68k_read16(m68k_read32(BUILDING_TYPES + type * 4) + TYPE_FLAGS) & 2) &&
           m68k_read16(b + PRODUCT) < (type == YARD ? 19 : 27);
}

int battle_producer(void) {
    if (!battle_active() || group.count || m68k_read32(SELECTED_UNIT)) return -1;
    uint32_t b = m68k_read32(ACTIVE);
    if (!can_repeat(b) || !(m68k_read16(b + OBJECT_FLAGS2) & SELECTED)) return -1;
    return m68k_read16(b + OBJECT_ID);
}

static void repeat_at(unsigned tile, uint8_t *button) {
    uint32_t cell = MAP_CELLS + 4 * tile;
    if (!revealed(tile) || !(m68k_read8(cell + 2) & 0x20)) return;
    unsigned id = m68k_read8(cell + 3);
    if (!id || id > 73) return;
    uint32_t b = target_object(BUILDING_TAG | (id - 1));
    if (!can_repeat(b)) return;
    if (battle_producer() == (int)id - 1) {
        *button = 'B';
        return;
    }
    /* Run the native first click (including unique-building checks),
     * then revalidate the same producer before any other queued input. */
    set_leader(0);
    *button = 'A';
    group.first = (group.first + QUEUE_SIZE - 1) % QUEUE_SIZE;
    group.queue[group.first] = (struct battle_event){.action = REPEAT_BUILD, .x = id - 1};
    group.queued++;
}

static unsigned nearby_enemy(uint32_t u) {
    struct map_point p = position(u);
    uint32_t info = m68k_read32(UNIT_TYPES + 4 * m68k_read8(u + OBJECT_TYPE));
    int radius = 32 * m68k_read16(info + RANGE);
    int best = radius * radius + 1;
    unsigned target = 0;
    for (unsigned i = 0; i < BATTLE_UNITS; i++) {
        uint32_t v = unit_at(i);
        if (m68k_read8(v + OBJECT_TYPE) > 17 || !m68k_read16(v + UNIT_SPRITE) || !hostile(v)) continue;
        struct map_point q = position(v);
        if (!in_map(q.x, q.y)) continue;
        int dx = p.x - q.x, dy = p.y - q.y, d = dx * dx + dy * dy;
        if (d >= best || !revealed(tile_at(q.x, q.y))) continue;
        best = d;
        target = UNIT_TAG | i;
    }
    return target;
}

static void plan_orders(enum battle_action action) {
    int append = action == QUEUE_ORDER || action == QUEUE_ATTACK;
    int advance = action == ATTACK_MOVE || action == QUEUE_ATTACK;
    for (unsigned i = 0; i < group.count; i++) {
        uint32_t u = group.units[i];
        unsigned id = m68k_read16(u + OBJECT_ID);
        if (id >= BATTLE_UNITS) continue;
        struct unit_plan *plan = &controls.plans[id];
        if (!append) memset(plan, 0, sizeof *plan);
        unsigned tile = group.goals[i];
        int combat = m68k_read8(u + OBJECT_TYPE) < HARVESTER;
        unsigned enemy = combat && (advance || append) ? enemy_at(tile) : 0;
        if (action == STOP_UNITS) plan->targets[plan->count++] = HALT;
        else if (append) {
            if (plan->count < WAYPOINTS)
                plan->targets[plan->count++] = enemy ? enemy : tile | (combat && advance ? ADVANCE : 0);
        } else if (advance && combat && !enemy) plan->goal = tile | ADVANCE;
    }
}

/* Keep the march destination while a unit engages. Continue after the
 * target dies, even if the player has since selected something else. */
static unsigned next_target(uint32_t u, struct unit_plan *plan) {
    int combat = m68k_read8(u + OBJECT_TYPE) < HARVESTER;
    if (plan->count && plan->targets[0] == HALT) {
        plan->count = 0;
        return HALT;
    }
    if (plan->goal) {
        if (plan->engaging) {
            uint32_t obj = target_object(m68k_read16(u + ATTACK_TARGET));
            if (obj && hostile(obj)) return 0;
            plan->engaging = 0;
            return plan->goal;
        }
        unsigned enemy = nearby_enemy(u);
        if (enemy) {
            plan->engaging = 1;
            return enemy;
        }
    }
    if (m68k_read16(u + MOVE_TARGET) || m68k_read32(u + DESTINATION) ||
        (combat && m68k_read8(u + ACTION) == ATTACK && m68k_read16(u + ATTACK_TARGET))) return 0;
    plan->goal = 0;
    while (plan->count) {
        unsigned t = plan->targets[0];
        plan->count--;
        memmove(plan->targets, plan->targets + 1, plan->count * sizeof plan->targets[0]);
        if (t & TILE_TAG) {
            uint32_t obj = target_object(t);
            if (!obj || !hostile(obj)) continue;
        } else if (t & ADVANCE) plan->goal = t;
        return t;
    }
    return 0;
}

/* Run the same action and destination routines as $E38A and $E3AA.
 * Each call returns to the input loop, with its arguments still on the
 * stack. Never borrow the HUD selection for a background waypoint. */
uint32_t battle_followup(uint32_t *unit, uint16_t *arg) {
    unsigned start = 0;
    if (controls.phase) {
        CPU.a[7] += 6;
        if (controls.phase == 1 && controls.action != GUARD) {
            controls.phase = 2;
            *unit = unit_at(controls.recipient);
            *arg = controls.target;
            return controls.action == MOVE ? 0x47d18 : 0x47bcc;
        }
        controls.phase = 0;
        start = controls.recipient + 1;
    }
    if (!battle_active()) return 0;
    for (unsigned i = start; i < BATTLE_UNITS; i++) {
        struct unit_plan *plan = &controls.plans[i];
        if (!plan->count && !plan->goal) continue;
        uint32_t u = unit_at(i);
        if (!commandable(u)) {
            memset(plan, 0, sizeof *plan);
            continue;
        }
        unsigned t = next_target(u, plan);
        if (!t) continue;
        controls.phase = 1;
        controls.recipient = i;
        controls.action = t == HALT ? GUARD : (t & TILE_TAG) ? ATTACK : MOVE;
        controls.target = controls.action == MOVE ?
            TILE_TAG | ((t & 0xfc0) << 2) | ((t & 63) << 1) | 0x81 : t;
        if (m68k_read8(u + OBJECT_TYPE) != HARVESTER) m68k_write16(u + ATTACK_TARGET, 0);
        m68k_write16(u + MOVE_TARGET, 0);
        m68k_write8(u + ROUTE, 255);
        *unit = u;
        *arg = controls.action;
        return 0x436a0;
    }
    return 0;
}

/* $27B4C receives a tile and a virtual A only for actual orders or
 * object clicks. A left click on bare ground cannot fall through to
 * the original nine-cell auto-select or move the previously picked unit. */
void battle_command(uint16_t *tile, uint8_t *button) {
    if (!group.queued && !group.count && !group.issuing) return;
    if (!group.issuing) {
        if (!battle_active()) { memset(&group, 0, sizeof group); return; }
        if (*button) {
            if (*button == 'A' || *button == 'B') group.count = 0;
            return;
        }
        if (group.count) {
            uint32_t old = group.units[0];
            prune();
            if (!group.count || old != group.units[0])
                set_leader(group.count ? group.units[0] : 0);
        }
        if (!group.queued) return;
        struct battle_event e = group.queue[group.first];
        group.first = (group.first + 1) % QUEUE_SIZE;
        group.queued--;
        if (e.action == OPEN_OPTIONS) {
            *button = 'S';
            return;
        }
        if (e.action == REPEAT_BUILD) {
            if (battle_producer() == e.x) *button = 'B';
            return;
        }
        if (e.action == ISOLATE_UNIT || e.action == REMOVE_UNIT || e.action == FILTER_TYPE) {
            narrow_selection(e);
            return;
        }
        if (e.action >= SET_GROUP && e.action <= CENTER_GROUP) {
            control_group(e);
            return;
        }
        *tile = tile_at(e.x, e.y);
        if (e.action != ORDER_AT && e.action != ATTACK_MOVE && e.action != STOP_UNITS &&
            e.action != QUEUE_ORDER && e.action != QUEUE_ATTACK) {
            select_units(e, *tile, button);
            return;
        }
        adopt_selection();
        if (!group.count) {
            if (e.action == ORDER_AT && !m68k_read32(SELECTED_UNIT)) repeat_at(*tile, button);
            return;
        }
        if (e.action != STOP_UNITS) destinations(*tile);
        plan_orders(e.action);
        if (e.action != ORDER_AT && e.action != ATTACK_MOVE) return;
        group.next = 0;
        group.issuing = 1;
    }
    if (group.next >= group.count) return;
    set_leader(group.units[group.next]);
    *tile = group.goals[group.next++];
    *button = 'A';
}

int battle_next_order(void) {
    if (!group.issuing) return 0;
    while (group.next < group.count && !commandable(group.units[group.next])) group.next++;
    if (group.next < group.count) return 1;
    group.issuing = 0;
    prune();
    if (group.count) set_leader(group.units[0]);
    return 0;
}
