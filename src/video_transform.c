/* Tile rectangles use X in the high word, Y in the low word. A row
 * is 64 words in VRAM, dense in the temporary buffers. */
#include "unit_internal.h"

static void tile_offset(unsigned reg) {
    word(reg, CPU.d[reg] << 6);
    CPU.d[reg] = swap32(CPU.d[reg]);
    word(reg, 2 * ((uint16_t)CPU.d[reg] + (CPU.d[reg] >> 16)));
}

static uint32_t copy_rectangle(void) {
    switch (m68k_cur_block) {
    case 0x788:
        save_regs(2, 6, 1, 0);
        for (unsigned i = 0; i < 2; ++i) {
            tile_offset(i);
            CPU.a[i] += sx16(CPU.d[i]);
            word(5+i, CPU.a[i]);
        }
        word(3, CPU.d[2] - 1);
        CPU.d[2] = swap32(CPU.d[2]);
        word(2, add16(CPU.d[2], CPU.d[2]));
        return resume(156, 0x7b0);
    case 0x7b0:
        word(0, 0x401);
        CPU.a[0] = sx16(CPU.d[5]);
        CPU.d[1] = (CPU.d[6] << 16) | (uint16_t)CPU.d[2];
        flags_logic16(CPU.d[1]);
        return call(42, 0x38e, 0x7c0);
    case 0x7c0:
        word(5, CPU.d[5] + 128);
        word(6, add16(CPU.d[6], 128));
        return resume(34, dbra_word(3) ? 0x7b0 : 0x7cc);
    case 0x7cc:
        restore_regs(2, 6, 1, 0);
        return return_to_caller(68);
    default: abort();
    }
}

/* $AFE reverses each row. $B8E reads the dense buffer backwards in
 * one pass. Both toggle the horizontal flip bit on each tile. */
static uint32_t reflect(void) {
    uint32_t pc = m68k_cur_block;
    bool reverse_rows = pc >= 0xb8e;
    switch (pc) {
    case 0xafe: case 0xb8e:
        CPU.cycles += reverse_rows ? 180 : 172;
        save_regs(2, 7, 1, 0);
        CPU.d[2] = CPU.d[0];
        CPU.d[3] = CPU.d[1];
        word(4, CPU.a[0]);
        word(5, CPU.d[3] - 1);
        CPU.d[7] = swap32(CPU.d[3]);
        if (reverse_rows) word(7, CPU.d[7] - 1);
        word(1, CPU.d[0] << 6);
        tile_offset(0);
        word(6, add16(CPU.d[4], CPU.d[0]));
        CPU.a[0] = 0xffff0000;
        mask_interrupts();
        return reverse_rows ? 0xbbc : 0xb2a;
    case 0xb2a: case 0xbbc:
        word(0, CPU.d[6]);
        CPU.d[1] = 0;
        flags_logic32(0);
        return call(30, 0xf78, pc + 8);
    case 0xb32: case 0xbc4:
        if (reverse_rows) move_word(0, CPU.d[7]);
        else word(0, sub16(CPU.d[7], 1));
        return resume(reverse_rows ? 4 : 12, reverse_rows ? 0xbc6 : 0xb36);
    case 0xb36: case 0xbc6: {
        CPU.cycles += 30;
        uint16_t tile = m68k_read16(0xc00000);
        m68k_write16(CPU.a[0], tile);
        CPU.a[0] += 2;
        flags_logic16(tile);
        return dbra_word(0) ? pc : pc + 10;
    }
    case 0xb40: case 0xbd0:
        word(6, add16(CPU.d[6], 128));
        return resume(22, dbra_word(5) ? (reverse_rows ? 0xbbc : 0xb2a) : pc + 8);
    case 0xb48: case 0xbd8:
        CPU.cycles += reverse_rows ? 40 : 80;
        restore_sr();
        if (!reverse_rows) {
            word(6, 2*CPU.d[7]);
            CPU.a[0] = 0xffff0000 + sx16(CPU.d[6]);
            word(6, 2*CPU.d[6]);
        }
        CPU.a[1] = 0xffff1000;
        word(5, sub16(CPU.d[3], 1));
        return reverse_rows ? 0xbe4 : 0xb62;
    case 0xb62: case 0xbe4:
        if (reverse_rows) move_word(1, CPU.d[7]);
        else word(1, sub16(CPU.d[7], 1));
        return resume(reverse_rows ? 4 : 12, reverse_rows ? 0xbe6 : 0xb66);
    case 0xb66: case 0xbe6:
        CPU.a[0] -= 2;
        move_word(0, m68k_read16(CPU.a[0]) ^ 0x800);
        m68k_write16(CPU.a[1], CPU.d[0]);
        CPU.a[1] += 2;
        return resume(40, dbra_word(1) ? pc : pc + 12);
    case 0xb72: case 0xbf2:
        if (!reverse_rows) CPU.a[0] += sx16(CPU.d[6]);
        return resume(reverse_rows ? 10 : 18, dbra_word(5) ?
                      (reverse_rows ? 0xbe4 : 0xb62) : (reverse_rows ? 0xbf6 : 0xb78));
    case 0xb78: case 0xbf6:
        CPU.d[0] = CPU.d[2];
        CPU.d[1] = CPU.d[3];
        flags_logic32(CPU.d[1]);
        CPU.a[0] = 0xffff1000;
        CPU.a[1] = sx16(CPU.d[4]);
        return call(50, 0x7f0, pc + 16);
    case 0xb88: case 0xc06:
        restore_regs(2, 7, 1, 0);
        return return_to_caller(76);
    default: abort();
    }
}

static uint32_t polar(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xab0: {
        save_regs(2, 3, 1, 0);
        unsigned angle = (uint16_t)CPU.d[0];
        int radius = (int16_t)CPU.d[1];
        unsigned index = 2 * (angle & 63);
        word(3, radius);
        word(2, angle >> 6);
        CPU.a[0] = 0x30c;
        CPU.d[0] = (uint32_t)(radius * (int16_t)m68k_read16(0x38c - index)) >> 8;
        CPU.d[1] = lsr32(radius * (int16_t)m68k_read16(0x30c + index), 8);
        flags_logic16(CPU.d[2]);
        return resume(318, CPU.z ? 0xaf8 : 0xae0);
    }
    case 0xae0: case 0xaea:
        word(2, sub16(CPU.d[2], 1));
        return resume(18, pc + (CPU.z ? 4 : 10));
    case 0xae4: case 0xaf4: {
        uint32_t x = CPU.d[0];
        CPU.d[0] = CPU.d[1];
        CPU.d[1] = x;
        unsigned neg = pc == 0xaf4;
        word(neg, sub16(0, CPU.d[neg]));
        return resume(neg ? 10 : 20, 0xaf8);
    }
    case 0xaee:
        word(0, sub16(0, CPU.d[0]));
        word(1, sub16(0, CPU.d[1]));
        return resume(18, 0xaf8);
    case 0xaf8:
        restore_regs(2, 3, 1, 0);
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t random_byte(void) {
    save_regs(2, 3, 1, 0);
    uint8_t tail = m68k_read8(0xffe019);
    uint8_t hi = m68k_read8(0xffe018);
    uint8_t lo = m68k_read8(0xffe017);
    uint8_t feedback = lsr8(tail, 2);
    m68k_write8(0xffe017, roxl8(lo, 1));
    byte(1, roxl8(hi, 1));
    m68k_write8(0xffe018, CPU.d[1]);
    CPU.x ^= 1;
    lsr8(subx8(feedback, tail), 1);
    tail = roxr8(tail, 1);
    m68k_write8(0xffe019, tail);
    move_word(0, (uint8_t)(tail ^ CPU.d[1]));
    restore_regs(2, 3, 1, 0);
    return return_to_caller(254);
}

static uint32_t diagnostic(void) {
    switch (m68k_cur_block) {
    case 0xa3c:
        move_word(2, CPU.d[0]);
        return call(22, 0x4e8, 0xa42);
    case 0xa42: return call(18, 0x45c, 0xa46);
    case 0xa46: return call(18, 0xfe4, 0xa4a);
    case 0xa4a: return call(18, 0xfd4, 0xa4e);
    case 0xa4e:
        CPU.cycles += 140;
        set_sr(get_sr() | 0x700);
        m68k_write32(0xc00004, 0xc0000000);
        word(2, add16(CPU.d[2], CPU.d[2]));
        word(0, m68k_read16(0xa74 + sx16(CPU.d[2])));
        m68k_write16(CPU.a[6], CPU.d[0]);
        m68k_write16(0xc00004, 0x8164);
        m68k_write16(0xffffe00c, 0x8164);
        flags_logic16(0x8164);
        m68k_illegal(0xa72);
        return 0xa74;
    default: abort();
    }
}

native_fn video_transform_lookup(uint32_t pc) {
    if (pc >= 0x788 && pc <= 0x7cc) return copy_rectangle;
    if (pc >= 0xa3c && pc <= 0xa4e) return diagnostic;
    if (pc >= 0xab0 && pc <= 0xaf8) return polar;
    if (pc >= 0xafe && pc <= 0xc06) return reflect;
    if (pc == 0xe84) return random_byte;
    return NULL;
}
