/* $004B34 changes the main and secondary cursor frames. A negative
 * first index picks the alternate descriptor table. A negative
 * second index leaves the secondary frame alone. */
#include "unit_internal.h"

enum {
    MAIN = 0xffbf18, SECOND = 0xffbf60, MAIN_FRAME = 0xffbf62, SECOND_FRAME = 0xffbf64,
    TILES = 0xffbf04, FLAGS = 0xffbf0c, DELTA = 0xffbf0e, POSITION_XY = 0xffbf12
};

static void install_frame(unsigned slot) {
    m68k_write32(CPU.a[0] + 8, m68k_read32(CPU.a[1] + 4));
    CPU.d[0] = m68k_read32(CPU.a[1]) & 0xffffff;
    m68k_write32(TILES + 4 * slot, CPU.d[0]);
    set_sr(0x2000);
}

static uint32_t cursor_frame(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x4b34:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(22, cond_lt() ? 0x4bf2 : 0x4b3c);
    case 0x4b3c:
        cmp16(CPU.d[0], m68k_read16(MAIN_FRAME));
        return resume(26, CPU.z ? 0x4b9a : 0x4b44);
    case 0x4b44:
        m68k_write16(MAIN_FRAME, CPU.d[0]);
        CPU.a[0] = sx16(m68k_read16(MAIN));
        set_sr(0x2700);
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[0] + 6) & 0x9fff);
        cmp16(CPU.d[0], 28);
        return resume(82, CPU.z ? 0x4b66 : 0x4b60);
    case 0x4b60:
        cmp16(CPU.d[0], 30);
        return resume(22, CPU.z ? 0x4b66 : 0x4b76);
    case 0x4b66: {
        uint16_t house = m68k_read16(PLAYER_HOUSE);
        word(1, m68k_read16(0x4b2e + sx16(add16(house, house))));
        uint16_t attr = m68k_read16(CPU.a[0] + 6) | CPU.d[1];
        m68k_write16(CPU.a[0] + 6, attr);
        flags_logic16(attr);
        return resume(46, 0x4b76);
    }
    case 0x4b76: case 0x4ba8: {
        bool second = pc == 0x4ba8;
        if (second) m68k_write16(SECOND_FRAME, CPU.d[0]);
        CPU.d[0] = sx16(CPU.d[0]);
        word(0, CPU.d[0] << 3);
        CPU.a[1] = 0x60e84 + CPU.d[0];
        if (second) {
            CPU.a[0] = sx16(m68k_read16(SECOND));
            set_sr(0x2700);
        }
        install_frame(second);
        return resume(second ? 178 : 138, second ? 0x4bdc : 0x4b9a);
    }
    case 0x4b9a:
        move_word(0, m68k_read16(CPU.a[7] + 6));
        return resume(22, cond_lt() ? 0x4bdc : 0x4ba0);
    case 0x4ba0:
        cmp16(CPU.d[0], m68k_read16(SECOND_FRAME));
        return resume(26, CPU.z ? 0x4bdc : 0x4ba8);
    case 0x4bdc:
        m68k_write32(POSITION_XY, add32(m68k_read32(POSITION_XY), m68k_read32(DELTA)));
        result(0);
        m68k_write32(DELTA, 0);
        return return_to_caller(88);
    case 0x4bf2:
        cmp16(CPU.d[0], m68k_read16(MAIN_FRAME));
        return resume(26, CPU.z ? 0x4bdc : 0x4bfa);
    case 0x4bfa:
        m68k_write16(MAIN_FRAME, CPU.d[0]);
        m68k_write16(SECOND_FRAME, CPU.d[0]);
        CPU.a[0] = sx16(m68k_read16(MAIN));
        CPU.a[1] = 0x64fe2;
        word(0, (0u - CPU.d[0]) << 2);
        m68k_write32(CPU.a[0] + 8, m68k_read32(CPU.a[1] + sx16(CPU.d[0]) - 4));
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[0] + 6) & 0x9fdf);
        set_sr(0x2700);
        m68k_write32(TILES, 0x6473e);
        CPU.d[0] = 0x6483e;
        m68k_write32(TILES + 4, CPU.d[0]);
        set_sr(0x2000);
        return return_to_caller(266);
    default: abort();
    }
}

static uint32_t hide_cursor(void) {
    switch (m68k_cur_block) {
    case 0x4c58: case 0x4c6e:
        move_word(0, m68k_read16(m68k_cur_block == 0x4c58 ? SECOND : MAIN));
        return resume(26, CPU.z ? 0x4c86 : m68k_cur_block + 8);
    case 0x4c60: case 0x4c76: {
        uint32_t addr = FLAGS + (m68k_cur_block == 0x4c60);
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 2);
        m68k_write8(addr, flags & ~2);
        CPU.a[0] = sx16(CPU.d[0]);
        return resume(46, 0x1316);
    }
    case 0x4c86:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn cursor_sprite_lookup(uint32_t pc) {
    if (pc >= 0x4b34 && pc <= 0x4bfa) return cursor_frame;
    if (pc >= 0x4c58 && pc <= 0x4c86) return hide_cursor;
    return NULL;
}
