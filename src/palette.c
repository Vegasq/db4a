/* $57A clears the selected channels and fades up from black.
 * $628 reads the active CRAM range and darkens each channel by one
 * step per pass. $6C8 walks each channel toward a target palette.
 * The caller can install a per-frame callback at $FFE012. */
#include "unit_internal.h"

enum { COLORS = 0xffffe2b4, DELAY = 0xffffe010, CALLBACK = 0xffffe012 };

static uint32_t fade_out(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x628:
        save(CPU.a[2]);
        for (int i = 6; i >= 2; --i) save(CPU.d[i]);
        return call(78, 0xfe4, 0x630);
    case 0x630:
        CPU.cycles += 96;
        word(0, add16(CPU.d[0], CPU.d[0]));
        word(5, CPU.d[0]);
        CPU.a[2] = COLORS + sx16(CPU.d[0]);
        word(6, CPU.d[1]);
        word(1, sub16(CPU.d[1], 1));
        mask_interrupts();
        move_word(0, CPU.d[5]);
        CPU.d[1] = 0x20;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x64c);
    case 0x64c:
        CPU.a[0] = CPU.a[2];
        move_word(0, CPU.d[1]);
        return resume(8, 0x650);
    case 0x650: {
        CPU.cycles += 30;
        uint16_t color = m68k_read16(0xc00000);
        m68k_write16(CPU.a[0], color);
        CPU.a[0] += 2;
        flags_logic16(color);
        return dbra_word(0) ? 0x650 : 0x65a;
    }
    case 0x65a:
        CPU.cycles += 8;
        restore_sr();
        return 0x65c;
    case 0x65c:
        word(0, sub16(CPU.d[6], 1));
        CPU.a[0] = CPU.a[2];
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(24, 0x664);
    case 0x664:
        move_word(1, m68k_read16(CPU.a[0]));
        return resume(18, CPU.z ? 0x668 : 0x66c);
    case 0x668:
        word(4, add16(CPU.d[4], 1));
        return resume(18, 0x690);
    case 0x66c: case 0x678:
        move_word(pc == 0x66c ? 2 : 3, CPU.d[1] & (pc == 0x66c ? 0xe0 : 0xe00));
        return resume(26, pc + (CPU.z ? 12 : 8));
    case 0x674: case 0x680: {
        unsigned reg = pc == 0x674 ? 2 : 3;
        word(reg, sub16(CPU.d[reg], reg == 2 ? 32 : 512));
        return resume(12, pc + 4);
    }
    case 0x684:
        move_word(1, CPU.d[1] & 14);
        return resume(22, CPU.z ? 0x68c : 0x68a);
    case 0x68a:
        word(1, sub16(CPU.d[1], 2));
        return resume(8, 0x68c);
    case 0x68c:
        move_word(1, CPU.d[1] | CPU.d[2] | CPU.d[3]);
        return resume(8, 0x690);
    case 0x690:
        m68k_write16(CPU.a[0], CPU.d[1]);
        CPU.a[0] += 2;
        flags_logic16(CPU.d[1]);
        return resume(18, dbra_word(0) ? 0x664 : 0x696);
    case 0x696:
        word(0, 0x102);
        CPU.a[0] = CPU.a[2];
        CPU.d[1] = (CPU.d[5] << 16) | (uint16_t)CPU.d[6];
        flags_logic16(CPU.d[1]);
        return call(48, 0x38e, 0x6a6);
    case 0x6a6:
        word(2, sub16(m68k_read16(DELAY), 1));
        return resume(20, 0x6ac);
    case 0x6ac:
        result(m68k_read32(CALLBACK));
        return resume(26, CPU.z ? 0x6b6 : 0x6b2);
    case 0x6b2:
        CPU.a[0] = CPU.d[0];
        return call(24, CPU.a[0], 0x6b6);
    case 0x6b6: return call(18, 0xfd4, 0x6ba);
    case 0x6ba: return resume(10, dbra_word(2) ? 0x6ac : 0x6be);
    case 0x6be:
        cmp16(CPU.d[4], CPU.d[6]);
        return resume(14, CPU.z ? 0x6c2 : 0x65c);
    case 0x6c2:
        for (int i = 2; i <= 6; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

static uint32_t fade_to(void) {
    uint32_t pc = m68k_cur_block;
    bool from_black = pc < 0x628;
    switch (pc) {
    case 0x57a: case 0x6c8:
        save_regs(2, 7, 2, 5);
        return call(110, 0xfe4, pc + 8);
    case 0x582: case 0x6d0:
        word(0, add16(CPU.d[0], CPU.d[0]));
        CPU.a[2] = COLORS + sx16(CPU.d[0]);
        CPU.a[3] = CPU.a[0] + sx16(CPU.d[0]);
        CPU.a[4] = sx16(CPU.d[1]);
        CPU.a[5] = sx16(CPU.d[0]);
        word(1, sub16(CPU.d[1], 1));
        if (from_black) {
            move_word(0, CPU.d[1]);
            CPU.a[1] = CPU.a[2];
            return resume(64, 0x598);
        }
        return resume(56, 0x6e2);
    case 0x598:
        m68k_write16(CPU.a[1], 0);
        CPU.a[1] += 2;
        flags_logic16(0);
        return resume(18, dbra_word(1) ? 0x598 : 0x59e);
    case 0x59e: case 0x6e2:
        CPU.a[1] = CPU.a[2];
        CPU.a[0] = CPU.a[3];
        word(0, sub16(CPU.a[4], 1));
        CPU.d[7] = 0;
        flags_logic32(0);
        return resume(28, pc + 10);
    case 0x5a8: case 0x6ec:
        word(1, m68k_read16(CPU.a[0]));
        CPU.a[0] += 2;
        word(4, m68k_read16(CPU.a[1]));
        cmp16(CPU.d[4], CPU.d[1]);
        return resume(30, pc + (CPU.z ? 8 : 12));
    case 0x5b0: case 0x6f4:
        word(7, add16(CPU.d[7], 1));
        return resume(18, from_black ? 0x5ee : 0x748);
    case 0x5b4: case 0x6f8:
        for (int reg = 1; reg <= 4; reg += 3) {
            word(reg + 1, CPU.d[reg] & 0xe0);
            word(reg + 2, CPU.d[reg] & 0xe00);
            word(reg, CPU.d[reg] & 14);
        }
        cmp16(CPU.d[4], CPU.d[1]);
        if (from_black) return resume(102, CPU.z ? 0x5da : 0x5d8);
        return resume(102, CPU.z ? 0x724 : 0x71c);
    case 0x5d8: case 0x5de: case 0x5e6: {
        unsigned reg = pc == 0x5d8 ? 4 : pc == 0x5de ? 5 : 6;
        word(reg, add16(CPU.d[reg], 2u << (4*(reg-4))));
        return resume(reg == 4 ? 8 : 12, pc + (reg == 4 ? 2 : 4));
    }
    case 0x5da: case 0x5e2: {
        unsigned reg = pc == 0x5da ? 2 : 3;
        cmp16(CPU.d[reg+3], CPU.d[reg]);
        return resume(14, pc + (CPU.z ? 8 : 4));
    }
    case 0x71c: return resume(10, cond_lt() ? 0x722 : 0x71e);
    case 0x71e: case 0x722:
        word(4, pc == 0x71e ? sub16(CPU.d[4], 2) : add16(CPU.d[4], 2));
        return resume(pc == 0x71e ? 18 : 8, 0x724);
    case 0x724: case 0x734: {
        unsigned reg = pc == 0x724 ? 5 : 6;
        cmp16(CPU.d[reg], CPU.d[reg-3]);
        return resume(14, pc + (CPU.z ? 16 : 4));
    }
    case 0x728: case 0x738: return resume(10, pc + (cond_lt() ? 8 : 2));
    case 0x72a: case 0x73a: case 0x730: case 0x740: {
        unsigned reg = pc < 0x734 ? 5 : 6, step = reg == 5 ? 32 : 512;
        bool up = pc == 0x730 || pc == 0x740;
        word(reg, up ? add16(CPU.d[reg], step) : sub16(CPU.d[reg], step));
        return resume(up ? 12 : 22, reg == 5 ? 0x734 : 0x744);
    }
    case 0x5ea: case 0x744:
        move_word(4, CPU.d[4] | CPU.d[5] | CPU.d[6]);
        return resume(8, pc + 4);
    case 0x5ee: case 0x748:
        m68k_write16(CPU.a[1], CPU.d[4]);
        CPU.a[1] += 2;
        flags_logic16(CPU.d[4]);
        return resume(18, dbra_word(0) ? (from_black ? 0x5a8 : 0x6ec) : pc + 6);
    case 0x5f4: case 0x74e:
        word(0, 0x102);
        CPU.a[0] = CPU.a[2];
        CPU.d[1] = (CPU.a[5] << 16) | (uint16_t)CPU.a[4];
        flags_logic16(CPU.d[1]);
        return call(48, 0x38e, pc + 16);
    case 0x604: case 0x75e:
        word(2, sub16(m68k_read16(DELAY), 1));
        return resume(20, pc + 6);
    case 0x60a: case 0x764:
        result(m68k_read32(CALLBACK));
        if (from_black) return resume(26, CPU.z ? 0x614 : 0x610);
        return resume(26, CPU.z ? 0x770 : 0x76a);
    case 0x610: case 0x76a:
        CPU.a[0] = CPU.d[0];
        return call(24, CPU.a[0], pc + 4);
    case 0x76e: return resume(10, CPU.c ? 0x770 : 0x782);
    case 0x614: case 0x770: return call(18, 0xfd4, pc + 4);
    case 0x618: return resume(10, dbra_word(2) ? 0x60a : 0x61c);
    case 0x61c:
        cmp16(CPU.d[7], CPU.a[4]);
        return resume(14, CPU.z ? 0x622 : 0x59e);
    case 0x774: return resume(10, dbra_word(2) ? 0x764 : 0x778);
    case 0x778:
        cmp16(CPU.d[7], CPU.a[4]);
        return resume(14, CPU.z ? 0x77e : 0x6e2);
    case 0x77e:
        CPU.x = CPU.c = 1;
        return resume(12, 0x782);
    case 0x622: case 0x782:
        restore_regs(2, 7, 2, 5);
        return return_to_caller(108);
    default: abort();
    }
}

static uint32_t full_palette(void) {
    switch (m68k_cur_block) {
    case 0xa8a: return resume(10, 0xa96);
    case 0xa8c:
        CPU.d[0] = 0;
        CPU.d[1] = 64;
        flags_logic32(64);
        return call(34, 0x628, 0xa94);
    case 0xa94: return return_to_caller(16);
    case 0xa96: return call(18, 0xfe4, 0xa9a);
    case 0xa9a:
        CPU.cycles += 68;
        m68k_write16(0xc00004, 0x8164);
        m68k_write16(0xffffe00c, 0x8164);
        CPU.d[0] = 0;
        CPU.d[1] = 64;
        flags_logic32(64);
        return 0x6c8;
    default: abort();
    }
}

native_fn palette_lookup(uint32_t pc) {
    if (pc >= 0x628 && pc <= 0x6c2) return fade_out;
    if ((pc >= 0x57a && pc <= 0x622) || (pc >= 0x6c8 && pc <= 0x782)) return fade_to;
    if (pc >= 0xa8a && pc <= 0xa9a) return full_palette;
    return NULL;
}
