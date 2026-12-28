/* Unit occupancy and map updates. The cartridge represents a tile as
 * a four-byte cell. Flag 0x10 and the one-based index in byte 3 must
 * be changed together. Operations below retain the guest call frames. */
#include "unit_internal.h"

enum {
    UPDATE_ACTIONS = 0x714e6, TILE_VISITS = 0xffc214, UNIT_UPDATES = 0xffc21c,
    FOOTPRINT_ORIGINS = 0x6cc26, FOOTPRINT_SAMPLES = 0x6c806
};

static void test_cell(unsigned a, uint16_t tile, uint8_t mask) {
    CPU.d[0] = lsl32(sx16(tile), 2);
    CPU.a[a] = m68k_read32(TILE_MAP);
    CPU.z = !(m68k_read8(CPU.a[a] + CPU.d[0] + 2) & mask);
}

static void change_occupant(unsigned a, unsigned index, uint8_t number, bool present) {
    uint32_t cell = m68k_read32(TILE_MAP) + CPU.d[0];
    m68k_write8(cell + 3, number);
    CPU.d[index] = lsl32(sx16(CPU.d[index]), 2);
    CPU.a[a] = m68k_read32(TILE_MAP);
    uint32_t address = CPU.a[a] + CPU.d[index] + 2;
    uint8_t flags = m68k_read8(address);
    CPU.z = !(flags & 0x10);
    m68k_write8(address, present ? flags | 0x10 : flags & ~0x10);
}

/* $019A8C. Mode 1 skips the redraw for a visible building. Modes
 * 0, 2 and 3 redraw unconditionally. The display service owns IRQs. */
static uint32_t redraw_cell(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x19a8c:
        word(1, m68k_read16(CPU.a[7] + 4));
        move_word(0, m68k_read16(CPU.a[7] + 6));
        return resume(34, CPU.z ? 0x19acc : 0x19a96);
    case 0x19a96:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x19aaa : 0x19a9c);
    case 0x19a9c: case 0x19aa2:
        cmp16(CPU.d[0], pc == 0x19a9c ? 2 : 3);
        return resume(22, CPU.z ? 0x19acc : pc + 6);
    case 0x19aa8:
        return resume(10, 0x19ad6);
    case 0x19aaa:
        test_cell(0, CPU.d[1], 0x20);
        return resume(72, CPU.z ? 0x19acc : 0x19abe);
    case 0x19abe:
        CPU.d[0] = lsl32(sx16(CPU.d[1]), 2);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 8);
        return resume(52, CPU.z ? 0x19acc : 0x19ad6);
    case 0x19acc:
        push_word(CPU.d[1]);
        return call(38, 0x5ede, 0x19ad4);
    case 0x19ad4:
        CPU.a[7] += 2;
        return resume(16, 0x19ad6);
    case 0x19ad6:
        return return_to_caller(16);
    default: abort();
    }
}

/* The three callbacks at $0714E6 share the ABI (unit, tile).
 * Removal keeps the current destination reserved unless flag 6 is
 * set. Reveal only affects unseen cells belonging to the player. */
static uint32_t visit_cell(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x19d34:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(sp + 4);
        word(3, m68k_read16(sp + 8));
        test_cell(0, CPU.d[3], 0x10);
        return resume(128, CPU.z ? 0x19db2 : 0x19d54);
    case 0x19d54:
        push_word(CPU.d[3]);
        return call(38, 0x1a934, 0x19d5c);
    case 0x19d5c:
        CPU.a[7] += 2;
        cmp32(CPU.a[0], CPU.a[2]);
        return resume(32, CPU.z ? 0x19d62 : 0x19db2);
    case 0x19d62:
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + DESTINATION));
        cmp16(CPU.d[3], CPU.d[0]);
        return resume(138, CPU.z ? 0x19d84 : 0x19d90);
    case 0x19d84:
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 64);
        return resume(38, CPU.z ? 0x19db2 : 0x19d90);
    case 0x19d90:
        CPU.d[0] = sx16(CPU.d[3]) << 2;
        change_occupant(0, 3, 0, false);
        return resume(126, 0x19db2);
    case 0x19db2:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    case 0x19db8:
        push_long(CPU.d[3]);
        CPU.a[1] = m68k_read32(sp + 4);
        word(3, m68k_read16(sp + 8));
        word(0, sx8(m68k_read8(CPU.a[1] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(84, CPU.z ? 0x19dd0 : 0x19e06);
    case 0x19dd0:
        test_cell(0, CPU.d[3], 8);
        return resume(72, CPU.z ? 0x19de4 : 0x19e06);
    case 0x19de4:
        word(0, sx8(m68k_read8(CPU.a[1] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(64, 0x1a9a8, 0x19df4);
    case 0x19df4:
        CPU.a[7] += 4;
        push_word(0);
        push_word(1);
        push_word(CPU.d[3]);
        return call(78, 0x19a8c, 0x19e04);
    case 0x19e04:
        CPU.a[7] += 6;
        return resume(16, 0x19e06);
    case 0x19e06:
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(28);
    case 0x19e0a:
        return return_to_caller(16);
    default: abort();
    }
}

/* $019E0C. Small footprints use a list of up to nine sample positions,
 * suppressing consecutive duplicate tile indices. The first "previous"
 * index is zero. A2 holds the action, A4 the object and A3 the list. */
static uint32_t footprint(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t sp = CPU.a[7];
    switch (pc) {
    case 0x19e0c:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        word(3, m68k_read16(sp + 4));
        CPU.d[7] = m68k_read32(sp + 6);
        CPU.a[4] = m68k_read32(sp + 10);
        CPU.a[2] = m68k_read32(sp + 14);
        flags_logic16(CPU.d[3]);
        return resume(174, CPU.z ? 0x19ff6 : 0x19e28);
    case 0x19e28:
        flags_logic32(CPU.d[7]);
        return resume(14, CPU.z ? 0x19e2c : 0x19e30);
    case 0x19e2c:
        return resume(10, 0x19ff6);
    case 0x19e30:
        word(3, sub16(CPU.d[3], 1));
        cmp16(CPU.d[3], 31);
        return resume(30, cond_le() ? 0x19f46 : 0x19e3a);
    case 0x19f46:
        cmp16(CPU.d[3], 32);
        return resume(22, cond_le() ? 0x19f50 : 0x19f4c);
    case 0x19f4c: case 0x19f5c:
        result(pc == 0x19f4c ? 32 : 15);
        return resume(18, pc + 8);
    case 0x19f50: case 0x19f60:
        result(sx16(CPU.d[3]));
        return resume(8, pc + 4);
    case 0x19f54:
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 15);
        return resume(26, cond_ge() ? 0x19f60 : 0x19f5c);
    case 0x19f64:
        word(3, CPU.d[0]);
        CPU.a[0] = FOOTPRINT_ORIGINS;
        word(0, CPU.d[0] << 2);
        CPU.d[7] -= m68k_read32(CPU.a[0] + sx16(CPU.d[0]));
        CPU.a[3] = FOOTPRINT_SAMPLES + sx16(lsl16(CPU.d[3], 5));
        CPU.d[3] = CPU.d[4] = CPU.d[5] = 0;
        CPU.d[6] = CPU.d[7] & 0xffff0000u;
        CPU.d[7] &= 0xffff;
        flags_logic32(CPU.d[7]);
        return resume(174, 0x19f92);
    case 0x19f92:
        CPU.d[0] = (CPU.d[7] + CPU.d[3]) & 0xffff;
        CPU.d[3] = add32(CPU.d[6] + (CPU.d[3] & 0xffff0000u), CPU.d[0]);
        CPU.d[2] = CPU.d[3] & 0xc000c000u;
        flags_logic32(CPU.d[2]);
        return resume(150, CPU.z ? 0x19fbc : 0x19fea);
    case 0x19fbc:
        CPU.d[2] = (CPU.d[3] >> 24) * 64;
        CPU.d[3] = (CPU.d[3] >> 8) & 255;
        CPU.d[2] = add16(CPU.d[2], CPU.d[3]);
        CPU.d[3] = CPU.d[2];
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(114, CPU.z ? 0x19fea : 0x19fda);
    case 0x19fda:
        m68k_write16(TILE_VISITS, add16(m68k_read16(TILE_VISITS), 1));
        slot_word(CPU.d[3]);
        push_long(CPU.a[4]);
        return call(62, CPU.a[2], 0x19fe6);
    case 0x19fe6:
        CPU.a[7] += 4;
        move_word(4, CPU.d[3]);
        return resume(20, 0x19fea);
    case 0x19fea:
        CPU.d[3] = m68k_read32(CPU.a[3]);
        CPU.a[3] += 4;
        flags_logic32(CPU.d[3]);
        return resume(22, CPU.z ? 0x19ff6 : 0x19fee);
    case 0x19fee:
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], 9);
        return resume(30, cond_lt() ? 0x19f92 : 0x19ff6);
    case 0x19ff6:
        CPU.a[7] += 8;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

/* Larger footprints bypass the callback. Clear a clipped 5x5 square
 * and restore just the centre. The cartridge computes a radius and
 * then unconditionally overwrites D3 with 2. */
static uint32_t clear_square(void) {
    switch (m68k_cur_block) {
    case 0x19e3a: {
        uint16_t tile = position_tile(CPU.d[7]);
        CPU.a[0] = m68k_read32(TILE_MAP);
        m68k_write8(CPU.a[7] + 7, m68k_read8(CPU.a[0] + 4 * tile + 3));
        CPU.d[5] = (CPU.d[7] >> 8) & 255;
        CPU.d[0] = lsr32(CPU.d[7] >> 16, 8);
        CPU.a[2] = sx16(CPU.d[0]);
        flags_logic16(CPU.d[3]);
        return resume(252, CPU.n ? 0x19e7c : 0x19e80);
    }
    case 0x19e7c:
        word(3, add16(CPU.d[3], 15));
        return resume(12, 0x19e80);
    case 0x19e80:
        CPU.d[3] = 2;
        word(0, sub16(0, CPU.d[3]));
        CPU.a[4] = sx16(CPU.d[0]);
        return resume(72, 0x19f02);
    case 0x19e96:
        word(4, 0 - CPU.d[3]);
        CPU.a[3] = sx16(CPU.a[2]) + sx16(CPU.a[4]);
        CPU.a[5] = CPU.d[0] = lsl32(sx16(CPU.a[4]) + CPU.a[2], 6);
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[1] = 64;
        return resume(86, 0x19efc);
    case 0x19eb2:
        CPU.d[4] = sx16(CPU.d[4]);
        CPU.d[0] = add32(sx16(CPU.d[5]), CPU.d[4]);
        return resume(30, CPU.n ? 0x19efa : 0x19ebc);
    case 0x19ebc:
        CPU.d[0] = add32(sx16(CPU.d[5]), CPU.d[4]);
        cmp32(CPU.d[0], CPU.a[1]);
        return resume(32, cond_ge() ? 0x19efa : 0x19ec6);
    case 0x19ec6:
        result(0);
        cmp32(CPU.a[3], 0);
        return resume(24, cond_lt() ? 0x19efa : 0x19ecc);
    case 0x19ecc:
        result(64);
        cmp32(CPU.a[3], 64);
        return resume(24, cond_ge() ? 0x19efa : 0x19ed2);
    case 0x19ed2:
        word(2, CPU.a[5] + CPU.d[4] + CPU.d[5]);
        CPU.d[0] = sx16(CPU.d[2]) << 2;
        change_occupant(0, 2, CPU.d[1], false);
        return resume(138, 0x19efa);
    case 0x19efa:
        word(4, add16(CPU.d[4], 1));
        return resume(8, 0x19efc);
    case 0x19efc:
        cmp16(CPU.d[4], CPU.d[3]);
        return resume(14, cond_le() ? 0x19eb2 : 0x19f00);
    case 0x19f00:
        CPU.a[4]++;
        return resume(16, 0x19f02);
    case 0x19f02:
        word(2, CPU.a[4]);
        cmp16(CPU.d[2], CPU.d[3]);
        return resume(18, cond_le() ? 0x19e96 : 0x19f08);
    case 0x19f08:
        CPU.d[3] = (CPU.d[7] >> 24) * 64;
        CPU.d[7] = (CPU.d[7] >> 8) & 255;
        CPU.d[3] += CPU.d[7];
        CPU.d[0] = sx16(CPU.d[3]) << 2;
        change_occupant(0, 3, m68k_read8(CPU.a[7] + 7), true);
        return resume(234, 0x19ff6);
    default: abort();
    }
}

/* $019B48. Mode 0 removes, 1 places, 2 refreshes. The visibility
 * decision uses the unit's current position even when a new position
 * has been supplied for the occupancy and footprint operations. */
static uint32_t update_map(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t unit = CPU.a[2], sp = CPU.a[7];
    switch (pc) {
    case 0x19b48:
        save(unit);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        word(3, m68k_read16(sp + 4));
        CPU.a[2] = m68k_read32(sp + 6);
        result(CPU.a[2]);
        return resume(86, CPU.z ? 0x19b58 : 0x19b5c);
    case 0x19b58: case 0x19b68: case 0x19b78:
        return resume(10, 0x19d2e);
    case 0x19b5c:
        test_word_bit(unit + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0x19b6c : 0x19b68);
    case 0x19b6c:
        test_word_bit(unit + OBJECT_FLAGS, 1);
        return resume(38, CPU.z ? 0x19b78 : 0x19b7c);
    case 0x19b7c:
        CPU.a[1] = type_record(unit);
        cmp16(m68k_read16(CPU.a[1] + MOVEMENT_CLASS), 4);
        return resume(98, CPU.z ? 0x19d2e : 0x19b98);
    case 0x19b98:
        CPU.d[5] = m68k_read32(unit + POSITION);
        flags_logic32(m68k_read32(MAP_POSITION_OVERRIDE));
        return resume(46, CPU.z ? 0x19baa : 0x19ba4);
    case 0x19ba4:
        CPU.d[5] = m68k_read32(MAP_POSITION_OVERRIDE);
        flags_logic32(CPU.d[5]);
        return resume(20, 0x19baa);
    case 0x19baa:
        CPU.d[4] = position_tile(CPU.d[5]);
        test_cell(1, position_tile(m68k_read32(unit + POSITION)), 8);
        return resume(292, CPU.z ? 0x19bf4 : 0x19c02);
    case 0x19bf4:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x19c02 : 0x19c12);
    case 0x19c02: case 0x19c12:
        push_word(m68k_read16(PLAYER_HOUSE));
        push_long(unit);
        return call(64, pc == 0x19c02 ? 0x23260 : 0x2344c, pc + 14);
    case 0x19c10:
        return resume(10, 0x19c20);
    case 0x19c20:
        CPU.a[7] += 6;
        cmp16(CPU.d[3], 1);
        return resume(38, CPU.z ? 0x19c28 : 0x19c9a);
    case 0x19c28:
        push_word(m68k_read16(PLAYER_HOUSE));
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        return call(76, 0x23720, 0x19c3c);
    case 0x19c3c:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x19c68 : 0x19c42);
    case 0x19c42: case 0x19c68:
        push_word(CPU.d[4]);
        return call(38, pc == 0x19c42 ? 0x1afe6 : 0x1a8d8, pc + 8);
    case 0x19c4a:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x19c50 : 0x19c68);
    case 0x19c50:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x19c68 : 0x19c58);
    case 0x19c58:
        push_word(1);
        push_long(m68k_read32(unit + POSITION));
        return call(68, 0x19ffe, 0x19c66);
    case 0x19c66:
        CPU.a[7] += 6;
        return resume(16, 0x19c68);
    case 0x19c70:
        CPU.a[7] += 2;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x19c76 : 0x19c9a);
    case 0x19c76:
        word(2, m68k_read16(unit + OBJECT_ID));
        byte(2, CPU.d[2] + 1);
        CPU.d[0] = sx16(CPU.d[4]) << 2;
        change_occupant(1, 4, CPU.d[2], true);
        return resume(136, 0x19c9a);
    case 0x19c9a:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x19caa : 0x19c9e);
    case 0x19c9e:
        m68k_write8(unit + OBJECT_FLAGS, m68k_read8(unit + OBJECT_FLAGS) | 16);
        m68k_write16(UNIT_UPDATES, add16(m68k_read16(UNIT_UPDATES), 1));
        return resume(40, 0x19caa);
    case 0x19caa:
        word(2, lsl16(sx8(m68k_read8(unit + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(UNIT_TYPES + sx16(CPU.d[2]));
        word(4, add16(m68k_read16(CPU.a[0] + 0x3a), 3));
        cmp16(CPU.d[4], 32);
        return resume(110, cond_le() ? 0x19cca : 0x19cc8);
    case 0x19cc8:
        CPU.d[4] = 32;
        flags_logic32(32);
        return resume(8, 0x19cca);
    case 0x19cca: case 0x19cf0: case 0x19d0c: {
        bool first = pc == 0x19cca;
        if (pc == 0x19d0c) CPU.a[7] += 14;
        CPU.a[first ? 0 : 1] = UPDATE_ACTIONS;
        unsigned index = pc == 0x19d0c ? 3 : 2;
        word(index, lsl16(CPU.d[3], 2));
        push_long(m68k_read32(UPDATE_ACTIONS + sx16(CPU.d[index])));
        push_long(unit);
        push_long(first ? CPU.d[5] : m68k_read32(unit + (pc == 0x19cf0 ? 0x60 : 0x64)));
        push_word(CPU.d[4]);
        if (first) return call(132, 0x19e0c, 0x19ce4);
        return pc == 0x19cf0 ? call(144, 0x19e0c, 0x19d0c) : call(156, 0x19e0c, 0x19d2a);
    }
    case 0x19ce4:
        CPU.a[7] += 14;
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(46, CPU.z ? 0x19cf0 : 0x19d2e);
    case 0x19d2a:
        CPU.a[7] += 14;
        return resume(16, 0x19d2e);
    case 0x19d2e:
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn map_update_lookup(uint32_t pc) {
    if (pc >= 0x19a8c && pc <= 0x19ad6) return redraw_cell;
    if (pc >= 0x19b48 && pc <= 0x19d2e) return update_map;
    if (pc >= 0x19d34 && pc <= 0x19e0a) return visit_cell;
    if (pc >= 0x19e3a && pc <= 0x19f08) return clear_square;
    if (pc >= 0x19e0c && pc <= 0x19ff6) return footprint;
    return NULL;
}
