#ifndef DB4A_BATTLE_H
#define DB4A_BATTLE_H

#include <stdint.h>
#include <stddef.h>

/* Coordinates are absolute map pixels. Capture them at the event, before
 * the next camera scroll or a slow mission input poll can move the target.
 * Group shortcuts store the digit in x, HUD clicks store an object ID. */
enum battle_action {
    PICK, BOX_SELECT, ORDER_AT, OPEN_OPTIONS, TOGGLE_UNIT, ADD_BOX, PICK_TYPE, ADD_TYPE,
    SET_GROUP, ADD_GROUP, RECALL_GROUP, CENTER_GROUP, SELECT_ARMY,
    ATTACK_MOVE, QUEUE_ORDER, QUEUE_ATTACK, STOP_UNITS,
    ISOLATE_UNIT, REMOVE_UNIT, FILTER_TYPE, REPEAT_BUILD
};
struct battle_event {
    enum battle_action action;
    int x, y, x2, y2;
};
int battle_active(void);
void battle_reset(void);
void battle_queue(struct battle_event event);
void battle_command(uint16_t *tile, uint8_t *button);
int battle_next_order(void);
uint32_t battle_followup(uint32_t *unit, uint16_t *arg);
void battle_forget(unsigned id);

/* Optional save block. Only the lead unit lives in the original selection
 * slot. The mission can also span a frame boundary between recipients. */
enum { BATTLE_UNITS = 102, BATTLE_GROUPS = 10, WAYPOINTS = 16 };
struct unit_plan {
    uint16_t goal, targets[WAYPOINTS];
    uint8_t count, engaging;
};
struct battle_controls {
    uint16_t groups[BATTLE_UNITS];
    struct unit_plan plans[BATTLE_UNITS];
    /* A native action/target pair may span a frame boundary. */
    uint16_t target;
    uint8_t phase, recipient, action;
};
struct battle_state {
    uint8_t count, next, issuing, ids[BATTLE_UNITS];
    uint16_t goals[BATTLE_UNITS];
    struct battle_controls controls;
};
size_t battle_save(struct battle_state *state);
int battle_valid(const struct battle_state *state);
int battle_load(const struct battle_state *state);

struct map_point { int x, y; };
struct map_point battle_origin(void);
struct battle_member {
    struct map_point position;
    unsigned id, type, icon, hp, max_hp;
};
unsigned battle_members(struct battle_member members[BATTLE_UNITS]);
int battle_producer(void); /* selected idle building ID, or -1 */
/* Lead unit's current trip and queued ground waypoints, in map pixels. */
unsigned battle_path(struct map_point points[WAYPOINTS + 2]);

#endif
