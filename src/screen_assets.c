/* $C7D0E. A 16-byte scene entry selects pattern data, a plane map,
 * a palette and an extra pattern strip. The 68000 passes the plane
 * selector in the top byte of the map address, outside its 24-bit bus. */
#include "unit_internal.h"

enum {
    SCENES = 0xc7c18, PLANES = 0xc7dda, WINDOWS = 0xc7de0, WINDOW = 0xffe01e,
    CTRL = 0xc00004, SCRATCH = 0xffff0000, SAVED_PALETTE = 0xffffe334
};

static uint32_t load_scene(void) {
    switch (m68k_cur_block) {
    case 0xc7d0e:
        save(CPU.a[3]);
        save(CPU.a[2]);
        for (int i = 4; i >= 2; --i) save(CPU.d[i]);
        CPU.a[0] -= sx16(CPU.a[0]);
        return call(84, 0x1088, 0xc7d18);
    case 0xc7d18:
        CPU.a[2] = SCENES + lsl16(m68k_read16(CPU.a[7] + 24), 4);
        result(m68k_read32(CPU.a[2]));
        CPU.a[2] += 4;
        return resume(80, CPU.z ? 0xc7d36 : 0xc7d2a);
    case 0xc7d2a:
        CPU.a[0] = CPU.d[0];
        CPU.a[1] = 0;
        return call(36, 0xcd8, 0xc7d32);
    case 0xc7d32: return call(24, 0xfe4, 0xc7d36);
    case 0xc7d36:
        CPU.d[2] = m68k_read8(CPU.a[2]);
        result(m68k_read32(CPU.a[2]));
        CPU.a[2] += 4;
        return resume(38, CPU.z ? 0xc7da0 : 0xc7d40);
    case 0xc7d40: {
        uint32_t base = sx16(m68k_read16(PLANES + sx16(CPU.d[2])));
        move_word(4, m68k_read16(base));
        CPU.a[3] = CPU.d[0];
        return resume(46, 0xc7d4e);
    }
    case 0xc7d4e:
        move_word(3, m68k_read16(CPU.a[3]));
        CPU.a[3] += 2;
        return resume(18, CPU.z ? 0xc7d94 : 0xc7d54);
    case 0xc7d54:
        CPU.z = !(CPU.d[3] & 0x8000);
        return resume(18, CPU.z ? 0xc7d5c : 0xc7d66);
    case 0xc7d5c:
        /* Uncompressed span uses the full incoming D4 as its source. */
        move_word(3, CPU.d[3] & 0x7fff);
        CPU.a[0] = CPU.d[4];
        return resume(26, 0xc7d7e);
    case 0xc7d66:
        word(3, CPU.d[3] & 0x7fff);
        move_word(0, CPU.d[3]);
        CPU.a[0] = m68k_read32(CPU.a[3]);
        CPU.a[3] += 4;
        CPU.a[1] = SCRATCH;
        return call(72, 0xc32, 0xc7d78);
    case 0xc7d78:
        CPU.a[0] = SCRATCH;
        return resume(20, 0xc7d7e);
    case 0xc7d7e:
        CPU.d[1] = CPU.d[4] << 16;
        word(4, add16(CPU.d[4], CPU.d[3]));
        word(3, lsr16(CPU.d[3], 1));
        word(1, CPU.d[3]);
        result(2);
        return call(62, 0x38e, 0xc7d8e);
    case 0xc7d8e: return call(24, 0xfe4, 0xc7d92);
    case 0xc7d92: return resume(10, 0xc7d4e);
    case 0xc7d94:
        word(2, add16(CPU.d[2], CPU.d[2]));
        push_long(m68k_read32(WINDOWS + sx16(CPU.d[2])));
        return call(50, 0xc7e82, 0xc7d9e);
    case 0xc7d9e:
        CPU.a[7] += 4;
        return resume(16, 0xc7da0);
    case 0xc7da0:
        CPU.d[2] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        flags_logic32(CPU.d[2]);
        return resume(22, CPU.z ? 0xc7db8 : 0xc7da4);
    case 0xc7da4: return resume(10, cond_lt() ? 0xc7db2 : 0xc7da6);
    case 0xc7da6:
        CPU.a[0] = CPU.d[2];
        return call(28, 0xf56, 0xc7dac);
    case 0xc7dac: return call(24, 0xfe4, 0xc7db0);
    case 0xc7db0: return resume(10, 0xc7db8);
    case 0xc7db2:
        CPU.d[2] = SAVED_PALETTE;
        flags_logic32(CPU.d[2]);
        return resume(12, 0xc7db8);
    case 0xc7db8:
        result(m68k_read32(CPU.a[2]));
        return resume(22, CPU.z ? 0xc7dd2 : 0xc7dbc);
    case 0xc7dbc:
        CPU.a[0] = CPU.d[0];
        CPU.d[0] = 2;
        CPU.d[1] = 0x80000000u | lsr16(m68k_read16(CPU.a[0]), 1);
        CPU.a[0] += 2;
        return call(70, 0x38e, 0xc7dce);
    case 0xc7dce: return call(24, 0xfe4, 0xc7dd2);
    case 0xc7dd2:
        CPU.a[0] = CPU.d[2];
        for (int i = 2; i <= 4; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(72);
    default: abort();
    }
}

static uint32_t window_plane(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xc7dec: case 0xc7e22: {
        bool victory = pc == 0xc7e22;
        unsigned frame = lsl16(m68k_read16(CPU.a[7] + 4) & 3, 2);
        CPU.a[0] = m68k_read32((victory ? 0xc5daa : 0xc4ff2) + frame);
        move_word(0, m68k_read16(victory ? 0xc5002 : 0xc3d82));
        CPU.a[1] = SCRATCH;
        return call(128, 0xc32, pc + 32);
    }
    case 0xc7e0c: case 0xc7e42:
        CPU.a[0] = SCRATCH;
        CPU.d[1] = (uint32_t)m68k_read16(WINDOW) << 16 | 0x700;
        result(2);
        return resume(68, 0x38e);
    case 0xc7e58:
        CPU.cycles += 90;
        word(0, m68k_read16(CPU.a[7] + 4));
        m68k_write16(WINDOW, CPU.d[0]);
        CPU.d[1] = 10;
        move_word(0, lsr16(CPU.d[0], 10) | 0x8300);
        m68k_write16(CTRL, CPU.d[0]);
        return restore();
    case 0xc7e70:
        CPU.cycles += 56;
        word(0, 0x8318);
        m68k_write16(CTRL, CPU.d[0]);
        m68k_write16(WINDOW, 0x6000);
        flags_logic16(0x6000);
        return restore();
    case 0xc7e82:
        CPU.cycles += 84;
        CPU.a[0] = CTRL;
        move_word(0, 0x9100 | m68k_read16(CPU.a[7] + 4));
        m68k_write16(CTRL, CPU.d[0]);
        move_word(0, 0x9200 | m68k_read16(CPU.a[7] + 6));
        m68k_write16(CTRL, CPU.d[0]);
        return restore();
    case 0xc7e9e: return return_to_caller(16);
    default: abort();
    }
}

/* The result panel is a sprite with a private 16-colour bank. Copy
 * the fourth bank to the palette buffer as well as queuing it for CRAM. */
static uint32_t result_sprite(void) {
    switch (m68k_cur_block) {
    case 0x9d06:
        save(CPU.a[2]);
        return call(48, 0x4372, 0x9d10);
    case 0x9d10: {
        uint16_t index = m68k_read16(CPU.a[7] + 8) * 4;
        CPU.a[2] = 0x9d80 + sx16(add16(index * 2, index));
        CPU.a[0] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        CPU.d[0] = 2;
        CPU.d[1] = 0xb00001c0;
        flags_logic32(CPU.d[1]);
        return call(112, 0x38e, 0x9d2e);
    }
    case 0x9d2e:
        m68k_write32(0xffc752, 0x008000f0);
        CPU.d[0] = 0xffc752;
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[0] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        CPU.a[1] = sx16(0xf3a8);
        return call(92, 0x1000, 0x9d4a);
    case 0x9d4a: return call(24, 0x13d4, 0x9d4e);
    case 0x9d4e:
        m68k_write8(0xffc757, 0);
        word(0, 0x102);
        CPU.d[1] = 0x600010;
        flags_logic32(CPU.d[1]);
        CPU.a[0] = m68k_read32(CPU.a[2]);
        return call(72, 0x38e, 0x9d64);
    case 0x9d64:
        CPU.a[0] = m68k_read32(CPU.a[2]) + 96;
        CPU.a[1] = sx16(0xe314);
        result(15);
        return resume(68, 0x9d74);
    case 0x9d74: {
        uint16_t color = m68k_read16(CPU.a[0]);
        CPU.a[0] += 2;
        m68k_write16(CPU.a[1], color);
        CPU.a[1] += 2;
        flags_logic16(color);
        return resume(22, dbra_word(0) ? 0x9d74 : 0x9d7a);
    }
    case 0x9d7a:
        CPU.a[2] = restore();
        return return_to_caller(36);
    default: abort();
    }
}

native_fn screen_assets_lookup(uint32_t pc) {
    if (pc >= 0x9d06 && pc <= 0x9d7a) return result_sprite;
    if (pc >= 0xc7d0e && pc <= 0xc7dd2) return load_scene;
    if (pc >= 0xc7dec && pc <= 0xc7e9e) return window_plane;
    return NULL;
}
