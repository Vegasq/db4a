/* Title palette, foreground text, plane clear and driver setup.
 * $4208 returns one once all three channels have reached the target. */
#include "unit_internal.h"

enum { DATA = 0xc00000, CTRL = 0xc00004, PLANE = 0xffe022 };

static uint32_t color(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x4208: {
        CPU.cycles += 316;
        save_regs(1, 7, 0, 6);
        uint32_t args = CPU.a[7] + 60;
        word(0, 32 * m68k_read16(args) + 2 * m68k_read16(args + 2));
        word(2, m68k_read16(args + 4));
        CPU.d[1] = (CPU.d[0] << 16) | 32;
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        m68k_write32(CTRL, CPU.d[1]);
        word(3, m68k_read16(DATA) & 0xeee);
        set_sr(0x2000);
        cmp16(CPU.d[2], CPU.d[3]);
        return CPU.z ? 0x42f8 : 0x4250;
    }
    case 0x4250: case 0x4278: case 0x42a0: {
        unsigned mask = pc == 0x4250 ? 0xe00 : pc == 0x4278 ? 0xe0 : 14;
        word(4, CPU.d[2] & mask);
        word(5, CPU.d[3] & mask);
        cmp16(CPU.d[4], CPU.d[5]);
        return resume(46, !CPU.z ? pc + 18 : pc == 0x42a0 ? 0x42c4 : pc + 40);
    }
    case 0x4262: case 0x428a: case 0x42b2:
        return resume(10, !cond_lt() ? pc + 4 : pc == 0x42b2 ? 0x42bc : pc + 12);
    case 0x4266: case 0x428e: case 0x42b6:
        word(5, add16(CPU.d[5], pc == 0x4266 ? 512 : pc == 0x428e ? 32 : 2));
        return resume(pc == 0x42b6 ? 18 : 22, pc == 0x42b6 ? 0x42be : pc + 12);
    case 0x426e: case 0x4296: case 0x42bc:
        word(5, sub16(CPU.d[5], pc == 0x426e ? 512 : pc == 0x4296 ? 32 : 2));
        return resume(pc == 0x42bc ? 8 : 12, pc == 0x42bc ? 0x42be : pc + 4);
    case 0x4272: case 0x429a: case 0x42be:
        move_word(3, (CPU.d[3] & (pc == 0x4272 ? 0xee : pc == 0x429a ? 0xe0e : 0xee0)) | CPU.d[5]);
        return resume(16, pc + 6);
    case 0x42c4:
        CPU.cycles += 122;
        CPU.d[1] = (CPU.d[0] << 16) | 0xc0000000;
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        m68k_write32(CTRL, CPU.d[1]);
        m68k_write16(DATA, CPU.d[3]);
        set_sr(0x2000);
        cmp16(CPU.d[2], CPU.d[3]);
        return CPU.z ? 0x42f8 : 0x42f2;
    case 0x42f2: case 0x42f8:
        result(pc == 0x42f8);
        return resume(pc == 0x42f8 ? 8 : 18, 0x42fa);
    case 0x42fa:
        restore_regs(1, 7, 0, 6);
        return return_to_caller(140);
    default: abort();
    }
}

static uint32_t command(uint16_t dest) {
    return 0x40000000 | ((uint32_t)(dest & 0x3fff) << 16) | (dest >> 14);
}

static uint32_t text(void) {
    switch (m68k_cur_block) {
    case 0x1ff62:
        save_regs(0, 5, 0, 1);
        CPU.a[0] = m68k_read32(CPU.a[7] + 36);
        word(0, m68k_read16(CPU.a[7] + 40));
        word(1, m68k_read16(CPU.a[7] + 42));
        word(5, ror16(m68k_read16(CPU.a[7] + 44), 3));
        return call(166, 0xfe4, 0x1ff7c);
    case 0x1ff7c:
        byte(2, m68k_read8(CPU.a[0]++));
        flags_logic8(CPU.d[2]);
        return resume(18, CPU.z ? 0x1ffe2 : 0x1ff82);
    case 0x1ff82:
        cmp8(CPU.d[2], ' ');
        return resume(22, cond_ge() ? 0x1ff9e : 0x1ff8a);
    case 0x1ff8a:
        cmp8(CPU.d[2], 13);
        return resume(22, CPU.z ? 0x1ff98 : 0x1ff92);
    case 0x1ff92:
        cmp8(CPU.d[2], 10);
        return resume(22, CPU.z ? 0x1ff98 : 0x1ff7c);
    case 0x1ff98:
        word(1, add16(CPU.d[1], 1));
        result(1);
        return resume(26, 0x1ff7c);
    case 0x1ff9e:
        CPU.cycles += 282;
        CPU.d[3] = (uint16_t)CPU.d[1] * 128;
        CPU.d[4] = command(m68k_read16(PLANE) + CPU.d[3] + 2 * CPU.d[0]);
        word(3, 2 * CPU.d[0]);
        CPU.a[1] = DATA;
        set_sr(0x2700);
        m68k_write32(CTRL, CPU.d[4]);
        word(2, 0x480 | (CPU.d[2] & 127) | CPU.d[5]);
        m68k_write16(DATA, CPU.d[2]);
        set_sr(0x2000);
        word(0, add16(CPU.d[0], 1));
        return 0x1ff7c;
    case 0x1ffe2:
        restore_regs(0, 5, 0, 1);
        return return_to_caller(92);
    case 0x17d4e:
        save_regs(0, 1, 0, 0);
        return call(64, 0x43f2, 0x17d58);
    case 0x17d58:
        CPU.cycles += 154;
        CPU.a[0] = DATA;
        set_sr(0x2700);
        m68k_write32(CTRL, command(m68k_read16(PLANE)));
        CPU.d[0] = 0;
        move_word(1, 2047);
        return 0x17d88;
    case 0x17d88:
        CPU.cycles += 22;
        m68k_write32(CPU.a[0], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return dbra_word(1) ? 0x17d88 : 0x17d8e;
    case 0x17d8e:
        CPU.cycles += 60;
        set_sr(0x2000);
        restore_regs(0, 1, 0, 0);
        return restore();
    default: abort();
    }
}

static uint32_t driver(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2dc98: return call(24, 0x16a6, 0x2dc9c);
    case 0x2dc9c: case 0x2dce8:
        CPU.a[0] = 0x2dce4;
        for (int i = 0; i < 4; ++i) push_long(CPU.a[0]);
        return call(96, 0x1624, pc + 16);
    case 0x2dcac: case 0x2dcf8: {
        bool title = pc == 0x2dcf8;
        CPU.a[7] += 16;
        save(title ? 0xc8104 : 0xd0663);
        save(title ? 0xcf914 : 0xf6307);
        save(title ? 0xd01f5 : 0xfe129);
        save(title ? 0xd0252 : 0xfe25a);
        return call(152, 0x1624, pc + 32);
    }
    case 0x2dccc:
        CPU.a[7] += 16;
        result(0);
        m68k_write16(0xffbf2a, 0);
        m68k_write16(0xffe41a, 0);
        return return_to_caller(84);
    case 0x2dd18:
        CPU.a[7] += 16;
        return return_to_caller(32);
    default: abort();
    }
}

native_fn title_video_lookup(uint32_t pc) {
    if (pc >= 0x4208 && pc <= 0x42fa) return color;
    if ((pc >= 0x17d4e && pc <= 0x17d8e) || (pc >= 0x1ff62 && pc <= 0x1ffe2))
        return text;
    if (pc >= 0x2dc98 && pc <= 0x2dd18) return driver;
    return NULL;
}
