/* $00EDAE. Construct the wall connection table once in guest RAM.
 * A change can request one additional pass over neighboring walls.
 * Those calls receive a zero propagation flag. */
#include "unit_internal.h"

enum {
    READY = 0xffd5b0, CONNECTIONS = 0xffd5b4, BASE_TILE = 0xffc234,
    DIRECTIONS = 0x6ba6c, INITIAL = 0x6ba74, KEYS = 0x6bb74
};

static uint32_t init_wall(void) {
    switch (m68k_cur_block) {
    case 0xedae:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[7] + 40));
        CPU.a[4] = sx16(m68k_read16(CPU.a[7] + 42));
        flags_logic16(m68k_read16(READY));
        return resume(142, CPU.z ? 0xedc4 : 0xee30);
    case 0xedc4:
        m68k_write16(READY, 1);
        CPU.a[3] = INITIAL;
        CPU.a[2] = CONNECTIONS;
        CPU.d[4] = 0;
        flags_logic32(0);
        CPU.a[0] = 256;
        return resume(76, 0xedde);
    case 0xedde:
        m68k_write8(CPU.a[2]++, m68k_read8(CPU.a[3]++));
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], CPU.a[0]);
        return resume(34, cond_lt() ? 0xedde : 0xede6);
    case 0xede6:
        CPU.a[3] = CONNECTIONS;
        CPU.d[4] = 0;
        flags_logic32(0);
        CPU.a[2] = KEYS;
        CPU.a[0] = 74;
        return resume(56, 0xedf8);
    case 0xedf8:
        word(2, m68k_read8(CPU.a[2]++));
        m68k_write8(CPU.a[3] + sx16(CPU.d[2]), CPU.d[4]);
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], CPU.a[0]);
        return resume(48, cond_lt() ? 0xedf8 : 0xee06);
    case 0xee06:
        m68k_write8(CPU.a[3] + 10, 1);
        m68k_write8(CPU.a[3] + 8, 1);
        m68k_write8(CPU.a[3] + 1, 3);
        m68k_write8(CPU.a[3] + 5, 3);
        m68k_write8(CPU.a[3] + 34, 13);
        m68k_write8(CPU.a[3] + 136, 14);
        m68k_write8(CPU.a[3] + 68, 17);
        flags_logic8(17);
        return resume(112, 0xee30);
    default: abort();
    }
}

static uint32_t connect_wall(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xee30:
        CPU.d[5] = CPU.d[4] = 0;
        slot_word(CPU.d[3]);
        return call(48, 0x57e6, 0xee3c);
    case 0xee3c:
        cmp16(CPU.d[0], 13);
        return resume(22, CPU.z ? 0xee46 : 0xee42);
    case 0xee42: case 0xee46:
        result(pc == 0xee46);
        return resume(pc == 0xee46 ? 8 : 18, 0xee48);
    case 0xee48:
        CPU.a[3] = sx16(CPU.d[0]);
        CPU.d[6] = 0;
        flags_logic32(0);
        CPU.a[2] = DIRECTIONS;
        return resume(32, 0xee52);
    case 0xee52:
        word(7, add16(CPU.d[3], m68k_read16(CPU.a[2])));
        move_word(0, CPU.a[4]);
        return resume(26, CPU.z ? 0xee74 : 0xee5a);
    case 0xee5a: case 0xee78: case 0xee8c:
        slot_word(CPU.d[7]);
        return call(36, 0x57e6, pc + 8);
    case 0xee62: case 0xee80:
        cmp16(CPU.d[0], 11);
        return resume(22, CPU.z ? pc + 6 : pc == 0xee62 ? 0xee74 : 0xee8c);
    case 0xee68:
        slot_word(0);
        push_word(CPU.d[7]);
        return call(46, 0xedae, 0xee72);
    case 0xee72:
        CPU.a[7] += 2;
        return resume(16, 0xee74);
    case 0xee74:
        move_word(0, CPU.a[3]);
        return resume(14, CPU.z ? 0xee78 : 0xeea6);
    case 0xee86: case 0xee9a:
        CPU.d[0] = lsl16(1, CPU.d[6] & 63);
        move_word(4, CPU.d[4] | CPU.d[0]);
        if (pc == 0xee86) return resume(26, 0xee8c);
        move_word(5, CPU.d[5] | CPU.d[0]);
        return resume(52, 0xeea6);
    case 0xee94:
        cmp16(CPU.d[0], 13);
        return resume(22, CPU.z ? 0xee9a : 0xeea6);
    case 0xeea6:
        CPU.a[2] += 2;
        word(6, add16(CPU.d[6], 1));
        cmp16(CPU.d[6], 4);
        return resume(46, cond_lt() ? 0xee52 : 0xeeb0);
    case 0xeeb0:
        /* D5 tracked ruined walls. The ROM then clears it before
         * indexing, so only the low nibble of the mask contributes. */
        CPU.d[5] = 0;
        move_word(0, CPU.a[3]);
        return resume(22, CPU.z ? 0xeeb6 : 0xef18);
    case 0xeeb6:
        CPU.d[4] = sx16(CPU.d[4]);
        CPU.d[5] = add32(sx16(lsl16(CPU.d[5], 4)), CPU.d[4]);
        word(2, m68k_read8(CONNECTIONS + CPU.d[5]));
        word(4, add16(m68k_read16(BASE_TILE) + CPU.d[2], 1));
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        word(0, m68k_read16(CPU.a[1] + CPU.d[0]) & 511);
        cmp16(CPU.d[4], CPU.d[0]);
        return resume(184, CPU.z ? 0xef18 : 0xeeee);
    case 0xeeee:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] += CPU.d[0];
        word(4, CPU.d[4] & 511);
        m68k_write16(CPU.a[1], add16(m68k_read16(CPU.a[1]) & 0xfe00, CPU.d[4]));
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        push_word(CPU.d[3]);
        return call(140, 0x19a8c, 0xef12);
    case 0xef12: case 0xef18:
        CPU.a[7] += pc == 0xef12 ? 8 : 4;
        result(pc == 0xef12);
        return resume(pc == 0xef12 ? 34 : 24, 0xef1c);
    case 0xef1c:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

native_fn wall_lookup(uint32_t pc) {
    if (pc >= 0xedae && pc <= 0xee06) return init_wall;
    if (pc >= 0xee30 && pc <= 0xef1c) return connect_wall;
    return NULL;
}
