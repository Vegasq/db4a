/* Construction and starport panels share a three-column sprite grid.
 * A separate miniature is assembled from the current map sample. */
#include "unit_internal.h"

enum { SHAPE = 0xffbfaa, PREVIEW = 0xffbfba, FIRST = 0xfff5b4,
       LAST_FRAME = 0xffbfbc, TIMER = 0xffc574, FRAME = 0xffe01a,
       WINDOW = 0xffe01e, CONTROL = 0xc00004, DATA = 0xc00000 };

static void hidden(uint32_t sprite, bool hide) {
    uint8_t flags = m68k_read8(sprite + 7);
    CPU.z = !(flags & 128);
    m68k_write8(sprite + 7, hide ? flags | 128 : flags & 127);
}

static uint32_t sprites(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x7e1e: case 0x808a:
        move_word(0, m68k_read16(PREVIEW));
        return resume(26, CPU.z ? pc + 16 : pc + 8);
    case 0x7e26: case 0x8092:
        CPU.a[0] = sx16(CPU.d[0]);
        hidden(CPU.a[0], pc == 0x8092);
        return resume(pc == 0x7e26 ? 26 : 24, pc + 8);
    case 0x7e2e: case 0x809a: case 0x7e38: case 0x8894: case 0x85ea:
        return return_to_caller(16);
    case 0x7e30:
        move_word(0, m68k_read16(SHAPE));
        return resume(26, CPU.z ? 0x7e38 : 0x7e3a);
    case 0x7e3a:
        CPU.a[0] = sx16(CPU.d[0]);
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(26, CPU.n ? 0x7e42 : 0x7e46);
    case 0x7e42: return resume(16, 0x1316);
    case 0x7e46: {
        word(0, lsl16(CPU.d[0], 2));
        uint32_t pattern = m68k_read32(0x7e52 + sx16(CPU.d[0]));
        m68k_write32(CPU.a[0] + 8, pattern);
        flags_logic32(pattern);
        return resume(60, 0x13e4);
    }
    case 0x8872:
        move_word(0, m68k_read16(FIRST));
        return resume(12, 0x8876);
    case 0x8876:
        CPU.a[0] = sx16(CPU.d[0]);
        cmp32(CPU.a[0], sx16(m68k_read16(SHAPE)));
        return resume(32, CPU.z ? 0x888e : 0x8880);
    case 0x8880:
        cmp32(CPU.a[0], sx16(m68k_read16(PREVIEW)));
        return resume(28, CPU.z ? 0x888e : 0x8888);
    case 0x8888:
        hidden(CPU.a[0], false);
        return resume(22, 0x888e);
    case 0x888e:
        move_word(0, m68k_read16(CPU.a[0] + 14));
        return resume(22, CPU.z ? 0x8894 : 0x8876);
    case 0x7f4a: case 0x8896:
        CPU.d[0] = m68k_read32(FRAME);
        CPU.d[1] = m68k_read32(LAST_FRAME);
        m68k_write32(LAST_FRAME, CPU.d[0]);
        CPU.d[0] -= CPU.d[1];
        m68k_write16(TIMER, sub16(m68k_read16(TIMER), CPU.d[0]));
        return call(104, 0xfd4, pc + 28);
    case 0x7f66: case 0x88b2:
        CPU.a[0] = sx16(m68k_read16(FIRST));
        return resume(28, 0x1088);
    case 0x7f6e: case 0x88ba:
        CPU.a[0] = pc == 0x7f6e ? 0xffbf8e : 0xffbfcc;
        CPU.d[0] = sx16(m68k_read16(CPU.a[0] - 4));
        CPU.a[1] = CPU.d[1] = sx16(m68k_read16(CPU.a[0] - 2));
        word(1, add16(3 * CPU.d[1], CPU.d[0]));
        byte(0, m68k_read8(CPU.a[0] + sx16(CPU.d[1])));
        if (pc == 0x7f6e) move_word(0, sx8(CPU.d[0]));
        else flags_logic8(CPU.d[0]);
        return return_to_caller(pc == 0x7f6e ? 90 : 86);
    default: abort();
    }
}

/* Three independent countdowns update small strips in the window. */
static uint32_t animate(void) {
    uint32_t pc = m68k_cur_block;
    unsigned i = pc < 0x8008 ? 0 : pc < 0x8048 ? 1 : 2;
    uint32_t timer = 0xffbfac + 2*i;
    static const unsigned next[] = {0x8008, 0x8048, 0x8088};
    switch (pc) {
    case 0x7f8c: case 0x8008: case 0x8048:
        m68k_write16(timer, sub16(m68k_read16(timer), 1));
        return resume(30, cond_ge() ? next[i] : pc + 8);
    case 0x7f94: case 0x8010: case 0x8050:
        CPU.d[0] = i == 1 ? 4 : 7;
        CPU.d[1] = i == 0 ? 27 : i == 1 ? 11 : 17;
        flags_logic32(CPU.d[1]);
        return call(40, 0xc0c, pc + 8);
    case 0x7f9c: case 0x8018: case 0x8058: {
        static const unsigned base[] = {0x7fc8, 0x8044, 0x8084};
        static const unsigned offset[] = {158, 428, 964};
        m68k_write16(timer, sx8(CPU.d[0]));
        unsigned frame = m68k_read32(FRAME) & (i ? 1 : 3);
        CPU.a[0] = base[i] + (i ? 2 : 16)*frame;
        CPU.d[0] = 2;
        uint16_t dest = add16(m68k_read16(WINDOW), offset[i]);
        CPU.d[1] = ((uint32_t)dest << 16) | (i ? 1 : 8);
        flags_logic16(CPU.d[1]);
        return call(i ? 138 : 148, 0x38e, pc + 42);
    }
    case 0x7fc6: case 0x8042: case 0x8082:
        return resume(10, next[i]);
    case 0x8088: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t miniature(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x7e8e: return call(24, 0xfe4, 0x7e92);
    case 0x7e92:
        word(0, m68k_read16(CPU.a[7] + 4));
        save_regs(2, 7, 2, 5);
        CPU.a[5] = 0x7e6e + sx16(CPU.d[0] * 16);
        CPU.d[6] = 0x40200002;
        CPU.a[3] = CONTROL;
        CPU.a[4] = DATA;
        CPU.a[2] = 0xffc768;
        word(7, 0x4000);
        word(0, sub16(m68k_read16(CPU.a[2]) & 15, 2));
        return resume(300, CPU.z ? 0x7ed0 : 0x7ed4);
    case 0x7ed0:
        move_word(7, 0x2000);
        return resume(8, 0x7ed4);
    case 0x7ed4:
        CPU.d[3] = 3;
        flags_logic32(3);
        return resume(8, 0x7ed6);
    case 0x7ed6:
        CPU.d[2] = 1;
        flags_logic32(1);
        return resume(8, 0x7ed8);
    case 0x7ed8:
        CPU.d[4] = 3;
        CPU.d[0] = m68k_read16(CPU.a[2]);
        CPU.a[2] += 2;
        flags_logic16(CPU.d[0]);
        return resume(24, 0x7ede);
    case 0x7ede: {
        unsigned nibble = (CPU.d[0] >> 12) & 15;
        unsigned color = m68k_read8(CPU.a[5] + nibble);
        word(1, (color << 4) | color);
        CPU.d[5] = lsl32(CPU.d[5], 8);
        byte(5, CPU.d[1]);
        result((CPU.d[0] << 4) & 65535);
        return resume(94, dbra_word(4) ? 0x7ede : 0x7ef8);
    }
    case 0x7ef8:
        CPU.cycles += 26;
        CPU.a[7] -= 2;
        m68k_write16(CPU.a[7], get_sr());
        set_sr(0x2700);
        result(7);
        return 0x7f00;
    case 0x7f00:
        CPU.cycles += 58;
        m68k_write32(CPU.a[3], CPU.d[6]);
        m68k_write32(CPU.a[4], CPU.d[5]);
        CPU.d[6] = add32(CPU.d[6], 0x40000);
        return dbra_word(0) ? 0x7f00 : 0x7f0e;
    case 0x7f0e:
        CPU.cycles += 18;
        restore_sr();
        return dbra_word(2) ? 0x7ed8 : 0x7f14;
    case 0x7f14:
        CPU.a[2] += 28;
        return resume(26, dbra_word(3) ? 0x7ed6 : 0x7f1c);
    case 0x7f1c:
        CPU.d[0] = 0x4a2d6;
        CPU.d[1] = 192;
        flags_logic32(192);
        CPU.a[0] = 0x4a2dc;
        CPU.a[1] = sx16(0xf5b0);
        return call(84, 0x1000, 0x7f36);
    case 0x7f36: {
        m68k_write16(PREVIEW, CPU.d[0]);
        uint16_t attr = m68k_read16(CPU.a[0] + 6) | CPU.d[7];
        m68k_write16(CPU.a[0] + 6, attr);
        flags_logic16(attr);
        return call(46, 0x8872, 0x7f44);
    }
    case 0x7f44:
        restore_regs(2, 7, 2, 5);
        return return_to_caller(108);
    default: abort();
    }
}

static uint32_t clear_window(void) {
    switch (m68k_cur_block) {
    case 0x20060:
        save_regs(0, 1, 0, 0);
        return call(60, 0xfe4, 0x20068);
    case 0x20068: return call(28, 0x43f2, 0x2006e);
    case 0x2006e: {
        CPU.cycles += 154;
        uint32_t addr = m68k_read16(WINDOW);
        CPU.a[0] = DATA;
        set_sr(0x2700);
        m68k_write32(CONTROL, 0x40000000 | ((addr & 0x3fff) << 16) | (addr >> 14));
        CPU.d[0] = 0x24202420;
        move_word(1, 1023);
        return 0x2009e;
    }
    case 0x2009e:
        CPU.cycles += 22;
        m68k_write32(CPU.a[0], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return dbra_word(1) ? 0x2009e : 0x200a4;
    case 0x200a4:
        CPU.cycles += 60;
        set_sr(0x2000);
        restore_regs(0, 1, 0, 0);
        return restore();
    default: abort();
    }
}

native_fn catalog_sprites_lookup(uint32_t pc) {
    if (pc >= 0x20060 && pc <= 0x200a4) return clear_window;
    if (pc >= 0x7e8e && pc <= 0x7f44) return miniature;
    if (pc >= 0x7f8c && pc <= 0x8088) return animate;
    if ((pc >= 0x7e1e && pc <= 0x7e46) || (pc >= 0x7f4a && pc <= 0x7f6e) ||
        (pc >= 0x808a && pc <= 0x809a) || (pc >= 0x8872 && pc <= 0x88ba) ||
        pc == 0x85ea) return sprites;
    return NULL;
}
