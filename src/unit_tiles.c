/* Tile addressing for target selection and movement. Tile indices are
 * offsets in the 64 by 64 map. The visible scenario can be smaller. */
#include "unit_internal.h"

/* $02E1F6 resolves handles to tiles, $02E3B2 returns the raw index for
 * an object. For tiles both drop the low bit of each 7-bit coordinate,
 * but the scratch registers and flags at the two exits differ. */
static uint32_t reference_tile(void) {
    switch (m68k_cur_block) {
    case 0x2e1f6: {
        uint16_t ref = m68k_read16(CPU.a[7] + 4);
        word(0, ref & HANDLE_MASK);
        word(1, rol16(ref & TILE_TAG, 3));
        return resume(72, 0x2e20a + sx16(CPU.d[1]));
    }
    case 0x2e20a: return resume(10, 0x2e252);
    case 0x2e20c: return resume(10, 0x2e222);
    case 0x2e20e: return resume(10, 0x2e23a);
    case 0x2e210: {
        uint16_t row = (CPU.d[0] & 0x3f00) >> 2;
        word(1, lsr16(CPU.d[0] & 0x7e, 1));
        move_word(0, row | CPU.d[1]);
        return return_to_caller(76);
    }
    case 0x2e222: case 0x2e23a:
        push_word(CPU.d[0]);
        return call(38, m68k_cur_block == 0x2e222 ? 0x43656 : 0xbafe, m68k_cur_block + 8);
    case 0x2e22a: case 0x2e242: {
        CPU.a[7] += 2;
        uint32_t position = CPU.a[0] + POSITION;
        uint16_t row = lsr16(m68k_read16(position) & 0xff00, 2);
        word(0, row | m68k_read8(position + 2));
        flags_logic8(CPU.d[0]);
        return return_to_caller(74);
    }
    case 0x2e252:
        result(0);
        return return_to_caller(24);
    case 0x2e3b2:
        word(0, m68k_read16(CPU.a[7] + 4));
        word(1, CPU.d[0] & TILE_TAG);
        cmp16(CPU.d[1], TILE_TAG);
        return resume(50, CPU.z ? 0x2e3c2 : 0x2e3d4);
    case 0x2e3c2:
        word(1, (CPU.d[0] & 0x3f00) >> 2);
        move_word(0, lsr16(CPU.d[0] & 0x7e, 1) | CPU.d[1]);
        return return_to_caller(76);
    case 0x2e3d4:
        move_word(0, CPU.d[0] & HANDLE_MASK);
        return return_to_caller(28);
    default: abort();
    }
}

/* $01A8D8 returns the occupant, preferring units. $01A934 and $01A96E
 * query one pool. In each four-byte cell, byte 2 selects the pool and
 * byte 3 stores a one-based object number. */
static uint32_t occupant(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1a8d8: case 0x1a934: case 0x1a96e:
        word(1, m68k_read16(CPU.a[7] + 4));
        cmp16(CPU.d[1], 4096);
        if (pc == 0x1a8d8) return resume(34, cond_ge() ? 0x1a930 : 0x1a8e2);
        return resume(34, pc + (cond_ge() ? 54 : 10));
    case 0x1a8e2:
        CPU.d[0] = sx16(CPU.d[1]) * 4;
        CPU.a[0] = m68k_read32(TILE_MAP);
        word(2, sub16(m68k_read8(CPU.a[0] + CPU.d[0] + 3), 1));
        return resume(80, CPU.n ? 0x1a930 : 0x1a8f8);
    case 0x1a8f8:
        CPU.d[0] = lsl32(sx16(CPU.d[1]), 2);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 0x10);
        return resume(52, CPU.z ? 0x1a912 : 0x1a906);
    case 0x1a912:
        CPU.d[1] = lsl32(sx16(CPU.d[1]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[1] + 2) & 0x20);
        return resume(68, CPU.z ? 0x1a930 : 0x1a924);
    case 0x1a906: case 0x1a924:
        push_word(CPU.d[2]);
        return call(38, pc == 0x1a906 ? 0x43656 : 0xbafe, pc + 8);
    case 0x1a93e: case 0x1a978: {
        unsigned mask = pc == 0x1a93e ? 0x10 : 0x20;
        CPU.d[0] = lsl32(sx16(CPU.d[1]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & mask);
        return resume(72, pc + (CPU.z ? 44 : 20));
    }
    case 0x1a952: case 0x1a98c:
        CPU.d[1] = sx16(CPU.d[1]) * 4;
        CPU.d[0] = sub32(m68k_read8(CPU.a[0] + CPU.d[1] + 3), 1);
        push_word(CPU.d[0]);
        return call(96, pc == 0x1a952 ? 0x43656 : 0xbafe, pc + 20);
    case 0x1a90e: case 0x1a92c: case 0x1a966: case 0x1a9a0:
        CPU.a[7] += 2;
        return return_to_caller(32);
    case 0x1a930: case 0x1a96a: case 0x1a9a4:
        CPU.a[0] = 0;
        return return_to_caller(24);
    default: abort();
    }
}

/* $005798 compares X and Y to the scenario's half-open rectangle. */
static uint32_t inside_map(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x5798: {
        uint16_t tile = m68k_read16(CPU.a[7] + 4);
        word(0, tile & 63);
        word(1, tile >> 6);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[0] = 0x6ce7a;
        word(3, lsl16(m68k_read16(0xffc068), 3));
        word(4, m68k_read16(CPU.a[0] + sx16(CPU.d[3])));
        cmp16(CPU.d[0], CPU.d[4]);
        return resume(148, cond_lt() ? 0x57de : 0x57be);
    }
    case 0x57be: case 0x57ce: {
        bool x = pc == 0x57be;
        uint32_t extent = CPU.a[0] + sx16(CPU.d[3]) + (x ? 4 : 6);
        word(4, add16(CPU.d[4], m68k_read16(extent)));
        cmp16(CPU.d[x ? 0 : 1], CPU.d[4]);
        return resume(28, cond_ge() ? 0x57de : pc + 8);
    }
    case 0x57c6:
        word(4, m68k_read16(CPU.a[0] + sx16(CPU.d[3]) + 2));
        cmp16(CPU.d[1], CPU.d[4]);
        return resume(28, cond_lt() ? 0x57de : 0x57ce);
    case 0x57d6: case 0x57de:
        result(pc == 0x57d6);
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* $0114EC. Same approximate metric as $0115CE, on integral tile
 * indices. MOVEM.W sign extends the inputs before the word masks. */
static uint32_t tile_distance(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x114ec:
        CPU.d[0] = sx16(m68k_read16(sp + 4));
        CPU.d[1] = sx16(m68k_read16(sp + 6));
        word(1, CPU.d[1] & 63);
        word(0, sub16(CPU.d[0] & 63, CPU.d[1]));
        return resume(58, cond_ge() ? 0x11500 : 0x114fe);
    case 0x114fe:
        word(0, sub16(0, CPU.d[0]));
        return resume(4, 0x11500);
    case 0x11500:
        CPU.a[0] = sx16(CPU.d[0]);
        for (int i = 0; i < 2; i++) {
            CPU.d[i] = sx16(m68k_read16(sp + 4 + 2 * i));
            word(i, (CPU.d[i] >> 6) & 63);
        }
        CPU.d[1] = sub32(CPU.d[1], CPU.d[0]);
        return resume(94, cond_ge() ? 0x1151a : 0x11518);
    case 0x11518:
        word(1, sub16(0, CPU.d[1]));
        return resume(4, 0x1151a);
    case 0x1151a:
        word(0, CPU.a[0]);
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(18, cond_ge() ? 0x11524 : 0x11520);
    case 0x11520:
        word(0, asr16(CPU.d[0], 1));
        return resume(24, 0x11526);
    case 0x11524:
        word(1, asr16(CPU.d[1], 1));
        return resume(14, 0x11526);
    case 0x11526:
        word(0, add16(CPU.d[0], CPU.d[1]));
        return return_to_caller(20);
    default: abort();
    }
}

/* $0057E6. A cell's low nine bits select the ground graphic. Class
 * 13 in the upper seven bits overrides the ground classification.
 * The shift of the high byte leaves cell bit 8 in X. */
static uint32_t terrain_class(void) {
    switch (m68k_cur_block) {
    case 0x57e6: {
        CPU.a[1] = MAP_CELLS;
        uint16_t offset = m68k_read16(CPU.a[7] + 4) * 4;
        uint16_t cell = m68k_read16(CPU.a[1] + sx16(offset));
        word(0, sx8(m68k_read8(TERRAIN_TABLE + (cell & 511))));
        word(1, m68k_read8(TERRAIN_TABLE + lsr16(cell >> 8, 1)));
        cmp16(CPU.d[1], 13);
        return resume(166, CPU.z ? 0x5814 : 0x5816);
    }
    case 0x5814:
        move_word(0, CPU.d[1]);
        return resume(4, 0x5816);
    case 0x5816:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn tile_lookup(uint32_t pc) {
    if (pc >= 0x57e6 && pc <= 0x5816) return terrain_class;
    if (pc >= 0x114ec && pc <= 0x11526) return tile_distance;
    if (pc >= 0x5798 && pc <= 0x57de) return inside_map;
    if (pc >= 0x1a8d8 && pc <= 0x1a9a4) return occupant;
    if ((pc >= 0x2e1f6 && pc <= 0x2e252) || (pc >= 0x2e3b2 && pc <= 0x2e3d4))
        return reference_tile;
    return NULL;
}
