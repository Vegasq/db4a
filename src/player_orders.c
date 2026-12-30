/* Mission orders at $E260. Selection and preview use the same tile
 * helpers as a confirmed order. The mode selects between targeting,
 * placing the queued building and ordinary map input. */
#include "unit_internal.h"

enum {
    MODE = 0xffc264, TILE = 0xffc244, FOCUS = 0xffc248, SAVED = 0xffc188,
    QUEUED = 0xffc174, PRODUCT = 0xffc170, VALID = 0xffc180, OVERRIDE = 0xffc148,
    MISSILE = 0xffc1a0, RECIPIENT = 0xffc18c, ORDER = 0xffc190,
    ALTERNATE = 0xffbf74, ACTIVE = 0xffc578, NEIGHBOURS = 0xfee6c
};

/* $48D24 searches the centre, four axial neighbours and four corners
 * in ROM order. It returns the unit's actual tile even if the map cell
 * holding its ID has not caught up with its position. */
static uint32_t snap_to_unit(void) {
    switch (m68k_cur_block) {
    case 0x48d24:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        word(3, m68k_read16(CPU.a[7] + 20));
        cmp16(m68k_read16(MODE), 2);
        return resume(90, CPU.z ? 0x48d36 : 0x48d38);
    case 0x48d36: case 0x48d46: case 0x48d58: return resume(10, 0x48da6);
    case 0x48d38: case 0x48d48:
        push_word(CPU.d[3]);
        return call(38, m68k_cur_block == 0x48d38 ? 0x1a96e : 0x57e6, m68k_cur_block + 8);
    case 0x48d40:
        CPU.a[7] += 2;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x48d48 : 0x48d46);
    case 0x48d50:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], 14);
        return resume(38, CPU.z ? 0x48d58 : 0x48d5a);
    case 0x48d5a:
        CPU.a[3] = NEIGHBOURS;
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(28, 0x48d62);
    case 0x48d62:
        CPU.d[2] = sx16(m68k_read16(CPU.a[3]));
        CPU.d[0] = add32(sx16(CPU.d[3]), CPU.d[2]);
        push_word(CPU.d[0]);
        return call(66, 0x1a934, 0x48d74);
    case 0x48d74:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x48d9c : 0x48d7c);
    case 0x48d7c:
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        return resume(134, 0x48da8);
    case 0x48d9c:
        CPU.a[3] += 2;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 9);
        return resume(46, cond_lt() ? 0x48d62 : 0x48da6);
    case 0x48da6:
        move_word(0, CPU.d[3]);
        return resume(4, 0x48da8);
    case 0x48da8:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* $27394 prefers a thick spice neighbour for a thin spice target.
 * X and Y offsets are separate signed words, already in tile units. */
static uint32_t spice_target(void) {
    switch (m68k_cur_block) {
    case 0x27394:
        save(CPU.a[2]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        word(3, m68k_read16(CPU.a[7] + 32));
        CPU.a[2] = 0xc7ebc;
        CPU.d[4] = 8;
        slot_word(CPU.d[3]);
        return call(144, 0x57e6, 0x273ae);
    case 0x273ae:
        move_word(6, CPU.d[0]);
        return resume(4, 0x273b0);
    case 0x273b0:
        word(5, add16(CPU.d[3], m68k_read16(CPU.a[2])));
        word(5, add16(CPU.d[5], m68k_read16(CPU.a[2] + 2)));
        CPU.a[2] += 4;
        slot_word(CPU.d[5]);
        return call(56, 0x5798, 0x273be);
    case 0x273be:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x273dc : 0x273c2);
    case 0x273c2:
        cmp16(CPU.d[6], 8);
        return resume(22, CPU.z ? 0x273ca : 0x273c8);
    case 0x273c8: return resume(10, 0x273dc);
    case 0x273ca:
        slot_word(CPU.d[5]);
        return call(36, 0x57e6, 0x273d2);
    case 0x273d2:
        cmp16(CPU.d[0], 9);
        return resume(22, CPU.z ? 0x273d8 : 0x273dc);
    case 0x273d8:
        move_word(0, CPU.d[5]);
        return resume(14, 0x273e2);
    case 0x273dc:
        word(4, sub16(CPU.d[4], 1));
        return resume(18, CPU.z ? 0x273e0 : 0x273b0);
    case 0x273e0:
        move_word(0, CPU.d[3]);
        return resume(4, 0x273e2);
    case 0x273e2:
        CPU.a[7] += 8;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

static uint32_t release_selection(void) {
    switch (m68k_cur_block) {
    case 0x27382:
        CPU.a[0] = m68k_read32(ACTIVE);
        result(CPU.a[0]);
        return resume(34, CPU.z ? 0x27392 : 0x2738c);
    case 0x2738c: {
        uint32_t flags = CPU.a[0] + OBJECT_FLAGS2;
        uint16_t value = m68k_read16(flags) & 0x9fff;
        m68k_write16(flags, value);
        flags_logic16(value);
        return resume(20, 0x27392);
    }
    case 0x27392: return return_to_caller(16);
    default: abort();
    }
}

/* Resolve a confirmed target. A2 may hold a linked unit whose existing
 * repair or refinery trip prevents the order from being replaced. */
static uint32_t assign_target(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0xe260:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        return call(96, 0x27b4c, 0xe26c);
    case 0xe26c:
        word(3, CPU.d[0]);
        word(4, m68k_read16(TILE));
        flags_logic16(CPU.d[3]);
        return resume(34, CPU.z ? 0xe3f4 : 0xe27a);
    case 0xe27a:
        cmp16(m68k_read16(MODE), 1);
        return resume(34, CPU.z ? 0xe286 : 0xe3f4);
    case 0xe286:
        flags_logic16(m68k_read16(ALTERNATE));
        return resume(26, CPU.z ? 0xe294 : 0xe28e);
    case 0xe28e:
        move_word(4, m68k_read16(ALTERNATE));
        return resume(16, 0xe294);
    case 0xe294:
        m68k_write16(ALTERNATE, 0);
        flags_logic32(m68k_read32(MISSILE));
        return resume(50, CPU.z ? 0xe2b0 : 0xe2a4);
    case 0xe2a4:
        slot_word(CPU.d[4]);
        return call(36, 0x2313a, 0xe2ac);
    case 0xe2ac: return resume(10, 0xe576);
    case 0xe2b0:
        word(3, m68k_read16(ORDER));
        CPU.a[3] = m68k_read32(RECIPIENT);
        slot_long(CPU.a[3]);
        return call(76, 0x23df2, 0xe2c4);
    case 0xe2c4:
        slot_word(CPU.d[0]);
        return call(36, 0x2e38c, 0xe2cc);
    case 0xe2cc:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0xe324 : 0xe2d2);
    case 0xe2d2:
        slot_word(m68k_read16(CPU.a[2] + ATTACK_TARGET));
        return call(44, 0x2e1d0, 0xe2dc);
    case 0xe2dc:
        CPU.a[4] = CPU.a[0];
        CPU.d[0] = sub32(sx8(m68k_read8(unit + OBJECT_TYPE)), 7);
        return resume(50, CPU.n ? 0xe322 : 0xe2ea);
    case 0xe2ea:
        cmp32(CPU.d[0], 10);
        return resume(32, cond_gt() ? 0xe322 : 0xe2f2);
    case 0xe2f2:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0xe2fc + CPU.d[0]));
        return resume(40, 0xe2fc + sx16(CPU.d[0]));
    case 0xe312: case 0xe31a: {
        /* A linked unit need not be targeting a building. In that case
         * $2E1D0 returns zero and the original comparison sees $FF at
         * address 2 (initial stack vector). Neither building type matches. */
        uint8_t type = CPU.a[4] ? m68k_read8(CPU.a[4] + OBJECT_TYPE) : 0xff;
        cmp8(type, pc == 0xe312 ? 12 : 13);
        return resume(30, CPU.z ? 0xe324 : pc + 8);
    }
    case 0xe322:
        CPU.a[2] = 0;
        return resume(8, 0xe324);
    case 0xe324:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0xe32a : 0xe3ce);
    case 0xe32a:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0xe338 : 0xe332);
    case 0xe332:
        m68k_write16(unit + ATTACK_TARGET, 0);
        flags_logic16(0);
        return resume(16, 0xe338);
    case 0xe338:
        m68k_write16(unit + MOVE_TARGET, 0);
        m68k_write8(unit + ROUTE, 255);
        cmp16(CPU.d[3], 1);
        return resume(54, CPU.z ? 0xe372 : 0xe34a);
    case 0xe34a:
        cmp16(CPU.d[3], 5);
        return resume(22, CPU.z ? 0xe372 : 0xe350);
    case 0xe350:
        slot_word(CPU.d[4]);
        return call(36, 0x57e6, 0xe358);
    case 0xe358:
        cmp16(CPU.d[0], 11);
        return resume(22, cond_lt() ? 0xe360 : 0xe35e);
    case 0xe35e: return resume(10, 0xe372);
    case 0xe360:
        slot_word(3);
        push_word(CPU.d[4]);
        return call(50, 0x48d24, 0xe36c);
    case 0xe36c:
        CPU.a[7] += 2;
        push_word(CPU.d[0]);
        return resume(36, 0xe378);
    case 0xe372:
        slot_word(3);
        push_word(CPU.d[4]);
        return resume(22, 0xe378);
    case 0xe378: return call(28, 0x2e17c, 0xe37e);
    case 0xe37e:
        CPU.a[7] += 2;
        word(4, CPU.d[0]);
        cmp16(CPU.d[3], 6);
        return resume(42, CPU.z ? 0xe388 : 0xe38a);
    case 0xe388:
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(8, 0xe38a);
    case 0xe38a:
        slot_word(CPU.d[3]);
        push_long(m68k_read32(RECIPIENT));
        return call(66, 0x436a0, 0xe398);
    case 0xe398:
        CPU.a[7] += 4;
        word(0, CPU.d[3]);
        cmp16(CPU.d[0], 1);
        return resume(42, CPU.z ? 0xe3aa : 0xe3a2);
    case 0xe3a2:
        cmp16(CPU.d[0], 5);
        return resume(22, CPU.z ? 0xe3b6 : 0xe3a8);
    case 0xe3a8: return resume(10, 0xe3c2);
    case 0xe3aa: case 0xe3c2:
        slot_word(CPU.d[4]);
        push_long(unit);
        return call(50, pc == 0xe3aa ? 0x47d18 : 0x47bcc, pc + 10);
    case 0xe3b4: return resume(10, 0xe3cc);
    case 0xe3b6:
        CPU.a[1] = m68k_read32(RECIPIENT);
        m68k_write16(CPU.a[1] + MOVE_TARGET, CPU.d[4]);
        flags_logic16(CPU.d[4]);
        return resume(42, 0xe3ce);
    case 0xe3cc:
        CPU.a[7] += 4;
        return resume(16, 0xe3ce);
    case 0xe3ce:
        CPU.d[0] = 0;
        m68k_write32(RECIPIENT, 0);
        m68k_write16(ORDER, 0xffff);
        slot_word(3);
        return call(88, 0x203dc, 0xe3e8);
    case 0xe3e8:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return resume(38, 0xe576);
    default: abort();
    }
}

/* Placement succeeds before the game releases the preview. A palace
 * publishes its position to the house, and a refinery asks for a
 * harvester unless placement checks are temporarily suppressed. */
static uint32_t complete_placement(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xe3f4:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0xe548 : 0xe3fa);
    case 0xe3fa:
        cmp16(m68k_read16(MODE), 2);
        return resume(34, CPU.z ? 0xe406 : 0xe548);
    case 0xe406:
        slot_word(m68k_read16(FOCUS));
        push_long(m68k_read32(QUEUED));
        return call(78, 0xe6cc, 0xe418);
    case 0xe418:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xe576 : 0xe420);
    case 0xe420: return call(28, 0x27382, 0xe426);
    case 0xe426:
        CPU.a[1] = m68k_read32(QUEUED);
        cmp8(m68k_read8(CPU.a[1] + OBJECT_TYPE), 2);
        return resume(50, CPU.z ? 0xe434 : 0xe454);
    case 0xe434:
        save(CPU.a[1]);
        word(0, sx8(m68k_read8(CPU.a[1] + HOUSE)));
        push_word(CPU.d[0]);
        return call(68, 0x2291e, 0xe444);
    case 0xe444: {
        CPU.a[7] += 2;
        CPU.a[1] = CPU.a[0];
        slot_long(add32(m68k_read32(CPU.a[7]), POSITION));
        CPU.a[0] = restore();
        uint32_t position = m68k_read32(CPU.a[0]);
        m68k_write32(CPU.a[1] + 34, position);
        flags_logic32(position);
        return resume(88, 0xe454);
    }
    case 0xe454:
        cmp16(m68k_read16(PRODUCT), 12);
        return resume(34, CPU.z ? 0xe460 : 0xe4e4);
    case 0xe460:
        flags_logic16(m68k_read16(OVERRIDE));
        return resume(26, CPU.z ? 0xe468 : 0xe4e4);
    case 0xe468:
        m68k_write16(OVERRIDE, add16(m68k_read16(OVERRIDE), 1));
        slot_word(3);
        CPU.a[1] = m68k_read32(QUEUED);
        CPU.d[0] = position_tile(m68k_read32(CPU.a[1] + POSITION));
        push_word(CPU.d[0]);
        return call(214, 0x2e17c, 0xe49e);
    case 0xe49e:
        CPU.a[7] += 2;
        CPU.d[0] = add32((uint16_t)CPU.d[0], 0x103);
        slot_word(CPU.d[0]);
        push_word(HARVESTER);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(124, 0x48102, 0xe4be);
    case 0xe4be:
        CPU.a[7] += 4;
        CPU.a[2] = CPU.a[0];
        m68k_write16(OVERRIDE, sub16(m68k_read16(OVERRIDE), 1));
        result(CPU.a[2]);
        return resume(54, CPU.z ? 0xe4e4 : 0xe4cc);
    case 0xe4cc:
        slot_word(2);
        CPU.a[1] = m68k_read32(QUEUED);
        push_word(m68k_read16(CPU.a[1] + OBJECT_ID));
        return call(74, 0x2e17c, 0xe4de);
    case 0xe4de:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[2] + ORIGIN, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(28, 0xe4e4);
    case 0xe4e4:
        slot_word(4);
        return call(40, 0x203dc, 0xe4ee);
    case 0xe4ee:
        slot_word(m68k_read16(SAVED));
        return call(48, 0x1a96e, 0xe4fa);
    case 0xe4fa:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0xe524 : 0xe500);
    case 0xe500:
        slot_long(CPU.a[2]);
        return call(40, 0xfe58, 0xe508);
    case 0xe508:
        CPU.d[1] = sx16(m68k_read16(CPU.a[2] + 0x52));
        CPU.d[2] = lsl32(1, CPU.d[1] & 63);
        result(CPU.d[0] & CPU.d[2]);
        return resume(58, CPU.z ? 0xe516 : 0xe524);
    case 0xe516:
        slot_word(-2);
        push_long(CPU.a[2]);
        return call(54, 0xfa84, 0xe522);
    case 0xe522:
        CPU.a[7] += 4;
        return resume(16, 0xe524);
    case 0xe524:
        m68k_write16(PRODUCT, -1);
        CPU.d[0] = 0;
        m68k_write32(QUEUED, 0);
        m68k_write16(VALID, 0);
        slot_word(m68k_read16(PLAYER_HOUSE));
        return call(112, 0x1a7fa, 0xe546);
    case 0xe546: case 0xe562: return resume(10, 0xe576);
    case 0xe548: case 0xe564:
        cmp16(m68k_read16(MODE), pc == 0xe548 ? 1 : 2);
        return resume(34, CPU.z ? pc + 10 : pc == 0xe548 ? 0xe564 : 0xe576);
    case 0xe552: case 0xe55a: case 0xe56e:
        slot_word(pc == 0xe55a ? CPU.d[0] : CPU.d[4]);
        return call(36, pc == 0xe552 ? 0x48d24 : 0x11e78, pc + 8);
    case 0xe576:
        result(1);
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

native_fn player_orders_lookup(uint32_t pc) {
    if (pc >= 0x48d24 && pc <= 0x48da8) return snap_to_unit;
    if (pc >= 0x27382 && pc <= 0x27392) return release_selection;
    if (pc >= 0x27394 && pc <= 0x273e2) return spice_target;
    if (pc >= 0xe260 && pc <= 0xe3e8) return assign_target;
    if (pc >= 0xe3f4 && pc <= 0xe576) return complete_placement;
    return NULL;
}
