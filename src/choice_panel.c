/* Static two-position panel. The input handler returns doubled 'A'
 * and 'B' words at rest. The frame handler moves four pixels per tick. */
#include "unit_internal.h"

enum { X = 0xffd714, Y = X + 2, CLOCK = X + 8, DELTA = X + 10, PLANE = 0xffe01e };

static uint32_t copy_lines(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1fc48:
        save_regs(0, 7, 0, 6);
        CPU.a[0] = sx16(m68k_read16(PLANE));
        CPU.a[1] = CPU.a[0] + 0x92c;
        CPU.a[0] += 0x768;
        move_word(0, m68k_read16(CPU.a[7] + 64));
        return resume(194, CPU.z ? 0x1fc62 : 0x1fc66);
    case 0x1fc62:
        CPU.a[0] += 512;
        return resume(12, 0x1fc66);
    case 0x1fc66: case 0x1fc7a: case 0x1fc9a: case 0x1fcba:
        if (pc != 0x1fc66) {
            restore_regs(0, 7, 0, 6);
            CPU.a[0] += 128;
            CPU.a[1] += pc == 0x1fc9a ? 256 : 128;
        }
        word(0, 0x401);
        CPU.d[1] = (CPU.a[1] << 16) | 20;
        flags_logic16(20);
        save_regs(0, 7, 0, 6);
        return pc == 0x1fc66 ? call(180, 0x38e, 0x1fc7a) : call(336, 0x38e, pc + 32);
    case 0x1fcda:
        restore_regs(0, 7, 0, 6);
        restore_regs(0, 7, 0, 6);
        return return_to_caller(280);
    default: abort();
    }
}

static uint32_t cursor(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1fce4:
        CPU.a[0] = sx16(0xe6a8);
        CPU.a[1] = sx16(0xf3a8);
        return call(56, 0x131e, 0x1fcf0);
    case 0x1fcf0:
        CPU.d[0] = (uint32_t)m68k_read16(CPU.a[7] + 4) << 16;
        push_long(CPU.d[0]);
        save(X);
        return call(94, 0x950c, 0x1fd06);
    case 0x1fd06:
        CPU.a[7] += 8;
        m68k_write8(CPU.a[0] + 7, m68k_read8(CPU.a[0] + 7) | 64);
        m68k_write16(X, 176);
        m68k_write16(Y, 144);
        m68k_write16(DELTA, 0);
        m68k_write16(CLOCK, 0);
        flags_logic16(0);
        return return_to_caller(124);
    case 0x1fd2c: return call(24, 0xec0, 0x1fd30);
    case 0x1fd30:
        CPU.z = !(CPU.d[0] & 1);
        return resume(18, CPU.z ? 0x1fd52 : 0x1fd36);
    case 0x1fd52:
        CPU.z = !(CPU.d[0] & 2);
        return resume(18, CPU.z ? 0x1fd72 : 0x1fd58);
    case 0x1fd36: case 0x1fd58:
        flags_logic16(m68k_read16(DELTA));
        return resume(26, CPU.z ? pc + 8 : 0x1fd96);
    case 0x1fd3e:
        cmp16(m68k_read16(Y), 144);
        return resume(34, cond_le() ? 0x1fd72 : 0x1fd48);
    case 0x1fd60:
        cmp16(m68k_read16(Y), 168);
        return resume(34, cond_ge() ? 0x1fd72 : 0x1fd6a);
    case 0x1fd48: case 0x1fd6a: {
        uint16_t delta = pc == 0x1fd48 ? -24 : 24;
        m68k_write16(DELTA, delta);
        flags_logic16(delta);
        return delta == 24 ? resume(20, 0x1fd72) : resume(30, 0x1fd96);
    }
    case 0x1fd72:
        move_word(0, CPU.d[0] & 0xf0);
        return resume(22, CPU.z ? 0x1fd96 : 0x1fd78);
    case 0x1fd78:
        cmp16(m68k_read16(Y), 144);
        return resume(34, CPU.z ? 0x1fd82 : 0x1fd88);
    case 0x1fd82:
        move_word(0, 0x4141);
        return return_to_caller(24);
    case 0x1fd88:
        cmp16(m68k_read16(Y), 168);
        return resume(34, CPU.z ? 0x1fd92 : 0x1fd96);
    case 0x1fd92:
        move_word(0, 0x4242);
        return resume(8, 0x1fd96);
    case 0x1fd96: return return_to_caller(16);
    case 0x1fd98:
        push_long(CPU.d[2]);
        move_word(0, m68k_read16(DELTA));
        return resume(40, CPU.z ? 0x1fdbc : 0x1fda2);
    case 0x1fda2: return resume(10, cond_gt() ? 0x1fdae : 0x1fda4);
    case 0x1fda4:
        word(0, CPU.d[0] + 4);
        m68k_write16(Y, sub16(m68k_read16(Y), 4));
        return resume(38, 0x1fdb6);
    case 0x1fdae:
        word(0, CPU.d[0] - 4);
        m68k_write16(Y, add16(m68k_read16(Y), 4));
        return resume(28, 0x1fdb6);
    case 0x1fdb6:
        m68k_write16(DELTA, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(16, 0x1fdbc);
    case 0x1fdbc:
        CPU.a[0] = sx16(m68k_read16(0xfff3ac));
        return call(36, 0x1088, 0x1fdc4);
    case 0x1fdc4: {
        uint16_t tick = m68k_read16(CLOCK) + 1;
        m68k_write16(CLOCK, tick);
        word(0, 17 * (1 + ((tick >> 4) & 3)));
        CPU.x = 0;
        CPU.a[0] = 0x64246;
        CPU.a[1] = 0xff0000;
        move_word(1, 255);
        return resume(140, 0x1fdee);
    }
    case 0x1fdee:
        byte(2, m68k_read8(CPU.a[0]++));
        flags_logic8(CPU.d[2]);
        return resume(18, CPU.z ? 0x1fdf4 : 0x1fdf2);
    case 0x1fdf2:
        byte(2, CPU.d[0]);
        flags_logic8(CPU.d[2]);
        return resume(4, 0x1fdf4);
    case 0x1fdf4:
        m68k_write8(CPU.a[1]++, CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(18, dbra_word(1) ? 0x1fdee : 0x1fdfa);
    case 0x1fdfa:
        CPU.a[0] = 0xff0000;
        CPU.d[0] = 2;
        CPU.d[1] = 0xf7800080;
        flags_logic32(CPU.d[1]);
        return call(64, 0x38e, 0x1fe0c);
    case 0x1fe0c: return call(24, 0xfd4, 0x1fe10);
    case 0x1fe10:
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return return_to_caller(28);
    default: abort();
    }
}
/* Three direct tile writers. One takes a palette argument, the other
 * two select fixed font banks. CR and LF each advance a full line. */
static uint32_t text(void) {
    uint32_t pc = m68k_cur_block;
    bool custom = pc >= 0x22004;
    uint32_t loop = custom ? 0x2201e : pc >= 0x1fee0 ? 0x1fef4 : 0x1fe72;
    switch (pc) {
    case 0x1fe5e: case 0x1fee0: case 0x22004: {
        uint32_t sp = CPU.a[7];
        if (custom) save_regs(2, 5, 1, 0);
        else save_regs(0, 4, 0, 1);
        CPU.a[0] = m68k_read32(sp + 4);
        word(0, m68k_read16(sp + 8));
        move_word(1, m68k_read16(sp + 10));
        if (custom) word(5, ror16(m68k_read16(sp + 12), 3));
        return call(custom ? 134 : 132, 0xfe4, loop);
    }
    case 0x1fe72: case 0x1fef4: case 0x2201e:
        byte(2, m68k_read8(CPU.a[0]++));
        flags_logic8(CPU.d[2]);
        return resume(18, CPU.z ? loop + (custom ? 102 : 104) : pc + 6);
    case 0x1fe78: case 0x1fefa: case 0x22024:
        cmp8(CPU.d[2], 32);
        return resume(22, cond_ge() ? loop + 34 : pc + 8);
    case 0x1fe80: case 0x1ff02: case 0x2202c:
        cmp8(CPU.d[2], 13);
        return resume(22, pc + (CPU.z ? 14 : 8));
    case 0x1fe88: case 0x1ff0a: case 0x22034:
        cmp8(CPU.d[2], 10);
        return resume(22, CPU.z ? pc + 6 : loop);
    case 0x1fe8e: case 0x1ff10: case 0x2203a:
        word(1, add16(CPU.d[1], 1));
        result(1);
        return resume(26, loop);
    case 0x1fe94: case 0x1ff16: case 0x22040: {
        CPU.cycles += custom ? 282 : 290;
        CPU.d[3] = 128u * (uint16_t)CPU.d[1];
        uint16_t addr = m68k_read16(PLANE) + CPU.d[3];
        word(3, 2*CPU.d[0]);
        addr += CPU.d[3];
        CPU.d[4] = 0x40000000 | ((uint32_t)(addr & 0x3fff) << 16) | (addr >> 14);
        CPU.a[1] = 0xc00000;
        set_sr(0x2700);
        m68k_write32(CPU.a[1] + 4, CPU.d[4]);
        uint16_t tile = pc == 0x1ff16 ? 0x6480 | (CPU.d[2] & 127) :
                        (custom ? CPU.d[5] : 0x2000) | 0x400 | (uint8_t)CPU.d[2];
        move_word(2, tile);
        m68k_write16(CPU.a[1], tile);
        set_sr(0x2000);
        word(0, add16(CPU.d[0], 1));
        return loop;
    }
    case 0x1feda: case 0x1ff5c: case 0x22084:
        if (custom) restore_regs(2, 5, 1, 0);
        else restore_regs(0, 4, 0, 1);
        return return_to_caller(custom ? 60 : 84);
    default: abort();
    }
}

static uint32_t portrait_transfer(void) {
    switch (m68k_cur_block) {
    case 0x2017a:
        save_regs(0, 7, 0, 6);
        word(3, m68k_read16(CPU.a[7] + 64));
        word(0, m68k_read16(CPU.a[7] + 66));
        word(1, m68k_read16(CPU.a[7] + 68));
        CPU.d[2] = 6u * (uint16_t)CPU.d[0];
        CPU.a[0] = 0x20236 + sx16(18*CPU.d[3]) + sx16(CPU.d[2]);
        move_word(2, m68k_read16(CPU.a[0]));
        CPU.a[0] += 2;
        return resume(378, CPU.z ? 0x2020c : 0x201a6);
    case 0x201a6: {
        uint32_t source = m68k_read32(CPU.a[0]) + sx16(CPU.d[1] << 3);
        CPU.d[2] = 12u * (uint16_t)CPU.d[3];
        uint32_t dest = 0x20212 + sx16(CPU.d[2]) + sx16(CPU.d[0] << 2);
        uint32_t base = sx16(m68k_read16(PLANE));
        CPU.a[1] = base + sx16(2*m68k_read16(dest) + 128*m68k_read16(dest + 2));
        word(6, m68k_read16(source + 4)*2);
        word(7, m68k_read16(source + 6) - 1);
        CPU.d[1] = 128u * m68k_read16(source + 2);
        word(0, add16(m68k_read16(source)*2, CPU.d[1]));
        CPU.a[0] = base + sx16(CPU.d[0]);
        return resume(426, 0x201ea);
    }
    case 0x201ea:
        word(0, 0x401);
        CPU.d[1] = (CPU.a[1] << 16) | (uint16_t)CPU.d[6];
        flags_logic16(CPU.d[1]);
        save_regs(0, 7, 0, 6);
        return call(176, 0x38e, 0x201fc);
    case 0x201fc:
        restore_regs(0, 7, 0, 6);
        CPU.a[0] += 128;
        CPU.a[1] += 128;
        return resume(166, dbra_word(7) ? 0x201ea : 0x2020c);
    case 0x2020c:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

static void read_point(unsigned bias) {
    for (unsigned i = 0; i < 2; ++i) {
        word(i, add16(m68k_read16(CPU.a[2]), bias ? bias : CPU.d[i]));
        CPU.a[2] += 2;
    }
    move_word(2, m68k_read16(CPU.a[2]));
    CPU.a[2] += 2;
}

static uint32_t sprite_chain(void) {
    switch (m68k_cur_block) {
    case 0x23efc:
        save_regs(0, 7, 1, 6);
        CPU.d[7] = 9;
        word(3, 0);
        move_word(4, 1);
        CPU.a[4] = 0x962fc;
        CPU.a[1] = 0x962d4;
        return resume(188, 0x23f16);
    case 0x23f16:
        CPU.a[2] = m68k_read32(CPU.a[1]);
        CPU.a[1] += 4;
        read_point(128);
        return resume(60, 0x23f26);
    case 0x23f26:
        m68k_write16(CPU.a[0], CPU.d[1]);
        m68k_write8(CPU.a[0] + 2, CPU.d[2]);
        m68k_write8(CPU.a[0] + 3, CPU.d[4]);
        m68k_write16(CPU.a[0] + 4, CPU.d[3]);
        m68k_write16(CPU.a[0] + 6, CPU.d[0]);
        CPU.a[0] += 8;
        word(4, CPU.d[4] + 1);
        word(2, CPU.d[2]*2);
        word(3, add16(CPU.d[3], m68k_read16(CPU.a[4] + sx16(CPU.d[2]))));
        flags_logic32(m68k_read32(CPU.a[2]));
        return resume(88, CPU.z ? 0x23f44 : 0x23f3c);
    case 0x23f3c:
        read_point(0);
        return resume(34, 0x23f26);
    case 0x23f44: return resume(10, dbra_word(7) ? 0x23f16 : 0x23f48);
    case 0x23f48:
        m68k_write32(CPU.a[0], 0);
        m68k_write32(CPU.a[0] + 4, 0);
        flags_logic32(0);
        restore_regs(0, 7, 1, 6);
        return return_to_caller(184);
    default: abort();
    }
}

native_fn choice_panel_lookup(uint32_t pc) {
    if (pc >= 0x1fc48 && pc <= 0x1fcda) return copy_lines;
    if (pc >= 0x1fce4 && pc <= 0x1fe10) return cursor;
    if ((pc >= 0x1fe5e && pc <= 0x1ff5c) || (pc >= 0x22004 && pc <= 0x22084)) return text;
    if (pc >= 0x2017a && pc <= 0x2020c) return portrait_transfer;
    if (pc >= 0x23efc && pc <= 0x23f48) return sprite_chain;
    return NULL;
}
