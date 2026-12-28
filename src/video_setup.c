/* 68000 screen setup and display services. Blocks with hardware
 * accesses charge their entire budget before the first bus event. */
#include "unit_internal.h"

enum {
    CONTROL = 0xc00004, DATA = 0xc00000, MODE = 0xffffe00c,
    COLORS = 0xffffe2b4, HANDLER = 0xffffe002, FRAMES = 0xffffe006,
    LAST = 0xffffe008, POOL = 0xfffff3a8, SPRITES = 0xffffe6a8
};

static uint32_t clear_video(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x41c: case 0x4e8: case 0x536:
        CPU.cycles += pc == 0x4e8 ? 74 : 52;
        if (pc == 0x4e8) mask_interrupts();
        CPU.a[0] = CONTROL;
        move_word(0, m68k_read16(MODE) | 16);
        m68k_write16(CONTROL, CPU.d[0]);
        return pc == 0x4e8 ? 0x4fe : pc + 16;
    case 0x42c: case 0x4fe: case 0x522: case 0x546:
        CPU.cycles += 26;
        move_word(0, m68k_read16(CPU.a[0]));
        CPU.z = !(CPU.d[0] & 2);
        return CPU.z ? pc + 8 : pc;
    case 0x434: case 0x54e:
        CPU.cycles += 94;
        m68k_write16(CPU.a[0], m68k_read16(MODE));
        flags_logic16(m68k_read16(MODE));
        mask_interrupts();
        m68k_write32(CONTROL, pc == 0x434 ? 0xc0000000 : 0x40000010);
        CPU.a[0] = DATA;
        if (pc == 0x434) CPU.d[1] = 63;
        else word(1, 39);
        result(0);
        return pc == 0x434 ? 0x452 : 0x56e;
    case 0x452: case 0x56e:
        CPU.cycles += 18;
        m68k_write16(CPU.a[0], CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return dbra_word(1) ? pc : pc + 6;
    case 0x458: case 0x574:
        CPU.cycles += 24;
        restore_sr();
        return restore();
    case 0x506:
        CPU.cycles += 84;
        m68k_write16(CPU.a[0], 0x8f01);
        m68k_write16(CPU.a[0], 0x93ff);
        m68k_write16(CPU.a[0], 0x94ff);
        m68k_write16(CPU.a[0], 0x9780);
        m68k_write32(CPU.a[0], 0x40000080);
        m68k_write16(CPU.a[0] - 4, 0);
        flags_logic16(0);
        return 0x522;
    case 0x52a:
        CPU.cycles += 52;
        m68k_write16(CPU.a[0], m68k_read16(MODE));
        m68k_write16(CPU.a[0], 0x8f02);
        flags_logic16(0x8f02);
        restore_sr();
        return restore();
    default: abort();
    }
}

/* Boot clears RAM up to the reserved top-of-stack area, then fills
 * the unused stack below SP with $FFFF. The mission clear at $45FC
 * and the object-count clear at $45DE have their own limits. */
static uint32_t clear_work(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x496:
        word(0, 0x3ff6);
        CPU.d[1] = 0;
        CPU.a[0] = 0xffff0000;
        flags_logic32(0);
        return resume(36, 0x4a2);
    case 0x4a2: case 0x4608:
        m68k_write32(CPU.a[0], CPU.d[1]);
        CPU.a[0] += 4;
        if (pc == 0x4608) {
            m68k_write32(CPU.a[0], CPU.d[1]);
            CPU.a[0] += 4;
        }
        flags_logic32(CPU.d[1]);
        return resume(pc == 0x4a2 ? 22 : 34, dbra_word(0) ? pc : pc == 0x4a2 ? 0x4a8 : 0x4610);
    case 0x4a8:
        CPU.a[0] = 0xfffff3b0;
        word(0, sub16(CPU.a[7], CPU.a[0]));
        word(0, lsr16(add16(CPU.d[0], 1), 1));
        word(0, sub16(CPU.d[0], 1));
        CPU.d[1] = UINT32_MAX;
        flags_logic32(CPU.d[1]);
        return resume(62, 0x4b8);
    case 0x4b8:
        m68k_write16(CPU.a[0], CPU.d[1]);
        CPU.a[0] += 2;
        flags_logic16(CPU.d[1]);
        return resume(18, dbra_word(0) ? 0x4b8 : 0x4be);
    case 0x4be: case 0x45fa: case 0x4610: return return_to_caller(16);
    case 0x45de:
        CPU.a[0] = m68k_read32(0x4a9f2);
        CPU.a[1] = m68k_read32(0x4aa06);
        CPU.d[0] = 0;
        CPU.d[1] = 19;
        flags_logic32(19);
        return resume(56, 0x45ee);
    case 0x45ee:
        for (int i = 0; i < 2; ++i) {
            m68k_write32(CPU.a[i], CPU.d[0]);
            m68k_write32(CPU.a[i] + 4, CPU.d[0]);
            CPU.a[i] += 8;
        }
        flags_logic32(CPU.d[0]);
        return resume(58, dbra_word(1) ? 0x45ee : 0x45fa);
    case 0x45fc:
        CPU.a[0] = 0xff1000;
        word(0, 0x15de);
        CPU.d[1] = 0;
        flags_logic32(0);
        return resume(36, 0x4608);
    default: abort();
    }
}

static uint32_t palette_copy(void) {
    switch (m68k_cur_block) {
    case 0x47a:
        word(1, sub16(CPU.d[1], 1));
        word(0, add16(CPU.d[0], CPU.d[0]));
        CPU.a[0] = COLORS + sx16(CPU.d[0]);
        result(0);
        return resume(44, 0x486);
    case 0x486:
        m68k_write16(CPU.a[0], CPU.d[0]);
        CPU.a[0] += 2;
        flags_logic16(CPU.d[0]);
        return resume(18, dbra_word(1) ? 0x486 : 0x48c);
    case 0x48c:
        CPU.a[0] = COLORS;
        return resume(36, 0xf56);
    case 0xf56:
        CPU.a[1] = COLORS;
        cmp32(CPU.a[1], CPU.a[0]);
        return resume(32, CPU.z ? 0xf66 : 0xf5e);
    case 0xf5e:
        CPU.d[0] = 31;
        flags_logic32(31);
        return resume(8, 0xf60);
    case 0xf60: {
        uint32_t value = m68k_read32(CPU.a[0]);
        CPU.a[0] += 4;
        m68k_write32(CPU.a[1], value);
        CPU.a[1] += 4;
        flags_logic32(value);
        return resume(30, dbra_word(0) ? 0xf60 : 0xf66);
    }
    case 0xf66:
        word(0, 0x102);
        CPU.d[1] = 64;
        flags_logic32(64);
        CPU.a[0] = COLORS;
        return call(52, 0x38e, 0xf76);
    case 0xf76: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t display_registers(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0x442e: return return_to_caller(16);
    case 0x4430:
        CPU.cycles += 86;
        word(0, lsl16(m68k_read16(sp + 4), 4));
        move_word(1, m68k_read16(sp + 6) | CPU.d[0] | 0x9000);
        m68k_write16(CONTROL, CPU.d[1]);
        return restore();
    case 0x4448: case 0x4466: case 0x4484: case 0x44a2: {
        /* Plane A, plane B, horizontal scroll and sprite table. */
        static const struct { uint16_t mirror, mask, command, shift; } reg[] = {
            {0xe022, 0xe000, 0x8200, 10}, {0xe024, 0xe000, 0x8400, 13},
            {0xe026, 0xfc00, 0x8d00, 10}, {0xe020, 0xfe00, 0x8500, 9}
        };
        unsigned i = (pc - 0x4448) / 30;
        CPU.cycles += 106;
        uint16_t value = m68k_read16(sp + 4);
        word(0, m68k_read16(sx16(reg[i].mirror)));
        m68k_write16(sx16(reg[i].mirror), value);
        move_word(1, reg[i].command | ((value & reg[i].mask) >> reg[i].shift));
        m68k_write16(CONTROL, CPU.d[1]);
        return restore();
    }
    case 0x44c0: {
        /* Stack words are palette, starting color, count. Source
         * is a packed long at +10 relative to the incoming stack. */
        CPU.cycles += 168;
        save(CPU.d[2]);
        word(0, m68k_read16(sp + 4) << 5);
        word(1, m68k_read16(sp + 6) * 2);
        word(2, m68k_read16(sp + 8));
        CPU.a[0] = m68k_read32(sp + 10);
        CPU.d[0] = ((CPU.d[0] + CPU.d[1]) << 16) | 0xc0000000;
        CPU.a[1] = CONTROL;
        m68k_write32(CONTROL, CPU.d[0]);
        word(2, sub16(CPU.d[2], 1));
        set_sr(0x2700);
        return 0x44f0;
    }
    case 0x44f0: {
        CPU.cycles += 26;
        uint16_t color = m68k_read16(CPU.a[0]);
        CPU.a[0] += 2;
        m68k_write16(CPU.a[1] - 4, color);
        flags_logic16(color);
        return dbra_word(2) ? 0x44f0 : 0x44f8;
    }
    case 0x44f8:
        CPU.cycles += 36;
        set_sr(0x2000);
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return restore();
    case 0xfa2: {
        CPU.cycles += 194;
        uint16_t scroll = m68k_read16(0xffffe026);
        CPU.d[0] = 0x40000000 | ((uint32_t)(scroll & 0x3fff) << 16) | (scroll >> 14);
        CPU.x = 0;
        m68k_write32(CONTROL, CPU.d[0]);
        m68k_write32(DATA, m68k_read32(0xffffe3b6));
        m68k_write32(CONTROL, 0x40000010);
        uint32_t vertical = m68k_read32(0xffffe3ba);
        m68k_write32(DATA, vertical);
        flags_logic32(vertical);
        return restore();
    }
    default: abort();
    }
}

static uint32_t services(void) {
    uint32_t pc = m68k_cur_block, arg = CPU.a[7] + 4;
    switch (pc) {
    case 0x4304: return resume(16, 0x4e8);
    case 0x4308:
        word(0, m68k_read16(arg));
        move_word(1, m68k_read16(arg + 2));
        CPU.a[0] = m68k_read32(arg + 4);
        return resume(56, 0x6c8);
    case 0x4318:
        CPU.a[0] = sx16(m68k_read16(POOL + 4));
        return resume(28, 0x1088);
    case 0x4320: case 0x4330:
        CPU.cycles += pc == 0x4320 ? 52 : 36;
        m68k_write16(CONTROL, 0x8700);
        flags_logic16(0x8700);
        if (pc == 0x4330) return 0xa8c;
        CPU.a[0] = m68k_read32(arg);
        return 0xa8a;
    case 0x433c:
        result(m68k_read32(0xffffe01a));
        return return_to_caller(32);
    case 0x4342: case 0x4352: {
        CPU.cycles += 52;
        uint16_t mode = pc == 0x4342 ? 0x8124 : 0x8164;
        m68k_write16(CONTROL, mode);
        m68k_write16(MODE, mode);
        flags_logic16(mode);
        return restore();
    }
    case 0x4372:
        CPU.a[0] = SPRITES;
        CPU.a[1] = POOL;
        return resume(48, 0x131e);
    case 0x439a: {
        uint8_t value = m68k_read8(arg + 1);
        m68k_write8(0xffffe41e, value);
        flags_logic8(value);
        return return_to_caller(36);
    }
    case 0x43a2:
        move_word(0, m68k_read16(arg));
        return resume(26, CPU.z ? 0x43b2 : 0x43aa);
    case 0x43aa:
        m68k_write16(0xffffe00a, 320);
        flags_logic16(320);
        return return_to_caller(32);
    case 0x43b2:
        CPU.cycles += 52;
        m68k_write16(0xffffe00a, 256);
        m68k_write16(CONTROL, 0x8c00);
        flags_logic16(0x8c00);
        return restore();
    case 0x43c2: {
        word(0, m68k_read16(0xffffe010));
        uint16_t value = m68k_read16(arg);
        m68k_write16(0xffffe010, value);
        flags_logic16(value);
        return return_to_caller(48);
    }
    case 0x43ce:
        CPU.a[0] = m68k_read32(arg);
        return resume(32, 0xf56);
    case 0x43f2: case 0x43f6: return resume(16, pc == 0x43f2 ? 0xfd4 : 0xfe4);
    case 0x4612: case 0x4792:
        CPU.cycles += pc == 0x4612 ? 72 : 76;
        set_sr(0x2700);
        CPU.d[0] = m68k_read32(HANDLER);
        m68k_write32(HANDLER, pc == 0x4612 ? 0x4500 : m68k_read32(arg));
        set_sr(0x2000);
        return restore();
    case 0x4716: case 0x4750: return call(24, 0xfd4, pc + 4);
    case 0x471a:
        result(0);
        return call(32, 0xec0, 0x4720);
    case 0x4720: case 0x49be:
        if (pc == 0x4720) word(0, CPU.d[0] & 0xf0);
        m68k_write16(0xffffe41a, 0);
        flags_logic16(0);
        return return_to_caller(pc == 0x4720 ? 40 : 28);
    case 0x474c: return call(24, 0xfe4, 0x4750);
    case 0x4754:
        result(0);
        m68k_write16(FRAMES, 0);
        m68k_write16(LAST, 0);
        m68k_write16(0xfffffffe, 0);
        return return_to_caller(60);
    case 0x4764: {
        uint16_t frame = m68k_read16(FRAMES);
        m68k_write16(LAST, frame);
        flags_logic16(frame);
        return return_to_caller(36);
    }
    case 0x4a20:
        result(m68k_read32(arg));
        return resume(26, CPU.z ? 0x4a2c : 0x4a26);
    case 0x4a26:
        CPU.a[0] = CPU.d[0];
        return resume(20, 0xa96);
    case 0x4a2c: return resume(16, 0xa8c);
    default: abort();
    }
}

native_fn video_setup_lookup(uint32_t pc) {
    if ((pc >= 0x41c && pc <= 0x458) || (pc >= 0x4e8 && pc <= 0x574)) return clear_video;
    if ((pc >= 0x496 && pc <= 0x4be) || (pc >= 0x45de && pc <= 0x4610)) return clear_work;
    if ((pc >= 0x47a && pc <= 0x48c) || (pc >= 0xf56 && pc <= 0xf76)) return palette_copy;
    if ((pc >= 0x442e && pc <= 0x44f8) || pc == 0xfa2) return display_registers;
    if ((pc >= 0x4304 && pc <= 0x4352) || pc == 0x4372 || (pc >= 0x439a && pc <= 0x43ce) ||
        pc == 0x43f2 || pc == 0x43f6 || pc == 0x4612 || (pc >= 0x4716 && pc <= 0x4764) ||
        pc == 0x4792 || pc == 0x49be || (pc >= 0x4a20 && pc <= 0x4a2c))
        return services;
    return NULL;
}
