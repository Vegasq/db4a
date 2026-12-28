/* The post-campaign screen installs the typeface and house colors,
 * waits, then scrolls centered staff lines through the 32-row plane.
 * Bit 7 of the input maps to Start. Polling begins after the preface. */
#include "unit_internal.h"

enum { PLANE = 0xffe022, COLOR = 0xff0000, DATA = 0xc00000, CTRL = 0xc00004 };

static uint32_t video(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x19a4e:
        save_regs(0, 7, 0, 6);
        CPU.a[0] = 0x506c2;
        CPU.a[1] = 0xff0000;
        word(0, m68k_read16(0x506c0));
        push_word(CPU.d[0]);
        return call(214, 0xc32, 0x19a66);
    case 0x19a66:
        word(0, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        CPU.a[0] = 0xff0000;
        CPU.d[1] = 0x90000000u | lsr16(CPU.d[0], 1);
        move_word(0, 2);
        return call(90, 0x38e, 0x19a80);
    case 0x19a80: return call(24, 0xfe4, 0x19a84);
    case 0x19a84:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    case 0x1fe14: {
        CPU.cycles += 472;
        save_regs(0, 7, 0, 6);
        uint32_t params = CPU.a[7] + 64;
        uint16_t offset = 32*m68k_read16(params) + 2*m68k_read16(params + 2);
        uint16_t color = m68k_read16(params + 4);
        m68k_write16(sx16(0xe2b4) + sx16(offset), color);
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        m68k_write32(CTRL, 0xc0000000 | ((uint32_t)offset << 16));
        m68k_write16(DATA, color);
        set_sr(0x2000);
        restore_regs(0, 7, 0, 6);
        return restore();
    }
    case 0x200f6: case 0x2011c:
        CPU.cycles += 72;
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        CPU.d[0] = pc == 0x200f6 ? 0 : 2;
        CPU.d[1] = 0x40000010;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, pc + 24);
    case 0x2010e: case 0x20134:
        CPU.cycles += 44;
        m68k_write16(DATA, 0);
        set_sr(0x2000);
        return restore();
    default: abort();
    }
}

static uint32_t setup(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x12730:
        push_long(CPU.d[3]);
        CPU.a[7] -= 28;
        return call(58, 0x4330, 0x1273c);
    case 0x1273c:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x4792, 0x12746);
    case 0x12746: return call(28, 0x4342, 0x1274c);
    case 0x1274c: return call(28, 0x200f6, 0x12752);
    case 0x12752: return call(28, 0x2011c, 0x12758);
    case 0x12758:
        slot_word(1);
        return call(40, 0x43a2, 0x12762);
    case 0x12762:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, 0x1276e);
    case 0x1276e:
        CPU.a[7] += 2;
        slot_word(1);
        push_word(0);
        return call(70, 0x4430, 0x1277e);
    case 0x1277e:
        CPU.a[7] += 2;
        return call(44, 0xc7e70, 0x12786);
    case 0x12786: return call(28, 0x4304, 0x1278c);
    case 0x1278c: return call(28, 0x19a4e, 0x12792);
    case 0x12792:
        slot_word(8);
        return call(40, 0xc7d0e, 0x1279c);
    case 0x1279c:
        slot_long(CPU.a[0]);
        return call(40, 0x4320, 0x127a4);
    case 0x127a4:
        slot_word(33);
        return call(40, 0xa806, 0x127ae);
    case 0x127ae: case 0x12884:
        if (pc == 0x12884) CPU.a[7] += 4;
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(pc == 0x127ae ? 8 : 24, pc == 0x127ae ? 0x127b0 : 0x12888);
    case 0x127b0: case 0x12888: return call(28, 0x43f2, pc + 6);
    case 0x127b6: case 0x1288e:
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], pc == 0x127b6 ? 150 : 50);
        return resume(30, CPU.c ? pc - 6 : pc + 8);
    case 0x127be:
        slot_word(7);
        return call(40, 0x43c2, 0x127c8);
    case 0x127c8:
        CPU.d[0] = 24;
        slot_long(24);
        return call(48, 0x2dd1e, 0x127d2);
    case 0x127d2:
        slot_long(0x6c6f8);
        push_word(9);
        push_word(1);
        return call(76, 0x4308, 0x127e6);
    case 0x127e6:
        CPU.a[7] += 4;
        word(2, 4 * m68k_read16(CPU.a[7] + 36));
        word(0, add16(CPU.d[2] << 2, CPU.d[2]));
        CPU.a[1] = 0x6c70c + sx16(CPU.d[0]);
        slot_long(CPU.a[1]);
        push_word(9);
        push_word(1);
        return call(160, 0x4308, 0x1280c);
    case 0x1280c: case 0x12820: case 0x12834:
    case 0x12848: case 0x1285c: case 0x12870: {
        static const uint16_t colors[] = {0xee, 0x66, 0, 0xeee, 0x666, 0};
        unsigned i = (pc - 0x1280c) / 20;
        CPU.a[7] += 4;
        slot_word(colors[i]);
        push_word(13 + i%3);
        push_word(2 + i/3);
        return call(84, 0x1fe14, pc + 20);
    }
    case 0x12896: return call(28, 0x117b4, 0x1289c);
    case 0x1289c: return call(28, 0x4330, 0x128a2);
    case 0x128a2:
        CPU.a[7] += 28;
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t write_command(uint16_t addr) {
    return 0x40000000 | ((uint32_t)(addr & 0x3fff) << 16) | (addr >> 14);
}

static uint32_t scroll(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x117b4:
        save_regs(0, 7, 0, 6);
        return call(156, 0xfe4, 0x117bc);
    case 0x117bc:
        CPU.d[4] = CPU.d[6] = 0;
        word(7, 28);
        CPU.a[2] = 0x1192c;
        m68k_write8(COLOR, 3);
        flags_logic8(3);
        return resume(64, 0x117d2);
    case 0x117d2:
        CPU.cycles += 114;
        CPU.d[0] = (uint16_t)CPU.d[7] * 128;
        CPU.a[0] = sx16(m68k_read16(PLANE)) + sx16(CPU.d[0]);
        word(5, 39);
        set_sr(0x2700);
        return 0x117e6;
    case 0x117e6:
        CPU.cycles += 148;
        CPU.d[0] = write_command(CPU.a[0]);
        CPU.a[1] = DATA;
        m68k_write32(CTRL, CPU.d[0]);
        m68k_write16(DATA, 0);
        flags_logic16(0);
        CPU.x = false;
        CPU.a[0] += 2;
        return dbra_word(5) ? pc : 0x1180c;
    case 0x1180c:
        CPU.cycles += 34;
        set_sr(0x2000);
        move_word(0, CPU.d[7]);
        CPU.a[0] = CPU.a[2];
        return call(0, 0x11888, 0x11818);
    case 0x11818:
        byte(0, m68k_read8(CPU.a[2]++));
        flags_logic8(CPU.d[0]);
        return resume(18, CPU.z ? 0x1181e : 0x11828);
    case 0x1181e:
        byte(4, 255);
        CPU.a[2] = 0x1193a;
        return resume(38, 0x117d2);
    case 0x11828:
        cmp8(CPU.d[0], 10);
        return resume(22, CPU.z ? 0x1182e : 0x11818);
    case 0x1182e:
        word(7, add16(CPU.d[7], 1) & 31);
        move_word(5, 7);
        return resume(28, 0x11838);
    case 0x11838:
        move_word(3, 2);
        return resume(8, 0x1183c);
    case 0x1183c: return call(24, 0xfd4, 0x11840);
    case 0x11840:
        flags_logic8(CPU.d[4]);
        return resume(14, CPU.z ? 0x11852 : 0x11846);
    case 0x11846: return call(28, 0x4d46, 0x1184c);
    case 0x1184c:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x11852 : 0x11882);
    case 0x11852:
        return resume(10, dbra_word(3) ? 0x1183c : 0x11856);
    case 0x11856:
        CPU.cycles += 80;
        set_sr(0x2700);
        word(6, add16(CPU.d[6], 1));
        m68k_write16(CTRL, 0x8f02);
        CPU.d[0] = 0;
        CPU.d[1] = 0x40000010;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x11870);
    case 0x11870:
        CPU.cycles += 34;
        m68k_write16(DATA, CPU.d[6]);
        set_sr(0x2000);
        return dbra_word(5) ? 0x11838 : 0x1187e;
    case 0x1187e: return resume(10, 0x117d2);
    case 0x11882:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

/* Count only printable columns. $FF introduces a palette selector. */
static uint32_t line(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x11888:
        save_regs(2, 4, 2, 2);
        CPU.a[2] = CPU.a[0];
        move_word(2, CPU.d[0]);
        return call(70, 0x11900, 0x11894);
    case 0x11894:
        move_word(1, CPU.d[2]);
        return resume(4, 0x11896);
    case 0x11896:
        byte(2, m68k_read8(CPU.a[2]++));
        flags_logic8(CPU.d[2]);
        return resume(18, CPU.z ? 0x118fa : 0x1189c);
    case 0x1189c:
        cmp8(CPU.d[2], 10);
        return resume(22, CPU.z ? 0x118fa : 0x118a4);
    case 0x118a4:
        cmp8(CPU.d[2], 255);
        return resume(22, CPU.z ? 0x118ac : 0x118b4);
    case 0x118ac: {
        uint8_t color = m68k_read8(CPU.a[2]++);
        m68k_write8(COLOR, color);
        flags_logic8(color);
        return resume(30, 0x11896);
    }
    case 0x118b4: {
        CPU.cycles += 304;
        uint16_t addr = m68k_read16(PLANE) + 128*CPU.d[1] + 2*CPU.d[0];
        CPU.d[4] = write_command(addr);
        CPU.a[1] = DATA;
        m68k_write32(CTRL, CPU.d[4]);
        CPU.d[3] = ror16(m68k_read8(COLOR), 3);
        word(2, 0x480 | (CPU.d[2] & 127) | CPU.d[3]);
        m68k_write16(DATA, CPU.d[2]);
        word(0, add16(CPU.d[0], 1));
        return 0x11896;
    }
    case 0x118fa:
        restore_regs(2, 4, 2, 2);
        return return_to_caller(60);
    case 0x11900:
        CPU.a[1] = CPU.a[0];
        return resume(4, 0x11902);
    case 0x11902:
        byte(0, m68k_read8(CPU.a[0]++));
        flags_logic8(CPU.d[0]);
        return resume(18, CPU.z ? 0x1191c : 0x11908);
    case 0x11908:
        cmp8(CPU.d[0], 255);
        return resume(22, CPU.z ? 0x11910 : 0x11916);
    case 0x11910:
        ++CPU.a[0];
        CPU.a[1] += 2;
        return resume(42, 0x11902);
    case 0x11916:
        cmp8(CPU.d[0], 10);
        return resume(22, CPU.z ? 0x1191c : 0x11902);
    case 0x1191c:
        CPU.a[0] -= CPU.a[1];
        CPU.d[1] = CPU.a[0];
        word(1, CPU.d[1] - 1);
        word(0, lsr16(40 - CPU.d[1], 1));
        return return_to_caller(62);
    default: abort();
    }
}

native_fn campaign_end_lookup(uint32_t pc) {
    if (pc >= 0x117b4 && pc <= 0x11882) return scroll;
    if (pc >= 0x11888 && pc <= 0x1191c) return line;
    if (pc >= 0x12730 && pc <= 0x128a2) return setup;
    if ((pc >= 0x19a4e && pc <= 0x19a84) || pc == 0x1fe14 ||
        (pc >= 0x200f6 && pc <= 0x20134)) return video;
    return NULL;
}
