#ifndef PROBE_H
#define PROBE_H
#include <stdint.h>

/* The intro skip still watches the original title loop in both ROM and
 * native builds. Interactive menus now report their own input polls. */
#define PROBE_SLOTS 1
#define PROBE_TITLE_MENU 0   /* $178C8 */

extern uint32_t probe_pc[PROBE_SLOTS];
extern uint8_t  probe_hit[PROBE_SLOTS];
extern int      probe_any;              /* 0 = no slot claimed, skip the scan */

/* Claim a slot. pc == 0 releases it. */
void probe_watch(unsigned slot, uint32_t pc);

/* Did the watched block run since the last call? Clears as it reads, so call
 * exactly once per frame per slot. */
int  probe_take(unsigned slot);

#endif
