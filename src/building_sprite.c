/* Status icons share one sprite handle in each building and have a
 * separate latch byte indexed by the building number. */
#include "unit_internal.h"

enum { LATCHES = 0xffc868, POOL = 0xfffff3a8, ICON = 16 };

static uint32_t hide_icon(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x9a2e: case 0x9a32: case 0x9a36:
        result(pc == 0x9a2e ? 1 : pc == 0x9a32 ? 0 : 2);
        return resume(pc == 0x9a36 ? 8 : 18, 0x9a38);
    case 0x9a38: {
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        CPU.d[1] = m68k_read16(CPU.a[0]);
        CPU.a[1] = LATCHES + CPU.d[1];
        uint8_t old = m68k_read8(CPU.a[1]), mask = 1 << (CPU.d[0] & 7);
        m68k_write8(CPU.a[1], old & ~mask);
        flags_logic16(CPU.d[1]);
        CPU.z = !(old & mask);
        return resume(84, CPU.z ? 0x9a60 : 0x9a4c);
    }
    case 0x9a4c:
        move_word(0, m68k_read16(CPU.a[0] + ICON));
        return resume(22, CPU.z ? 0x9a60 : 0x9a52);
    case 0x9a52:
        m68k_write16(CPU.a[0] + ICON, 0);
        flags_logic16(0);
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = POOL;
        return call(48, 0x1360, 0x9a60);
    case 0x9a60: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t show_icon(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x9a62: case 0x9ad6: case 0x9b26:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        save(CPU.d[2]);
        CPU.a[3] = m68k_read32(CPU.a[7] + 20);
        CPU.d[0] = m68k_read16(CPU.a[3]);
        CPU.a[2] = LATCHES + CPU.d[0];
        if (pc == 0x9ad6) CPU.a[0] = 0x658e0;
        else {
            word(0, lsl16(m68k_read16(CPU.a[7] + 24), 2));
            CPU.a[0] = m68k_read32((pc == 0x9a62 ? 0x9ab6 : 0x659f6) + sx16(CPU.d[0]));
        }
        move_word(0, m68k_read16(CPU.a[3] + ICON));
        if (pc == 0x9a62) return resume(170, CPU.z ? 0x9a8e : 0x9a86);
        if (pc == 0x9ad6) return resume(146, CPU.z ? 0x9afe : 0x9af6);
        return resume(190, CPU.z ? 0x9b58 : 0x9b50);
    case 0x9a86: case 0x9af6: case 0x9b50:
        CPU.a[1] = sx16(CPU.d[0]);
        m68k_write32(CPU.a[1] + 8, CPU.a[0]);
        flags_logic32(CPU.a[0]);
        return resume(30, pc + 38);
    case 0x9a8e: case 0x9afe: case 0x9b58:
        m68k_write8(CPU.a[3] + 14, 3);
        CPU.d[0] = add32(10, CPU.a[3]);
        CPU.d[1] = pc == 0x9a8e ? 0x6060000 : pc == 0x9afe ? 0x3030000 : 0x7070000;
        flags_logic32(CPU.d[1]);
        CPU.a[1] = POOL;
        return call(76, 0x1000, pc + 24);
    case 0x9aa6: case 0x9b16: case 0x9b70:
        m68k_write16(CPU.a[3] + ICON, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        if (pc == 0x9aa6) return resume(12, 0x9aaa);
        return resume(22, pc + (CPU.z ? 10 : 6));
    case 0x9aaa: return resume(10, CPU.z ? 0x9ab0 : 0x9aac);
    case 0x9aac: case 0x9b1c: case 0x9b76: {
        uint8_t mask = pc == 0x9aac ? 2 : pc == 0x9b1c ? 1 : 4;
        uint8_t old = m68k_read8(CPU.a[2]);
        CPU.z = !(old & mask);
        m68k_write8(CPU.a[2], old | mask);
        return resume(16, pc + 4);
    }
    case 0x9ab0: case 0x9b20: case 0x9b7a:
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* $B3E0 stamps a house-colored flag in the map overlay and immediately
 * mirrors the visible rows to plane A. Use the same 16-bit wrapping and
 * row clipping as the name-table redraw routine. */
static uint32_t flag_address(uint32_t address) {
    uint32_t shifted = address << 2;
    return ((uint32_t)(lsr16(shifted, 2) | 0x4000) << 16) | (shifted >> 16);
}

static uint32_t draw_flag(void) {
    switch (m68k_cur_block) {
    case 0xb3e0: {
        CPU.a[0] = m68k_read32(CPU.a[7] + 12);
        uint8_t old = m68k_read8(CPU.a[0] + 1);
        CPU.z = !(old & 16);
        m68k_write8(CPU.a[0] + 1, old | 16);
        return resume(46, CPU.z ? 0xb3ee : 0xb52a);
    }
    case 0xb3ee:
        CPU.d[0] = m68k_read32(CPU.a[7] + 4);
        CPU.a[0] = sx16(m68k_read16(CPU.a[7] + 8));
        CPU.a[1] = sx16(m68k_read16(CPU.a[7] + 10));
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 2; --i) save(CPU.d[i]);
        word(4, (uint16_t)CPU.d[0] >> 3);
        word(5, add16(CPU.d[0] >> 24, 1));
        word(6, CPU.a[0]);
        cmp16(CPU.d[6], 6);
        return resume(216, cond_lt() ? 0xb418 : 0xb416);
    case 0xb416:
        word(5, add16(CPU.d[5], 1));
        return resume(8, 0xb418);
    case 0xb418: {
        CPU.d[5] = (uint16_t)CPU.d[5] * 256u;
        word(4, (((uint16_t)CPU.d[4] >> 3) & 0xfffc) + CPU.d[5]);
        CPU.a[3] = MAP_CELLS + sx16(CPU.d[4]);
        uint8_t ground_bit = m68k_read8(CPU.a[3]) & 1;
        m68k_write8(CPU.a[3], ground_bit);
        m68k_write8(CPU.a[3], ground_bit + (CPU.a[1] + 22) * 2);
        CPU.d[4] = sx16(CPU.d[0] >> 16);
        word(3, CPU.a[0]);
        word(5, CPU.d[1]);
        word(6, CPU.a[1]);
        word(1, m68k_read16(0xffe3ec) & 0xffe0);
        word(0, sub16((uint16_t)CPU.d[0] >> 3, CPU.d[1]));
        return resume(252, cond_lt() ? 0xb524 : 0xb456);
    }
    case 0xb456:
        cmp16(CPU.d[0], m68k_read16(0xffe00a));
        return resume(22, cond_gt() ? 0xb524 : 0xb45e);
    case 0xb45e:
        word(0, (uint16_t)CPU.d[0] >> 2);
        word(4, (uint16_t)CPU.d[4] >> 3);
        word(1, m68k_read16(0xffe3ee));
        word(7, CPU.d[4] - CPU.d[1]);
        word(1, CPU.d[1] & 0xffe0);
        word(3, CPU.d[3] * 2);
        CPU.a[4] = 0xb3d0;
        word(4, add16(CPU.d[4] - CPU.d[1], m68k_read16(CPU.a[4] + sx16(CPU.d[3]))));
        return resume(108, cond_lt() ? 0xb524 : 0xb47e);
    case 0xb47e:
        word(7, add16(CPU.d[7], m68k_read16(CPU.a[4] + sx16(CPU.d[3]))));
        cmp16(CPU.d[4], 240);
        return resume(36, cond_gt() ? 0xb524 : 0xb48a);
    case 0xb48a:
        word(4, CPU.d[4] << 4);
        word(1, ((-m68k_read16(0xffe3b6)) & 0x1e0) >> 2);
        word(0, add16(CPU.d[0], CPU.d[1]));
        cmp16(CPU.d[0], 128);
        return resume(82, cond_lt() ? 0xb4a4 : 0xb4a0);
    case 0xb4a0:
        word(0, sub16(CPU.d[0], 128));
        return resume(12, 0xb4a4);
    case 0xb4a4: {
        CPU.cycles += 400;
        word(1, (m68k_read16(0xffe3ba) & 0x1e0) << 4);
        word(4, (CPU.d[4] + CPU.d[1]) & 0xffc);
        word(5, CPU.d[5] << 3);
        CPU.a[1] = 0x4dae8 + sx16(CPU.d[5]);
        word(4, CPU.d[4] + CPU.d[0]);
        uint32_t address = (CPU.d[4] & 0xffff0000u) |
                           (uint16_t)(CPU.d[4] + m68k_read16(0xffe022));
        word(5, 0x4000);
        CPU.d[0] = flag_address(address);
        CPU.d[1] = flag_address((address & 0xffff0000u) | (uint16_t)(address + 128));
        flags_logic32(CPU.d[1]);
        mask_interrupts();
        CPU.a[2] = 0xc00004;
        CPU.a[3] = 0xc00000;
        m68k_write16(CPU.a[2], 0x8f02);
        CPU.d[6] = m68k_read32(0xb52c + sx16(lsl16(CPU.d[6], 2)));
        CPU.a[0] = m68k_read32(CPU.a[1]);
        CPU.a[1] += 4;
        m68k_write32(CPU.a[2], CPU.d[0]);
        CPU.d[0] = 0x02be02bf | CPU.d[6];
        m68k_write32(CPU.a[3], CPU.d[0]);
        cmp16(CPU.d[7], 232);
        return cond_ge() ? 0xb520 : 0xb512;
    }
    case 0xb512:
        CPU.cycles += 56;
        CPU.a[0] = m68k_read32(CPU.a[1]);
        CPU.a[1] += 4;
        m68k_write32(CPU.a[2], CPU.d[1]);
        result(0x02c002c1 | CPU.d[6]);
        m68k_write32(CPU.a[3], CPU.d[0]);
        return 0xb520;
    case 0xb520:
        restore_sr();
        return resume(18, 0xb526);
    case 0xb524:
        result(0);
        return resume(8, 0xb526);
    case 0xb526:
        for (int i = 2; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return resume(84, 0xb52a);
    case 0xb52a: return return_to_caller(16);
    default: abort();
    }
}

native_fn building_sprite_lookup(uint32_t pc) {
    if (pc >= 0x9a2e && pc <= 0x9a60) return hide_icon;
    /* $9ABA is a block-map artifact inside the pointer table at $9AB6. */
    if ((pc >= 0x9a62 && pc <= 0x9ab0) || (pc >= 0x9ad6 && pc <= 0x9b7a))
        return show_icon;
    if (pc >= 0xb3e0 && pc <= 0xb52a) return draw_flag;
    return NULL;
}
