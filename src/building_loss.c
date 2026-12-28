/* BUILD[22] and [23]. The explosion sequence, survivor decisions
 * and displaced positions consume the cartridge RNG in guest order. */
#include "unit_internal.h"

/* $009A08 detaches a building's display record. $005DCC records a
 * duration and the current view unless bit 5 disables the effect. */
static uint32_t display_effect(void) {
    switch (m68k_cur_block) {
    case 0x9a08:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        word(1, m68k_read16(CPU.a[0] + OBJECT_ID));
        CPU.a[1] = 0xffc868;
        m68k_write8(CPU.a[1] + sx16(CPU.d[1]), 0);
        move_word(0, m68k_read16(CPU.a[0] + 0x10));
        return resume(80, CPU.z ? 0x9a2c : 0x9a1e);
    case 0x9a1e:
        m68k_write16(CPU.a[0] + 0x10, 0);
        flags_logic16(0);
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = sx16(0xf3a8);
        return call(48, 0x1360, 0x9a2c);
    case 0x5dcc:
        CPU.z = !(m68k_read8(0xffe41b) & 32);
        return resume(26, CPU.z ? 0x5dd4 : 0x5de4);
    case 0x5dd4: {
        m68k_write32(0xffbea4, m68k_read32(0xffe3be));
        uint16_t duration = m68k_read16(CPU.a[7] + 4);
        m68k_write16(0xffbea8, duration);
        flags_logic16(duration);
        return resume(56, 0x5de4);
    }
    case 0x5de4: case 0x9a2c:
        return return_to_caller(16);
    default: abort();
    }
}

/* $011688. Halve a single random magnitude until it fits. Use the
 * direction tables to displace the point in steps of 1/16 tile, reject
 * the outer rim, then optionally snap to the centre. */
static uint32_t scatter(void) {
    switch (m68k_cur_block) {
    case 0x11688:
        CPU.d[0] = m68k_read32(CPU.a[7] + 4);
        move_word(1, m68k_read16(CPU.a[7] + 8));
        return resume(38, CPU.z ? 0x1171e : 0x11694);
    case 0x11694:
        save(CPU.d[7]);
        save(CPU.d[6]);
        CPU.d[7] = CPU.d[0];
        move_word(6, CPU.d[1]);
        return call(60, 0xe42, 0x116a0);
    case 0x116a0:
        move_word(0, CPU.d[0] & 255);
        return resume(12, 0x116a4);
    case 0x116a4:
        cmp16(CPU.d[6], CPU.d[0]);
        return resume(14, cond_hi() ? 0x116ac : 0x116a8);
    case 0x116a8:
        word(0, lsr16(CPU.d[0], 1));
        return resume(24, 0x116a4);
    case 0x116ac:
        move_word(6, CPU.d[0]);
        return call(28, 0xe42, 0x116b2);
    case 0x116b2: {
        word(0, CPU.d[0] & 255);
        uint8_t angle = CPU.d[0];
        int magnitude = (int16_t)CPU.d[6];
        int dx = (int8_t)m68k_read8(0x6cfa4 + angle) * magnitude;
        uint16_t x = CPU.d[7] + (asr16(dx, 3) & 0xfff0);
        CPU.a[0] = 0x6d0a4;
        CPU.d[1] = -(int8_t)m68k_read8(CPU.a[0] + angle) * magnitude;
        word(1, asr16(CPU.d[1], 3) & 0xfff0);
        uint16_t y = add16(CPU.d[7] >> 16, CPU.d[1]);
        CPU.d[7] = ((uint32_t)x << 16) | y;
        cmp16(y, 0x3f00);
        return resume(318, cond_ge() ? 0x11700 : 0x116ec);
    }
    case 0x116ec:
        cmp16(CPU.d[7], 0x100);
        return resume(22, cond_lt() ? 0x11700 : 0x116f2);
    case 0x116f2:
        CPU.d[7] = (CPU.d[7] << 16) | (CPU.d[7] >> 16);
        cmp16(CPU.d[7], 0x3f00);
        return resume(26, cond_ge() ? 0x11700 : 0x116fa);
    case 0x116fa:
        cmp16(CPU.d[7], 0x100);
        return resume(22, cond_ge() ? 0x11706 : 0x11700);
    case 0x11700:
        result(m68k_read32(CPU.a[7] + 12));
        return resume(26, 0x1171a);
    case 0x11706:
        flags_logic16(m68k_read16(CPU.a[7] + 18));
        return resume(22, CPU.z ? 0x11718 : 0x1170c);
    case 0x1170c:
        CPU.d[7] = add32(CPU.d[7] & 0xff00ff00, 0x00800080);
        return resume(48, 0x11718);
    case 0x11718:
        result(CPU.d[7]);
        return resume(4, 0x1171a);
    case 0x1171a:
        CPU.d[6] = restore();
        CPU.d[7] = restore();
        return resume(28, 0x1171e);
    case 0x1171e:
        return return_to_caller(16);
    default: abort();
    }
}

/* The footprint table contains nine signed offsets per shape. */
static uint32_t footprint_start(uint32_t info) {
    uint16_t shape = m68k_read16(info + FOOTPRINT);
    word(2, shape * 2);
    word(0, add16(shape * 16, CPU.d[2]));
    return FOOTPRINT_CELLS + sx16(CPU.d[0]);
}

static uint32_t centred_cell(uint16_t tile) {
    uint32_t axes = ((uint32_t)(tile & 0xfc0) << 18) | ((uint32_t)(tile & 63) << 8);
    return add32(axes, 0x00800080);
}

/* BUILD[22]. Two passes use the same draws and timing, with distinct
 * scratch registers. A2 advances continuously through both passes.
 * D6 accumulates the stagger between explosions. */
static uint32_t explosions(void) {
    uint32_t pc = m68k_cur_block;
    bool second = pc >= 0xd3b8;
    switch (pc) {
    case 0xd1ea:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.d[6] = 0;
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        CPU.d[5] = position_tile(m68k_read32(CPU.a[0] + POSITION));
        CPU.a[0] = m68k_read32(BUILDING_TYPE_INFO);
        CPU.a[2] = footprint_start(CPU.a[0]);
        slot_long(m68k_read32(CURRENT_BUILDING));
        return call(386, 0x9a08, 0xd23c);
    case 0xd23c: case 0xd3b8:
        CPU.d[3] = 0;
        flags_logic32(0);
        CPU.a[3] = FOOTPRINT_SIZES;
        return resume(38, second ? 0xd4a0 : 0xd320);
    case 0xd248: case 0xd3c4: {
        uint16_t tile = CPU.d[5] + m68k_read16(CPU.a[2]);
        CPU.a[2] += 2;
        CPU.d[second ? 0 : 2] = 10;
        CPU.d[second ? 2 : 0] = CPU.d[4] = centred_cell(tile);
        slot_word(10);
        push_word(3);
        return call(194, 0x437e, second ? 0xd3f8 : 0xd27c);
    }
    case 0xd27c: case 0xd3f8:
        CPU.a[7] += 2;
        word(0, lsl16(CPU.d[0], 4));
        move_word(7, CPU.d[0]);
        return call(62, 0x4396, pc + 12);
    case 0xd288: case 0xd404: case 0xd2aa: case 0xd428: {
        bool horizontal = pc == 0xd288 || pc == 0xd404;
        if (second) {
            byte(2, CPU.d[0]);
            flags_logic8(CPU.d[2]);
        }
        CPU.z = !(CPU.d[0] & 1);
        if (horizontal) return resume(second ? 22 : 18, pc + (second ? 8 : 6) + (CPU.z ? 2 : 0));
        return resume(second ? 22 : 18, pc + (second ? 8 : 6) + (CPU.z ? 0 : 6));
    }
    case 0xd28e: case 0xd40c:
        word(7, sub16(0, CPU.d[7]));
        return resume(4, pc + 2);
    case 0xd290: case 0xd40e:
        slot_word(10);
        push_word(3);
        return call(54, 0x437e, pc + 14);
    case 0xd29e: case 0xd41c:
        CPU.a[7] += 2;
        word(0, lsl16(CPU.d[0], 4));
        CPU.a[4] = sx16(CPU.d[0]);
        return call(62, 0x4396, pc + 12);
    case 0xd2b0: case 0xd430:
        word(0, sub16(0, CPU.a[4]));
        CPU.a[4] = sx16(CPU.d[0]);
        return resume(12, pc + 6);
    case 0xd2b6: case 0xd436: {
        CPU.d[7] = sx16(CPU.d[7]);
        uint32_t delta = (CPU.a[4] << 16) + CPU.d[7];
        uint32_t y = (CPU.d[4] + (delta & 0xffff0000)) & 0xffff0000;
        CPU.d[second ? 2 : 0] = (uint16_t)delta;
        CPU.d[second ? 0 : 2] = CPU.d[7];
        CPU.d[4] = add32((uint16_t)CPU.d[4], (uint16_t)delta) & 0xffff;
        CPU.a[second ? 1 : 0] = y | CPU.d[4];
        slot_word(0);
        push_word(CPU.d[6]);
        push_long(y | CPU.d[4]);
        push_word(6);
        return call(290, 0xa934, pc + 84);
    }
    case 0xd30a: case 0xd48a:
        CPU.a[7] += 8;
        slot_word(25);
        push_word(10);
        return call(70, 0x437e, pc + 16);
    case 0xd31a: case 0xd49a:
        CPU.a[7] += 2;
        word(6, CPU.d[6] + CPU.d[0]);
        word(3, add16(CPU.d[3], 1));
        return resume(28, pc + 6);
    case 0xd320: case 0xd4a0: {
        CPU.a[1] = m68k_read32(BUILDING_TYPE_INFO);
        unsigned reg = second ? 0 : 2;
        uint16_t shape = m68k_read16(CPU.a[1] + FOOTPRINT);
        word(reg, add16(shape, shape));
        cmp16(CPU.d[3], m68k_read16(CPU.a[3] + sx16(CPU.d[reg])));
        if (second) return resume(60, cond_lt() ? 0xd3c4 : 0xd4b4);
        return resume(60, cond_lt() ? 0xd248 : 0xd334);
    }
    case 0xd334:
        slot_word(60);
        return call(40, 0x5dcc, 0xd33e);
    case 0xd33e:
        CPU.a[1] = m68k_read32(CURRENT_BUILDING);
        cmp8(m68k_read8(CPU.a[1] + OBJECT_TYPE), 11);
        return resume(50, CPU.z ? 0xd34c : 0xd3b8);
    case 0xd34c:
        cmp8(m68k_read8(CPU.a[1] + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0xd396 : 0xd354);
    case 0xd354:
        word(3, sx8(m68k_read8(CPU.a[1] + LINKED_UNIT)));
        m68k_write8(CPU.a[1] + LINKED_UNIT, 0xff);
        flags_logic8(0xff);
        return resume(42, 0xd388);
    case 0xd362:
        slot_word(CPU.d[3]);
        return call(36, 0x43656, 0xd36a);
    case 0xd36a:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0xd386 : 0xd370);
    case 0xd370:
        word(3, sx8(m68k_read8(CPU.a[3] + LINKED_UNIT)));
        m68k_write8(CPU.a[3] + LINKED_UNIT, 0xff);
        slot_long(CPU.a[3]);
        return call(72, 0x4706a, 0xd384);
    case 0xd384:
        return resume(10, 0xd388);
    case 0xd386:
        CPU.d[3] = UINT32_MAX;
        flags_logic32(CPU.d[3]);
        return resume(8, 0xd388);
    case 0xd388:
        cmp16(CPU.d[3], 0xffff);
        return resume(22, CPU.z ? 0xd38e : 0xd362);
    case 0xd38e:
        m68k_write16(0xffc348, 0);
        flags_logic16(0);
        return resume(20, 0xd396);
    case 0xd396:
        flags_logic32(m68k_read32(0xffc260));
        return resume(30, CPU.z ? 0xd3b8 : 0xd39e);
    case 0xd39e:
        CPU.a[1] = m68k_read32(0xffc260);
        CPU.d[2] = m68k_read16(CPU.a[1] + OBJECT_FLAGS2);
        flags_logic16(CPU.d[2]);
        CPU.z = !(CPU.d[2] & 0x200);
        return resume(58, CPU.z ? 0xd3b8 : 0xd3b0);
    case 0xd3b0:
        slot_long(CPU.a[1]);
        return call(40, 0x4706a, 0xd3b8);
    case 0xd4b4:
        slot_word(51);
        return call(40, 0xa7d8, 0xd4be);
    case 0xd4be:
        result(0);
        CPU.a[7] += 4;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}
/* BUILD[23]. After the removal service, each footprint cell gets
 * a draw against the type's +0E threshold. Survivors use type 4.
 * Player units receive a tile assembled from two separate scatters. */
static uint32_t survivors(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xd4c8:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CURRENT_BUILDING);
        CPU.d[5] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        slot_long(CPU.a[2]);
        return call(268, 0xf71a, 0xd4fa);
    case 0xd4fa:
        CPU.a[1] = m68k_read32(BUILDING_TYPE_INFO);
        CPU.a[3] = footprint_start(CPU.a[1]);
        CPU.d[3] = 0;
        CPU.a[5] = UNIT_TYPES + 4 * 4;
        m68k_write32(CPU.a[7] + 4, FOOTPRINT_SIZES);
        flags_logic32(FOOTPRINT_SIZES);
        return resume(148, 0xd634);
    case 0xd528:
        word(4, add16(CPU.d[5], m68k_read16(CPU.a[3])));
        CPU.a[3] += 2;
        return call(40, 0x4396, 0xd532);
    case 0xd532:
        CPU.a[1] = m68k_read32(BUILDING_TYPE_INFO);
        CPU.d[0] = sx16(CPU.d[0]);
        CPU.d[2] = m68k_read16(CPU.a[1] + 14);
        cmp32(CPU.d[0], CPU.d[2]);
        return resume(60, cond_ge() ? 0xd632 : 0xd546);
    case 0xd546: case 0xd594:
        return call(28, 0x4396, pc + 6);
    case 0xd54c:
        slot_word(CPU.d[0]);
        CPU.d[2] = 10;
        CPU.d[0] = centred_cell(CPU.d[4]);
        CPU.d[4] &= 63;
        push_long(CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(4);
        push_word(0xffff);
        return call(232, 0x468b2, 0xd588);
    case 0xd588:
        CPU.a[7] += 10;
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(34, CPU.z ? 0xd632 : 0xd594);
    case 0xd59a:
        word(0, CPU.d[0] | 3);
        slot_word(CPU.d[0]);
        CPU.a[1] = m68k_read32(CPU.a[5]);
        push_word(m68k_read16(CPU.a[1] + MAX_HIT_POINTS));
        return call(78, 0x199d8, 0xd5ac);
    case 0xd5ac:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[4] + HIT_POINTS, CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(70, CPU.z ? 0xd5d0 : 0xd5c0);
    case 0xd5c0: case 0xd5d0:
        slot_word(pc == 0xd5d0);
        push_long(CPU.a[4]);
        return call(54, 0x436a0, pc + 12);
    case 0xd5cc:
        CPU.a[7] += 4;
        return resume(26, 0xd632);
    case 0xd5dc: case 0xd5f4:
        if (pc == 0xd5dc) {
            CPU.a[7] += 4;
            slot_word(3);
        } else {
            CPU.a[7] += 8;
            push_long(CPU.d[0]);
        }
        push_word(1);
        push_word(32);
        push_long(m68k_read32(CPU.a[4] + POSITION));
        return call(pc == 0xd5dc ? 110 : 112, 0x11688, pc == 0xd5dc ? 0xd5f4 : 0xd60a);
    case 0xd60a:
        CPU.a[7] += 8;
        CPU.d[2] = (restore() >> 8) & 255;
        CPU.d[0] = add16((CPU.d[0] >> 24) * 64, CPU.d[2]);
        push_word(CPU.d[0]);
        return call(158, 0x2e17c, 0xd62c);
    case 0xd62c:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[4] + MOVE_TARGET, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(28, 0xd632);
    case 0xd632:
        word(3, add16(CPU.d[3], 1));
        return resume(8, 0xd634);
    case 0xd634: {
        CPU.a[1] = m68k_read32(BUILDING_TYPE_INFO);
        uint16_t shape = m68k_read16(CPU.a[1] + FOOTPRINT);
        word(0, add16(shape, shape));
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        cmp16(CPU.d[3], m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        return resume(76, cond_lt() ? 0xd528 : 0xd64c);
    }
    case 0xd64c:
        result(0);
        CPU.a[7] += 8;
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

native_fn building_loss_lookup(uint32_t pc) {
    if ((pc >= 0x9a08 && pc <= 0x9a2c) || (pc >= 0x5dcc && pc <= 0x5de4))
        return display_effect;
    if (pc >= 0x11688 && pc <= 0x1171e) return scatter;
    if (pc >= 0xd1ea && pc <= 0xd4be) return explosions;
    if (pc >= 0xd4c8 && pc <= 0xd64c) return survivors;
    return NULL;
}
