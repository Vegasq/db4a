/* The map directory at $1B276 packs a size flag into bit 31 of each
 * ROM address. The 24-bit bus ignores it. Both sizes ultimately use
 * the same 64-cell stride in the terrain and object grids. */
#include "unit_internal.h"

enum { TERRAIN = 0xff6c98, CELLS = 0xff7d9c, START = 0xffc238,
       FOREGROUND = 0xffffe3be, BACKGROUND = 0xffffe3ec,
       CONTROL = 0xc00004, DATA = 0xc00000 };

static uint32_t terrain(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1b1d4: {
        save_regs(2, 3, 2, 2);
        uint16_t mask = m68k_read16(0xffc224);
        CPU.d[3] = (uint16_t)((mask >> 7) | (mask << 9));
        CPU.a[0] = CELLS;
        word(0, lsl16(CPU.d[0] - 1, 2));
        CPU.a[1] = m68k_read32(0x1b276 + sx16(CPU.d[0]));
        CPU.a[2] = TERRAIN;
        result(CPU.a[1]);
        return resume(184, CPU.n ? 0x1b214 : 0x1b1fe);
    }
    case 0x1b1fe:
        move_word(1, 4095);
        return resume(8, 0x1b202);
    case 0x1b214:
        CPU.a[0] += 4 * (16 * 64 + 16);
        CPU.a[2] += 16 * 64 + 16;
        CPU.d[2] = 31;
        flags_logic32(31);
        return resume(40, 0x1b21e);
    case 0x1b21e:
        CPU.d[1] = 31;
        flags_logic32(31);
        return resume(8, 0x1b220);
    case 0x1b202: case 0x1b220:
        CPU.d[0] = CPU.d[3];
        byte(0, m68k_read8(CPU.a[1]++));
        m68k_write8(CPU.a[2]++, CPU.d[0]);
        result(swap32(CPU.d[0]));
        m68k_write32(CPU.a[0], CPU.d[0]);
        CPU.a[0] += 4;
        return resume(46, dbra_word(1) ? pc : pc + 14);
    case 0x1b210:
        return resume(10, 0x1b23a);
    case 0x1b22e:
        CPU.a[0] += 128;
        CPU.a[2] += 32;
        return resume(42, dbra_word(2) ? 0x1b21e : 0x1b23a);
    case 0x1b23a:
        CPU.a[0] = TERRAIN;
        CPU.a[1] = CELLS;
        word(2, 4095);
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(56, 0x1b24c);
    case 0x1b24c:
        byte(3, m68k_read8(CPU.a[0]));
        cmp8(CPU.d[3], 0xb0);
        return resume(30, CPU.z ? 0x1b254 : 0x1b25a);
    case 0x1b254: case 0x1b260:
        move_word(3, pc == 0x1b254 ? 0x7f : 0xbf);
        return resume(pc == 0x1b254 ? 18 : 8, 0x1b264);
    case 0x1b25a:
        cmp8(CPU.d[3], 0xc0);
        return resume(22, CPU.z ? 0x1b260 : 0x1b264);
    case 0x1b264:
        m68k_write8(CPU.a[0]++, CPU.d[3]);
        m68k_write8(CPU.a[1] + 1, CPU.d[3]);
        CPU.a[1] += 4;
        flags_logic8(CPU.d[3]);
        return resume(46, dbra_word(2) ? 0x1b24c : 0x1b270);
    case 0x1b270:
        restore_regs(2, 3, 2, 2);
        return return_to_caller(52);
    default: abort();
    }
}

/* Convert the scenario rectangle to pixels and clamp the initial view
 * to the playable area, allowing for the width register and 224 lines. */
static uint32_t viewport(void) {
    uint32_t pc = m68k_cur_block, view = CPU.a[0], rect = CPU.a[1];
    switch (pc) {
    case 0x59da: {
        uint16_t tile = m68k_read16(START);
        m68k_write16(view, ((tile & 63) << 5) + 7);
        m68k_write16(view + 2, ((tile >> 1) & 0x7e0) + 7);
        m68k_write16(view + 0xe4, 0);
        m68k_write32(view + 0xe6, 0x4ade8);
        m68k_write32(view + 12, 0x800080);
        uint32_t origin = m68k_read32(rect) << 5;
        m68k_write32(0xffbf54, origin);
        for (unsigned off = 16; off <= 22; off += 2)
            m68k_write16(view + off, off < 20 ? origin : origin >> 16);
        uint32_t size = m68k_read32(rect + 4) << 5;
        m68k_write16(view + 18, origin + size - 224);
        CPU.d[0] = swap32((size & 0xffff0000) | (uint16_t)(size - 224));
        word(0, CPU.d[0] - m68k_read16(0xffffe00a));
        m68k_write16(view + 22, add16(origin >> 16, CPU.d[0]));
        word(0, m68k_read16(view + 16));
        cmp16(CPU.d[0], m68k_read16(view + 2));
        return resume(398, cond_le() ? 0x5a54 : 0x5a4e);
    }
    case 0x5a54:
        word(0, m68k_read16(view + 18));
        cmp16(CPU.d[0], m68k_read16(view + 2));
        return resume(34, cond_ge() ? 0x5a62 : 0x5a5e);
    case 0x5a4e: case 0x5a5e:
        m68k_write16(view + 2, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(pc == 0x5a4e ? 22 : 12, 0x5a62);
    case 0x5a62: case 0x5a6e:
        word(0, m68k_read16(view + (pc == 0x5a62 ? 20 : 22)));
        cmp16(CPU.d[0], m68k_read16(view));
        if (pc == 0x5a62) return resume(30, cond_le() ? 0x5a6e : 0x5a6a);
        return resume(30, cond_ge() ? 0x5a78 : 0x5a76);
    case 0x5a6a: case 0x5a76:
        m68k_write16(view, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(pc == 0x5a6a ? 18 : 8, 0x5a78);
    case 0x5a78:
        return return_to_caller(16);
    default: abort();
    }
}

static uint32_t planes(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x5a7a:
        save(CPU.a[2]);
        CPU.a[1] = m68k_read32(CPU.a[7] + 8);
        m68k_write8(FOREGROUND + 10, 0);
        m68k_write8(BACKGROUND + 10, 0);
        m68k_write16(FOREGROUND + 4, m68k_read16(0xffe022));
        m68k_write16(FOREGROUND + 6, 0xe3b6);
        m68k_write16(BACKGROUND + 6, 0xe3b8);
        m68k_write16(FOREGROUND + 8, 0xe3ba);
        m68k_write16(BACKGROUND + 8, 0xe3bc);
        m68k_write16(BACKGROUND + 4, m68k_read16(0xffe024));
        flags_logic16(m68k_read16(BACKGROUND + 4));
        CPU.a[0] = FOREGROUND;
        return call(232, 0x59da, 0x5ab8);
    case 0x5ab8:
        m68k_write32(CPU.a[0] + 24, CELLS | 0xff000000);
        flags_logic32(CELLS);
        CPU.a[0] = BACKGROUND;
        return call(66, 0x59da, 0x5acc);
    case 0x5acc:
        m68k_write32(CPU.a[0] + 24, CELLS);
        CPU.a[2] = restore();
        push_long(CPU.d[2]);
        return call(82, 0xfe4, 0x5ae0);
    case 0x5ae0:
        CPU.cycles += 126;
        mask_interrupts();
        move_word(0, m68k_read16(BACKGROUND + 2));
        m68k_write16(0xffe3ba, CPU.d[0]);
        m68k_write16(0xffe3bc, CPU.d[0]);
        word(0, sub16(1024, m68k_read16(BACKGROUND)));
        m68k_write16(0xffe3b6, CPU.d[0]);
        m68k_write16(0xffe3b8, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return call(0, 0xfa2, 0x5b06);
    case 0x5b06: case 0x5b2e:
        CPU.cycles += pc == 0x5b06 ? 122 : 94;
        if (pc == 0x5b06) {
            CPU.a[0] = DATA;
            CPU.d[0] = 0;
        }
        CPU.d[1] = (uint32_t)m68k_read16(pc == 0x5b06 ? 0xffe022 : 0xffe024) << 2;
        word(1, lsr16(CPU.d[1], 2) | 0x4000);
        CPU.d[1] = swap32(CPU.d[1]);
        m68k_write32(CONTROL, CPU.d[1]);
        move_word(2, 2047);
        return pc == 0x5b06 ? 0x5b28 : 0x5b48;
    case 0x5b28: case 0x5b48:
        CPU.cycles += 18;
        m68k_write16(CPU.a[0], CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return dbra_word(2) ? pc : pc + 6;
    case 0x5b4e:
        CPU.cycles += 36;
        restore_sr();
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return restore();
    default: abort();
    }
}

/* Cursor, digit strip and the interleaved pattern transfers. Negative
 * sources are already unpacked. The other rows alternate two buffers. */
static uint32_t graphics(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x4ad2:
        save(CPU.a[2]);
        CPU.a[2] = 0xffbf12;
        push_long(0x10000);
        save(CPU.a[2]);
        return call(104, 0x950c, 0x4ae8);
    case 0x4ae8:
        CPU.a[7] += 8;
        return call(40, 0x13d4, 0x4aee);
    case 0x4aee:
        m68k_write16(0xffbf62, 0);
        CPU.a[0] = 0x64de6;
        CPU.d[0] = 0xffbf5a;
        CPU.d[1] = 0xa0008;
        flags_logic32(CPU.d[1]);
        CPU.a[1] = sx16(0xf3a8);
        return call(92, 0x1000, 0x4b0e);
    case 0x4b0e:
        m68k_write16(0xffbf60, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        return call(40, 0x1316, 0x4b18);
    case 0x4b18:
        m68k_write8(0xffbf5e, 0xfa);
        CPU.a[2] = restore();
        flags_logic8(0xfa);
        return return_to_caller(48);
    case 0x962c:
        save_regs(2, 3, 1, 0);
        CPU.d[2] = 0x10f6c0;
        CPU.d[3] = 5;
        flags_logic32(5);
        return resume(48, 0x9638);
    case 0x9638:
        CPU.a[0] = 0x50acc;
        CPU.d[0] = 2;
        CPU.d[1] = swap32(CPU.d[2]);
        flags_logic32(CPU.d[1]);
        return call(60, 0x38e, 0x9648);
    case 0x9648:
        word(2, add16(CPU.d[2], 32));
        return resume(22, dbra_word(3) ? 0x9638 : 0x9650);
    case 0x9650:
        CPU.a[0] = 0xffc85e;
        m68k_write32(0xffc85a, 0);
        m68k_write32(CPU.a[0], 0);
        flags_logic32(0);
        restore_regs(2, 3, 1, 0);
        return return_to_caller(92);
    case 0xa41e:
        save_regs(2, 4, 2, 2);
        CPU.a[2] = 0xa488;
        CPU.d[3] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        flags_logic32(CPU.d[3]);
        return resume(76, 0xa42a);
    case 0xa42a: case 0xa456:
        CPU.d[4] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        flags_logic32(CPU.d[4]);
        if (pc == 0xa42a) return resume(22, CPU.n ? 0xa444 : 0xa42e);
        return resume(22, CPU.n ? 0xa46c : 0xa45a);
    case 0xa42e: case 0xa452: case 0xa476: case 0xa47e:
        return call(24, 0xfe4, pc + 4);
    case 0xa432: case 0xa45a:
        word(0, add16(CPU.d[3], CPU.d[3]));
        CPU.a[0] = CPU.d[4];
        CPU.a[1] = CPU.d[4] = pc == 0xa432 ? 0xff0000 : 0xff0800;
        flags_logic32(CPU.d[4]);
        return call(60, 0xc32, pc + 18);
    case 0xa444: case 0xa46c:
        CPU.d[0] = 2;
        CPU.d[1] = CPU.d[3];
        flags_logic32(CPU.d[1]);
        CPU.a[0] = CPU.d[4];
        return call(40, 0x38e, pc + 10);
    case 0xa44e: case 0xa47a:
        CPU.d[3] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        flags_logic32(CPU.d[3]);
        return resume(22, CPU.z ? 0xa47e : pc == 0xa44e ? 0xa452 : 0xa42a);
    case 0xa482:
        restore_regs(2, 4, 2, 2);
        return return_to_caller(60);
    default: abort();
    }
}

native_fn scenario_map_lookup(uint32_t pc) {
    if (pc >= 0x1b1d4 && pc <= 0x1b270) return terrain;
    if (pc >= 0x59da && pc <= 0x5a78) return viewport;
    if (pc >= 0x5a7a && pc <= 0x5b4e) return planes;
    if ((pc >= 0x4ad2 && pc <= 0x4b18) || (pc >= 0x962c && pc <= 0x9650) ||
        (pc >= 0xa41e && pc <= 0xa482)) return graphics;
    return NULL;
}
