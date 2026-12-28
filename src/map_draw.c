/* $005EDE (stack argument) and $005EE2 (D0). A visible map cell
 * occupies four columns and up to four rows of both VDP name tables.
 * Its ground index uses 9 bits, leaving 7 for the overlay. */
#include "unit_internal.h"

enum {
    CELLS = 0xff7d9c, PATTERNS = 0x4ade8,
    SCROLL_X = 0xffe3ec, SCROLL_Y = 0xffe3ee,
    PLANE_A = 0xffe022, PLANE_B = 0xffe024
};

/* Split a VRAM address across the two control words. Leave all four
 * commands in D0-D3 and stack the flags from the final SWAP. */
static void row_commands(uint32_t base) {
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t address = (base & 0xffff0000u) | (uint16_t)(base + i * 128);
        uint32_t shifted = lsl32(address, 2);
        uint16_t first = lsr16(shifted, 2) | CPU.d[5];
        CPU.d[i] = ((uint32_t)first << 16) | (shifted >> 16);
    }
    flags_logic32(CPU.d[3]);
    mask_interrupts();
}

static void two_rows(unsigned source, unsigned first) {
    for (unsigned row = first; row < first + 2; ++row) {
        m68k_write32(CPU.a[2], CPU.d[row]);
        for (unsigned pair = 0; pair < 2; ++pair) {
            uint32_t data = m68k_read32(CPU.a[source]);
            if (row != 3 || !pair) CPU.a[source] += 4;
            m68k_write32(CPU.a[3], data);
            flags_logic32(data);
        }
    }
}

static uint32_t draw_cell(void) {
    switch (m68k_cur_block) {
    case 0x5ede:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(12, 0x5ee2);
    case 0x5ee2:
        result(CPU.d[0] & 0x3fff);
        save(CPU.a[3]);
        save(CPU.a[2]);
        for (int i = 7; i >= 2; --i) save(CPU.d[i]);
        CPU.d[2] = CPU.d[4] = CPU.d[0];
        mask_interrupts();
        word(1, m68k_read16(SCROLL_X) & 0xffe0);
        word(0, sub16((CPU.d[0] & 63) * 32, CPU.d[1]));
        return resume(194, cond_lt() ? 0x6084 : 0x5f0a);
    case 0x5f0a:
        cmp16(CPU.d[0], m68k_read16(0xffe00a));
        return resume(22, cond_gt() ? 0x6084 : 0x5f12);
    case 0x5f12:
        word(0, lsr16(CPU.d[0], 2));
        word(4, (CPU.d[4] & 0xfc0) >> 1);
        word(7, 1);
        word(6, sub16(CPU.d[4], m68k_read16(0xffe3c0)));
        cmp16(CPU.d[6], 216);
        return resume(86, cond_lt() ? 0x5f2c : 0x5f2a);
    case 0x5f2a:
        move_word(7, 0);
        return resume(4, 0x5f2c);
    case 0x5f2c:
        word(1, m68k_read16(SCROLL_Y) & 0xffe0);
        word(4, add16(CPU.d[4] - CPU.d[1], 7));
        return resume(46, cond_lt() ? 0x6084 : 0x5f3c);
    case 0x5f3c:
        word(4, sub16(CPU.d[4], 7));
        cmp16(CPU.d[4], 224);
        return resume(30, cond_gt() ? 0x6084 : 0x5f46);
    case 0x5f46:
        word(4, CPU.d[4] << 4);
        word(1, (-m68k_read16(0xffe3b6) & 0x1e0) >> 2);
        word(0, add16(CPU.d[0], CPU.d[1]));
        cmp16(CPU.d[0], 128);
        return resume(82, cond_lt() ? 0x5f60 : 0x5f5c);
    case 0x5f5c:
        word(0, sub16(CPU.d[0], 128));
        return resume(12, 0x5f60);
    case 0x5f60: {
        word(1, (m68k_read16(0xffe3ba) & 0x1e0) << 4);
        word(4, add16(CPU.d[4], CPU.d[1]) & 0xffc);
        CPU.a[0] = CELLS;
        uint32_t cell = CELLS + sx16(CPU.d[2] << 2);
        word(3, m68k_read8(cell) & 0xfe);
        word(2, lsl16(m68k_read16(cell) & 511, 5));
        flags_logic8(m68k_read8(0xffc198));
        return resume(180, CPU.z ? 0x5f9a : 0x5f92);
    }
    case 0x5f92:
        cmp16(CPU.d[3], 0x67);
        return resume(22, cond_lt() ? 0x5f9a : 0x5f98);
    case 0x5f98:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x5f9a);
    case 0x5f9a:
        CPU.cycles += 490;
        CPU.d[3] = sx16(CPU.d[3]);
        word(3, CPU.d[3] << 4);
        CPU.a[0] = PATTERNS + CPU.d[2];
        CPU.a[1] = PATTERNS + CPU.d[3];
        word(4, CPU.d[4] + CPU.d[0]);
        CPU.d[0] = CPU.d[4];
        word(0, CPU.d[0] + m68k_read16(PLANE_B));
        word(4, CPU.d[4] + m68k_read16(PLANE_A));
        word(5, 0x4000);
        CPU.a[2] = 0xc00004;
        CPU.a[3] = 0xc00000;
        row_commands(CPU.d[0]);
        m68k_write16(CPU.a[2], 0x8f02);
        two_rows(0, 0);
        flags_logic16(CPU.d[7]);
        return CPU.z ? 0x6020 : 0x6014;
    case 0x6014:
        CPU.cycles += 104;
        two_rows(0, 2);
        return 0x6020;
    case 0x6020:
        CPU.cycles += 352;
        restore_sr();
        row_commands(CPU.d[4]);
        two_rows(1, 0);
        flags_logic16(CPU.d[7]);
        return CPU.z ? 0x607a : 0x606e;
    case 0x606e:
        CPU.cycles += 104;
        two_rows(1, 2);
        return 0x607a;
    case 0x607a:
        restore_sr();
        break;
    case 0x6084:
        result(0);
        break;
    default: abort();
    }
    restore_sr();
    for (int i = 2; i <= 7; ++i) CPU.d[i] = restore();
    CPU.a[2] = restore();
    CPU.a[3] = restore();
    return return_to_caller(108);
}

/* $005DE6 tests packed 8.8 coordinates against the 11 by 8 tile
 * window. The scroll origin is in pixels, with 32 pixels per tile. */
static uint32_t in_view(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x5de6: case 0x5e04: {
        bool y = pc == 0x5de6;
        if (y) CPU.d[0] = 0;
        uint32_t first = lsr16(m68k_read16(y ? 0xffe3c0 : 0xffe3be), 5);
        CPU.a[0] = first - 1;
        CPU.a[1] = first + (y ? 8 : 11);
        CPU.d[1] = m68k_read8(CPU.a[7] + (y ? 4 : 6));
        cmp32(CPU.a[0], CPU.d[1]);
        return resume(94, cond_ge() ? 0x5e24 : pc + 26);
    }
    case 0x5e00: case 0x5e1e:
        cmp32(CPU.a[1], CPU.d[1]);
        return resume(16, cond_le() ? 0x5e24 : pc + 4);
    case 0x5e22:
        result(1);
        return resume(8, 0x5e24);
    case 0x5e24:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn map_draw_lookup(uint32_t pc) {
    if (pc >= 0x5de6 && pc <= 0x5e24) return in_view;
    if (pc >= 0x5ede && pc <= 0x6084) return draw_cell;
    return NULL;
}
