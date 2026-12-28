/* UNIT[12] selects a goal, requests a route when needed, and follows
 * one step. The caller's EMC context is in A2, the unit in A3. D3 is
 * the desired tile and D4 is the starting tile during the search. */
#include "unit_internal.h"

enum { ROUTE_COST = 0x4526c, FOLLOW = 0x4564a, KEEP_MOVING = 0x456ae,
       DROP_SLOT = 0x456b0, MOVE_RETURN = 0x456b2 };

/* Cost callback passed to $012AAE. Reaching the move target costs zero.
 * The terrain evaluator at $005624 returns -1 for a blocked step. */
static uint32_t route_cost(void) {
    switch (m68k_cur_block) {
    case ROUTE_COST:
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        CPU.a[7] -= 8;
        m68k_write32(CPU.a[6] - 4, CPU.d[3]);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_word(m68k_read16(CPU.a[0] + MOVE_TARGET));
        return call(102, 0x2e1f6, 0x45284);
    case 0x45284:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], m68k_read16(CPU.a[6] + 8));
        return resume(38, CPU.z ? 0x4528c : 0x45290);
    case 0x4528c:
        result(0);
        return resume(18, 0x452ba);
    case 0x45290:
        CPU.d[0] = lsl32(sx16(m68k_read16(CPU.a[6] + 10)), 5);
        push_word(CPU.d[0]);
        push_word(m68k_read16(CPU.a[6] + 8));
        push_long(m68k_read32(CURRENT_UNIT));
        return call(118, 0x5624, 0x452aa);
    case 0x452aa:
        CPU.a[7] += 8;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 0xffff);
        return resume(42, CPU.z ? 0x452b4 : 0x452b8);
    case 0x452b4:
        move_word(3, 256);
        return resume(8, 0x452b8);
    case 0x452b8:
        move_word(0, CPU.d[3]);
        return resume(4, 0x452ba);
    case 0x452ba:
        CPU.d[3] = m68k_read32(CPU.a[6] - 4);
        flags_logic32(CPU.d[3]);
        CPU.a[7] = CPU.a[6];
        CPU.a[6] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

static void clear_route(uint32_t unit) {
    m68k_write8(unit + ROUTE, 0xff);
    m68k_write16(unit + MOVE_TARGET, 0);
    flags_logic16(0);
}

/* Type 16 aims two tiles east and one south of a type 12 building.
 * For other references, it can cancel both the move target and the
 * current script argument based on the action of the occupant. */
static uint32_t choose_goal(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x452c2:
        for (int r = 4; r >= 2; r--) save(CPU.a[r]);
        for (int r = 5; r >= 3; r--) save(CPU.d[r]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 32);
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        word(5, unit_argument(CPU.a[2]));
        flags_logic32(m68k_read32(CPU.a[3] + DESTINATION));
        return resume(172, CPU.z ? 0x452e6 : KEEP_MOVING);
    case 0x452e6:
        slot_word(CPU.d[5]);
        return call(36, 0x2e2fa, 0x452ee);
    case 0x452ee:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? KEEP_MOVING : 0x452f4);
    case 0x452f4:
        CPU.d[4] = position_tile(m68k_read32(unit + POSITION));
        slot_word(CPU.d[5]);
        return call(160, 0x2e1f6, 0x4531a);
    case 0x4531a:
        word(3, CPU.d[0]);
        cmp8(m68k_read8(unit + OBJECT_TYPE), 16);
        return resume(34, CPU.z ? 0x45326 : 0x453c6);
    case 0x45326:
        slot_word(CPU.d[5]);
        return call(36, 0x2e1d0, 0x4532e);
    case 0x4532e:
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(18, CPU.z ? 0x4536a : 0x45334);
    case 0x45334:
        cmp8(m68k_read8(CPU.a[4] + OBJECT_TYPE), 12);
        return resume(30, CPU.z ? 0x4533e : 0x453c6);
    case 0x4533e:
        CPU.d[3] = position_tile(m68k_read32(CPU.a[4] + POSITION) + 0x01000200);
        return resume(182, 0x453c6);
    case 0x4536a:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        move_word(5, m68k_read8(CPU.a[1] + CPU.d[0] + 3));
        return resume(76, CPU.z ? 0x453c6 : 0x45380);
    case 0x45380:
        CPU.d[5] = lsl32(sx16(CPU.d[5]), 2);
        CPU.a[1] = m68k_read32(UNIT_TABLE - 4 + CPU.d[5]);
        byte(0, m68k_read8(CPU.a[1] + ACTION));
        cmp8(CPU.d[0], 3);
        return resume(92, CPU.z ? 0x453ac : 0x45398);
    case 0x45398: case 0x4539e: case 0x453a4:
        cmp8(CPU.d[0], pc == 0x45398 ? 5 : pc == 0x4539e ? 7 : 8);
        return resume(22, CPU.z ? 0x453ac : pc + 6);
    case 0x453aa:
        return resume(10, 0x453c6);
    case 0x453ac: {
        clear_route(unit);
        uint16_t top = sx8(m68k_read8(CPU.a[2] + 11));
        word(0, add16(top, top));
        m68k_write16(CPU.a[2] + 22 + sx16(CPU.d[0]), 0);
        flags_logic16(0);
        return resume(70, 0x453c6);
    }
    case 0x453c6:
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(14, CPU.z ? 0x453d6 : 0x453ca);
    case 0x453ca:
        slot_word(CPU.d[3]);
        return call(36, 0x5798, 0x453d2);
    case 0x453d2:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x453d6 : 0x453e6);
    case 0x453d6:
        clear_route(unit);
        result(0);
        return resume(46, DROP_SLOT);
    default: abort();
    }
}

/* Request up to 40 directions and keep the first 16. An empty result
 * is signalled by the leading 0xff, even after the copy. */
static uint32_t request_route(void) {
    uint32_t unit = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x453e6:
        word(5, sx8(m68k_read8(unit + ROUTE)));
        cmp16(CPU.d[5], 0xffff);
        return resume(38, CPU.z ? 0x453f4 : 0x45616);
    case 0x453f4:
        slot_word(255);
        save(ROUTE_COST);
        push_word(40);
        save(0xffde5c);
        push_word(CPU.d[3]);
        push_word(CPU.d[4]);
        return call(126, 0x12aae, 0x45410);
    case 0x45410:
        CPU.a[7] += 14;
        CPU.a[4] = CPU.a[0];
        cmp16(m68k_read16(CPU.a[4] + 4), ROUTE_SIZE);
        return resume(50, cond_ge() ? 0x45426 : 0x4541e);
    case 0x4541e:
        result(sx16(m68k_read16(CPU.a[4] + 4)));
        return resume(26, 0x45428);
    case 0x45426:
        result(ROUTE_SIZE);
        return resume(8, 0x45428);
    case 0x45428:
        slot_long(CPU.d[0]);
        push_long(m68k_read32(CPU.a[4] + 6));
        save(unit + ROUTE);
        return call(90, 0x49db0, 0x45438);
    case 0x45438:
        CPU.a[7] += 8;
        cmp8(m68k_read8(unit + ROUTE), 0xff);
        return resume(46, CPU.z ? 0x45444 : FOLLOW);
    case 0x45444:
        m68k_write16(unit + MOVE_TARGET, 0);
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(46, CPU.z ? 0x45452 : 0x45456);
    case 0x45452:
        CPU.a[2] -= 2;
        m68k_write16(CPU.a[2], 720);
        flags_logic16(720);
        return resume(14, 0x45456);
    case 0x45456:
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        slot_word(CPU.d[0]);
        return call(160, 0x5798, 0x4547c);
    case 0x4547c:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x45480 : 0x45494);
    case 0x45480:
        flags_logic16(m68k_read16(unit + ATTACK_TARGET));
        return resume(22, CPU.z ? FOLLOW : 0x45488);
    case 0x45488:
        slot_long(unit);
        return call(40, 0x4706a, 0x45490);
    case 0x45490:
        return resume(10, FOLLOW);
    case 0x45494:
        flags_logic16(m68k_read16(unit + ATTACK_TARGET));
        return resume(22, CPU.z ? 0x45596 : 0x4549c);
    case 0x4549c:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 16);
        return resume(30, CPU.z ? 0x45596 : 0x454a6);
    case 0x454a6:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23df2, 0x454b2);
    case 0x454b2:
        slot_word(CPU.d[0]);
        return call(36, 0x2e1d0, 0x454ba);
    case 0x454ba:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x45550 : 0x454c2);
    case 0x454c2:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 13);
        return resume(30, CPU.z ? 0x454cc : 0x45550);
    default: abort();
    }
}

/* The two failed-route branches have parallel sequences for requesting
 * a type 0 unit. Preserve their distinct return addresses. D3 becomes
 * the caller's handle, which the new unit receives as a move target. */
static uint32_t recover_route(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x454cc: case 0x45596:
        slot_long(unit);
        return call(40, 0x23df2, pc + 8);
    case 0x454d4: case 0x4559e:
        slot_word(CPU.d[0]);
        return call(36, 0x2e38c, pc + 8);
    case 0x454dc: case 0x455a6:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, pc + (CPU.z ? 20 : 6));
    case 0x454e2: case 0x455ac:
        result(CPU.a[2]);
        return resume(14, CPU.z ? FOLLOW : pc + 6);
    case 0x454e8: case 0x455b2:
        flags_logic8(m68k_read8(CPU.a[2] + OBJECT_TYPE));
        return resume(22, CPU.z ? FOLLOW : pc + 8);
    case 0x454f0: case 0x455ba:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23e04, pc + 12);
    case 0x454fc: case 0x455c6: case 0x4552e: case 0x455f6: {
        bool requester = pc == 0x454fc || pc == 0x455c6;
        slot_word(1);
        push_word(m68k_read16((requester ? unit : CPU.a[2]) + OBJECT_ID));
        return call(54, 0x2e17c, pc + 12);
    }
    case 0x45508: case 0x455d2:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_word(1);
        push_word(CPU.d[3]);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        push_word(0);
        return call(110, 0x4875a, pc + 28);
    case 0x45524: case 0x455ee:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? FOLLOW : (pc == 0x45524 ? 0x4552e : 0x455f6));
    case 0x4553a: case 0x45602:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(62, 0x23ccc, pc + 12);
    case 0x45546: case 0x4560e:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[2] + MOVE_TARGET, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(38, FOLLOW);

    /* With an attack target and no type 13 building, choose the fallback
     * action by house. Action 11 only needs its target cleared. */
    case 0x45550:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x4555e : 0x45574);
    case 0x4555e:
        m68k_write16(unit + ATTACK_TARGET, 0);
        slot_word(3);
        push_long(unit);
        return call(66, 0x436a0, 0x4556e);
    case 0x4556e: case 0x45590:
        CPU.a[7] += 4;
        return resume(26, FOLLOW);
    case 0x45574:
        cmp8(m68k_read8(unit + ACTION), 11);
        return resume(30, CPU.z ? 0x4557c : 0x45586);
    case 0x4557c:
        m68k_write16(unit + ATTACK_TARGET, 0);
        flags_logic16(0);
        return resume(26, FOLLOW);
    case 0x45586:
        slot_word(4);
        push_long(unit);
        return call(50, 0x436a0, 0x45590);
    default: abort();
    }
}

/* Shorten a cached route to a moving unit. Each direction encodes one
 * eighth of a turn. Consume it only if aligned and the step succeeds. */
static uint32_t follow_route(void) {
    uint32_t unit = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x45616:
        compare_kind(m68k_read16(unit + MOVE_TARGET), 1);
        return resume(92, CPU.z ? 0x45630 : FOLLOW);
    case 0x45630:
        slot_word(CPU.d[4]);
        push_word(CPU.d[3]);
        return call(46, 0x114ec, 0x4563a);
    case 0x4563a:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], ROUTE_SIZE);
        return resume(42, cond_ge() ? FOLLOW : 0x45644);
    case 0x45644:
        m68k_write8(unit + ROUTE + sx16(CPU.d[3]), 0xff);
        flags_logic8(0xff);
        return resume(18, FOLLOW);
    case FOLLOW:
        word(3, sx8(m68k_read8(unit + ROUTE)));
        cmp16(CPU.d[3], 0xffff);
        return resume(38, CPU.z ? KEEP_MOVING : 0x45656);
    case 0x45656:
        word(3, lsl16(CPU.d[3], 5));
        word(0, m68k_read8(unit + BODY_DIRECTION));
        cmp16(CPU.d[3], CPU.d[0]);
        return resume(44, CPU.z ? 0x45676 : 0x45662);
    case 0x45662:
        result(0);
        slot_word(0);
        push_word(0);
        push_word(CPU.d[3]);
        push_long(unit);
        return call(78, 0x47e1c, 0x45672);
    case 0x45672:
        CPU.a[7] += 8;
        return resume(26, KEEP_MOVING);
    case 0x45676:
        slot_long(unit);
        return call(40, 0x476ae, 0x4567e);
    case 0x4567e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x456a2 : 0x45682);
    case 0x45682:
        result(ROUTE_SIZE - 1);
        slot_long(CPU.d[0]);
        save(unit + ROUTE + 1);
        save(unit + ROUTE);
        return call(96, 0x49ee0, 0x45694);
    case 0x45694:
        CPU.a[7] += 12;
        m68k_write8(unit + ROUTE + ROUTE_SIZE - 1, 0xff);
        result(1);
        return resume(50, MOVE_RETURN);
    case 0x456a2:
        m68k_write8(unit + ROUTE, 0xff);
        result(0);
        CPU.a[7] += 4;
        return resume(50, MOVE_RETURN);
    case KEEP_MOVING:
        result(1);
        return resume(8, DROP_SLOT);
    case DROP_SLOT:
        CPU.a[7] += 4;
        return resume(16, MOVE_RETURN);
    case MOVE_RETURN:
        for (int r = 3; r <= 5; r++) CPU.d[r] = restore();
        for (int r = 2; r <= 4; r++) CPU.a[r] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn movement_lookup(uint32_t pc) {
    if (pc < ROUTE_COST || pc > MOVE_RETURN) return NULL;
    if (pc < 0x452c2) return route_cost;
    if (pc < 0x453e6) return choose_goal;
    if (pc < 0x454cc) return request_route;
    if (pc < 0x45616) return recover_route;
    return follow_route;
}
