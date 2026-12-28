/* Video routines recovered from the code preceding known continuations. */
#include "unit_internal.h"

static uint32_t finish_transfer(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1ffe8: case 0x20024:
        save_regs(0, 7, 0, 6);
        word(7, m68k_read16(CPU.a[7] + 64));
        word(6, m68k_read16(CPU.a[7] + 66));
        word(6, add16(CPU.d[6], CPU.d[6]));
        CPU.a[0] = 0;
        CPU.a[1] = sx16(m68k_read16(pc == 0x1ffe8 ? 0xffe01e : 0xffe022));
        return resume(180, pc + 20);
    case 0x1fffc:
        move_word(0, 0x301);
        return resume(8, 0x20000);
    case 0x20000: case 0x20038:
        if (pc == 0x20038) word(0, 0x301);
        CPU.d[1] = (CPU.a[1] << 16) | (uint16_t)CPU.d[6];
        flags_logic16(CPU.d[1]);
        save_regs(0, 7, 0, 6);
        return pc == 0x20000 ? call(168, 0x38e, 0x2000e) : call(176, 0x38e, 0x2004a);
    case 0x2000e: case 0x2004a:
        restore_regs(0, 7, 0, 6);
        CPU.a[1] += 128;
        return resume(154, dbra_word(7) ? pc - 18 : pc + 12);
    case 0x200ae: case 0x200d2:
        save_regs(0, 7, 0, 6);
        word(0, 0x301);
        CPU.a[0] = 0;
        CPU.a[1] = m68k_read32(pc == 0x200ae ? 0xffe022 : 0xffe024);
        CPU.d[1] = (CPU.a[1] << 16) | 4096;
        flags_logic16(4096);
        return call(204, 0x38e, pc + 26);
    case 0x2001a: case 0x20056: case 0x200c8: case 0x200ec:
        return call(24, 0xfe4, pc + 4);
    case 0x2001e: case 0x2005a: case 0x200cc: case 0x200f0:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

static uint32_t view(void) {
    switch (m68k_cur_block) {
    case 0x4ef2:
        word(1, m68k_read16(CPU.a[7] + 4));
        word(0, sub16(CPU.d[1] & 63, 4));
        return resume(46, cond_ge() ? 0x4f02 : 0x4f00);
    case 0x4f00:
        result(0);
        return resume(8, 0x4f02);
    case 0x4f02:
        word(0, sub16(CPU.d[0] << 5, m68k_read16(0xffe3be)));
        word(1, sub16(CPU.d[1] & 0xfc0, 192));
        return resume(60, cond_ge() ? 0x4f14 : 0x4f12);
    case 0x4f12:
        CPU.d[1] = 0;
        flags_logic32(0);
        return resume(8, 0x4f14);
    case 0x4f14:
        CPU.cycles += 124;
        word(1, sub16((uint16_t)CPU.d[1] >> 1, m68k_read16(0xffe3c0)));
        mask_interrupts();
        m68k_write16(0xffbf38, CPU.d[0]);
        m68k_write16(0xffbf3a, CPU.d[1]);
        m68k_write16(0xffbf32, -1);
        restore_sr();
        return restore();

    case 0x4ff2:
        CPU.a[0] = 0xffbf12;
        CPU.a[1] = sx16(m68k_read16(0xffbf58));
        CPU.z = !(m68k_read8(CPU.a[1] + 7) & 128);
        return resume(62, CPU.z ? 0x5008 : 0x503e);
    case 0x5008:
        word(0, m68k_read16(0xffbf76));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0]));
        return resume(34, cond_ge() ? 0x503e : 0x5012);
    case 0x5012:
        word(0, add16(CPU.d[0], 63));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0]));
        return resume(30, cond_le() ? 0x503e : 0x501a);
    case 0x501a:
        word(1, m68k_read16(0xffbf78));
        cmp16(CPU.d[1], m68k_read16(CPU.a[0] + 2));
        return resume(38, cond_ge() ? 0x503e : 0x5026);
    case 0x5026:
        word(1, add16(CPU.d[1], 63));
        cmp16(CPU.d[1], m68k_read16(CPU.a[0] + 2));
        return resume(34, cond_le() ? 0x503e : 0x5030);
    case 0x5030:
        CPU.a[0] = sx16(m68k_read16(CPU.a[0] + 6));
        result(4);
        return call(44, 0x13b8, 0x503a);
    case 0x503e:
        CPU.a[0] = sx16(m68k_read16(CPU.a[0] + 6));
        return call(36, 0x13b0, 0x5046);
    case 0x503a: case 0x5046:
        result(m68k_cur_block == 0x503a);
        return return_to_caller(24);
    default: abort();
    }
}

/* The original routine emits the left halves of four rows, advances
 * the low address byte and sorts each pair before the right halves. */
static void emit(unsigned right) {
    for (unsigned row = 0; row < 4; ++row) {
        m68k_write32(CPU.a[5], CPU.d[2 + row]);
        uint32_t tiles = m68k_read32(CPU.a[0] + row*8 + right*4);
        m68k_write32(CPU.a[6], tiles);
        flags_logic32(tiles);
    }
}

static uint32_t command(uint32_t shifted) {
    uint16_t low = ((uint16_t)shifted >> 2) | CPU.d[1];
    return ((uint32_t)low << 16) | (shifted >> 16);
}

static void shift_commands(bool back) {
    for (unsigned i = 2; i <= 5; ++i) {
        CPU.d[i] = swap32(CPU.d[i]);
        byte(i, back ? sub8(CPU.d[i], 4) : add8(CPU.d[i], 4));
        CPU.d[i] = swap32(CPU.d[i]);
    }
    cmp32(CPU.d[2], CPU.d[3]);
}

static void advance_commands(void) {
    shift_commands(false);
}

/* Two 16 by 8 passes use different halves of the map word. Row
 * increments wrap within a plane, while column increments wrap
 * within the low byte of the VDP address. */
static uint32_t redraw(void) {
    uint32_t pc = m68k_cur_block;
    bool lower = pc >= 0x5c8c;
    uint32_t offset = lower ? 0x140 : 0;
    switch (pc) {
    case 0x5b54: case 0x5c8c: {
        save_regs(2, 7, 2, 6);
        CPU.a[3] = 0x4ade8;
        CPU.a[4] = MAP_CELLS;
        CPU.a[5] = 0xc00004;
        CPU.a[6] = 0xc00000;
        uint16_t y = m68k_read16(0xffe3c0) << 3;
        unsigned x = (m68k_read16(0xffe3be) & (lower ? 0x3f0 : 0x1f0)) >> 3;
        CPU.d[6] = (uint16_t)(y + x);
        uint32_t base = lower ? 2u * y : y;
        uint16_t start = (base & 0xf00) + (lower ? 2*(x & 63) : x) +
                         m68k_read16(lower ? 0xffe024 : 0xffe022);
        CPU.d[1] = 0x4000;
        for (unsigned i = 0; i < 4; ++i) {
            uint32_t addr = (base & 0xffff0000) | (uint16_t)(start + 128*i);
            CPU.d[2+i] = command(addr << 2);
        }
        CPU.x = 0;
        flags_logic32(CPU.d[5]);
        CPU.a[2] = 7;
        return resume(lower ? 536 : 512, offset + 0x5bcc);
    }
    case 0x5bcc: case 0x5d0c:
        CPU.d[7] = 15;
        flags_logic32(15);
        return resume(8, pc + 2);
    case 0x5bce: case 0x5d0e: {
        CPU.cycles += 292;
        uint32_t cell = CPU.a[4] + sx16(CPU.d[6]);
        CPU.d[0] = lower ? (m68k_read16(cell) & 511) << 5 : (m68k_read8(cell) & 254) << 4;
        CPU.a[1] = CPU.a[3];
        CPU.a[0] = CPU.d[0] + CPU.a[1];
        emit(0);
        advance_commands();
        return offset + (cond_lt() ? 0x5c16 : 0x5c14);
    }
    case 0x5c1c: case 0x5d5c:
        CPU.cycles += 224;
        emit(1);
        advance_commands();
        return offset + (cond_lt() ? 0x5c52 : 0x5c50);
    case 0x5c14: case 0x5c1a: case 0x5c50: case 0x5c56:
    case 0x5d54: case 0x5d5a: case 0x5d90: case 0x5d96: {
        unsigned i = pc == offset + 0x5c14 || pc == offset + 0x5c50 ? 2 : 4;
        uint32_t tmp = CPU.d[i];
        CPU.d[i] = CPU.d[i+1];
        CPU.d[i+1] = tmp;
        return resume(6, pc + 2);
    }
    case 0x5c16: case 0x5c52: case 0x5d56: case 0x5d92:
        cmp32(CPU.d[4], CPU.d[5]);
        return resume(16, pc + (cond_lt() ? 6 : 4));
    case 0x5c58: case 0x5d98:
        byte(6, add8(CPU.d[6], 4));
        return resume(18, dbra_word(7) ? offset + 0x5bce : pc + 6);
    case 0x5c5e: case 0x5d9e:
        CPU.d[0] = 0x2000000;
        CPU.d[1] = lower ? 0xcfffffff : 0xefffffff;
        for (unsigned i = 2; i <= 5; ++i)
            CPU.d[i] = (CPU.d[i] + CPU.d[0]) & CPU.d[1];
        word(6, add16(CPU.d[6], 192));
        CPU.a[2]--;
        move_word(0, CPU.a[2]);
        return resume(122, cond_ge() ? offset + 0x5bcc : pc + 40);
    case 0x5c86: case 0x5dc6:
        restore_regs(2, 7, 2, 6);
        return return_to_caller(116);
    default: abort();
    }
}

static uint32_t rows(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    /* Both low-five-bit tests follow an alignment mask in the ROM.
     * Keep the flags and early returns even though the masks imply Z. */
    case 0x7c88:
        CPU.d[4] = m68k_read16(CPU.a[2] + 2) & 0xffe0;
        move_word(0, CPU.d[4] & 31);
        return resume(58, CPU.z ? 0x7c9c : 0x7e1c);
    case 0x7c9c:
        word(4, ((CPU.d[4] - 20) & 0xffe0) << 3);
        CPU.d[6] = CPU.d[4];
        CPU.d[4] = add32(CPU.d[4], CPU.d[4]);
        word(4, CPU.d[4] & 0xf00);
        word(1, m68k_read16(CPU.a[2]) & 0xffe0);
        move_word(0, CPU.d[1] & 31);
        return resume(108, CPU.z ? 0x7cbe : 0x7e1c);
    case 0x7cbe: {
        uint16_t column = ((CPU.d[1] - 20) & 0xffe0) >> 3;
        word(6, CPU.d[6] + column);
        word(4, CPU.d[4] + 2 * (column & 62));
        save(CPU.d[4]);
        word(4, CPU.d[4] + m68k_read16(0xffe024));
        uint32_t base = CPU.d[4];
        word(1, 0x4000);
        for (unsigned i = 0; i < 4; ++i) {
            uint32_t addr = (base & 0xffff0000) | (uint16_t)(base + 128*i);
            CPU.d[2+i] = i < 2 ? command(addr << 2) : addr;
        }
        CPU.d[4] = lsl32(CPU.d[4], 2);
        return resume(236, 0x7d00);
    }
    case 0x7d00: case 0x7d66:
        CPU.cycles += pc == 0x7d00 ? 382 : 650;
        if (pc == 0x7d00) {
            CPU.d[4] = command(CPU.d[4]);
            CPU.d[5] = command(CPU.d[5] << 2);
            CPU.a[3] = 0x4ade8;
            CPU.a[4] = MAP_CELLS + CPU.d[6];
            CPU.d[0] = (m68k_read16(CPU.a[4]) & 511) << 5;
        } else {
            emit(1);
            uint32_t base = restore();
            base = (base & 0xffff0000) | (uint16_t)(base + m68k_read16(0xffe022));
            word(1, 0x4000);
            for (unsigned i = 0; i < 4; ++i) {
                uint32_t addr = (base & 0xffff0000) | (uint16_t)(base + 128*i);
                CPU.d[2+i] = command(addr << 2);
            }
            CPU.d[0] = (m68k_read8(CPU.a[4]) & 254) << 4;
        }
        CPU.a[1] = CPU.a[3];
        CPU.a[0] = CPU.d[0] + CPU.a[1];
        emit(0);
        advance_commands();
        if (pc == 0x7d00) return cond_lt() ? 0x7d60 : 0x7d5e;
        return cond_lt() ? 0x7dfe : 0x7dfc;
    case 0x7d5e: case 0x7d64: case 0x7dfc: case 0x7e02: {
        unsigned i = pc == 0x7d5e || pc == 0x7dfc ? 2 : 4;
        uint32_t tmp = CPU.d[i];
        CPU.d[i] = CPU.d[i+1];
        CPU.d[i+1] = tmp;
        return resume(6, pc + 2);
    }
    case 0x7d60: case 0x7dfe:
        cmp32(CPU.d[4], CPU.d[5]);
        return resume(16, pc + (cond_lt() ? 6 : 4));
    case 0x7e04:
        CPU.cycles += 144;
        emit(1);
        return 0x7e1c;
    case 0x7e1c: return return_to_caller(16);
    default: abort();
    }
}

/* A second scroll implementation draws just the entering edge when
 * the old coordinate is on a 32-pixel boundary. A horizontal move
 * visits eight cells down a column, a vertical move eleven across. */
static void edge_commands(uint32_t offset, uint32_t plane, bool vertical) {
    uint16_t base = offset + m68k_read16(plane);
    word(1, 0x4000);
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t addr = (offset & 0xffff0000) | (uint16_t)(base + 128*i);
        CPU.d[2+i] = command(addr << 2);
    }
    CPU.x = 0;  /* last LSR.W shifts out two zeroes */
    CPU.d[6] = vertical ? 10 : 7;
    flags_logic32(CPU.d[6]);
}

static uint32_t edge_pass(uint32_t pc, bool vertical, bool upper) {
    uint32_t start = vertical ? (upper ? 0x7bec : 0x7b20) : (upper ? 0x73a8 : 0x72be);
    switch (pc - start) {
    case 0:
        CPU.cycles += 274;
        CPU.d[0] = upper ? (m68k_read8(CPU.a[4]) & 254) << 4 :
                           (m68k_read16(CPU.a[4]) & 511) << 5;
        CPU.a[1] = CPU.a[3];
        CPU.a[0] = CPU.d[0] + CPU.a[1];
        emit(0);
        advance_commands();
        return start + (cond_lt() ? 0x44 : 0x42);
    case 0x4a:
        CPU.cycles += 224;
        emit(1);
        shift_commands(!vertical);
        return start + (cond_lt() ? 0x80 : 0x7e);
    case 0x42: case 0x48: case 0x7e: case 0x84: {
        unsigned i = pc == start + 0x42 || pc == start + 0x7e ? 2 : 4;
        uint32_t tmp = CPU.d[i];
        CPU.d[i] = CPU.d[i+1];
        CPU.d[i+1] = tmp;
        return resume(6, pc + 2);
    }
    case 0x44: case 0x80:
        cmp32(CPU.d[4], CPU.d[5]);
        return resume(16, pc + (cond_lt() ? 6 : 4));
    case 0x86:
        if (vertical) {
            CPU.a[4] += 4;
            return resume(26, dbra_word(6) ? start : pc + 6);
        }
        CPU.d[0] = 0x2000000;
        CPU.d[1] = upper ? 0xefffffff : 0xcfffffff;
        for (unsigned i = 2; i <= 5; ++i)
            CPU.d[i] = add32(CPU.d[i], CPU.d[0]) & CPU.d[1];
        flags_logic32(CPU.d[5]);
        CPU.a[4] += 256;
        return resume(114, dbra_word(6) ? start : pc + 36);
    default: abort();
    }
}

static uint32_t edge_scroll(void) {
    uint32_t pc = m68k_cur_block;
    bool vertical = pc >= 0x7a78;
    uint32_t axis = CPU.a[2] + (vertical ? 2 : 0);
    uint32_t limits = CPU.a[2] + (vertical ? 16 : 20);
    switch (pc) {
    case 0x7a2a:
        CPU.a[2] = sx16(0xe3ec);
        m68k_write16(CPU.a[2]+220, CPU.d[0]);
        m68k_write16(CPU.a[2]+222, CPU.d[1]);
        m68k_write32(CPU.a[2]+224, m68k_read32(CPU.a[2]));
        move_word(0, m68k_read16(CPU.a[2]+222));
        return resume(82, CPU.z ? 0x7a40 : 0x7a3e);
    case 0x7a3e: return call(18, 0x7a78, 0x7a40);
    case 0x7a40:
        move_word(0, m68k_read16(CPU.a[2]+220));
        return resume(22, CPU.z ? 0x7a68 : 0x7a46);
    case 0x7a46: return call(18, 0x721c, 0x7a4a);
    case 0x7a4a: return resume(10, 0x7a68);
    case 0x7a4c:
        push_word(CPU.d[0]);
        move_word(0, m68k_read16(CPU.a[2]+220));
        return resume(32, CPU.z ? 0x7a58 : 0x7a54);
    case 0x7a54: return call(18, 0x721c, 0x7a58);
    case 0x7a58:
        move_word(0, m68k_read16(CPU.a[2]+222));
        return resume(22, CPU.z ? 0x7a60 : 0x7a5e);
    case 0x7a5e: return call(18, 0x7a78, 0x7a60);
    case 0x7a60:
        flags_logic16(m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        return resume(18, cond_ge() ? 0x7a68 : 0x7a64);
    case 0x7a64: return call(18, 0x7c88, 0x7a68);
    case 0x7a68: {
        m68k_write32(CPU.a[2], m68k_read32(CPU.a[2]+224));
        uint32_t xy = m68k_read32(0xffe3ec);
        m68k_write32(0xffe3be, xy);
        flags_logic32(xy);
        return return_to_caller(68);
    }
    case 0x721c: case 0x7a78:
        word(7, add16(CPU.d[0], m68k_read16(axis)));
        cmp16(CPU.d[7], m68k_read16(limits));
        if (vertical) return resume(38, cond_lt() ? 0x7c86 : 0x7a86);
        return resume(34, cond_lt() ? 0x7466 : 0x7228);
    case 0x7228: case 0x7a86:
        cmp16(CPU.d[7], m68k_read16(limits+2));
        return resume(22, cond_gt() ? (vertical ? 0x7c86 : 0x7466) : pc+8);
    case 0x7230: case 0x7a8e:
        move_word(1, m68k_read16(axis) & 31);
        if (vertical) return resume(34, CPU.z ? 0x7a9a : 0x7c78);
        return resume(30, CPU.z ? 0x723a : 0x7452);
    case 0x723a: case 0x7a9a: {
        unsigned side = (int8_t)CPU.d[0] < 0 ? 0 : 2;
        uint16_t delta = m68k_read16((vertical ? 0x7a74 : 0x7218) + side);
        uint16_t x = m68k_read16(CPU.a[2]) & 0xffe0;
        uint16_t y = m68k_read16(CPU.a[2]+2) & 0xffe0;
        word(0, vertical ? y : x);
        if (vertical) {
            CPU.d[1] = 0;
            y += delta;
        } else x += delta;
        uint16_t row = y << 3, column = x >> 3;
        uint32_t base = ((2u * row) & 0x10f00) + 2 * (column & (vertical ? 63 : 62));
        save(base);
        CPU.a[3] = 0x4ade8;
        CPU.a[4] = MAP_CELLS + (uint16_t)(row + column);
        save(CPU.a[4]);
        edge_commands(base, 0xffe024, vertical);
        return vertical ? resume(486, 0x7b20) : resume(478, 0x72be);
    }
    case 0x7368: case 0x7bac:
        CPU.a[4] = restore();
        edge_commands(restore(), 0xffe022, vertical);
        return resume(252, pc + 64);
    case 0x7452: case 0x7c78: {
        m68k_write16(axis + 224, CPU.d[7]);
        uint16_t value = CPU.d[7];
        if (!vertical) {
            value = sub16(1024, value);
            word(1, value);
        }
        result((uint32_t)value * 0x10001);
        m68k_write32(vertical ? 0xffe3ba : 0xffe3b6, CPU.d[0]);
        return resume(vertical ? 40 : 52, vertical ? 0x7c86 : 0x7466);
    }
    case 0x7466: case 0x7c86: return return_to_caller(16);
    default: return edge_pass(pc, vertical, pc >= (vertical ? 0x7bec : 0x73a8));
    }
}

native_fn video_fragments_lookup(uint32_t pc) {
    if ((pc >= 0x721c && pc <= 0x7466) || (pc >= 0x7a2a && pc <= 0x7c86)) return edge_scroll;
    if (pc >= 0x5b54 && pc <= 0x5dc6) return redraw;
    if ((pc >= 0x1ffe8 && pc <= 0x2005a) || (pc >= 0x200ae && pc <= 0x200f0)) return finish_transfer;
    if ((pc >= 0x4ef2 && pc <= 0x4f14) || (pc >= 0x4ff2 && pc <= 0x5046)) return view;
    if (pc >= 0x7c88 && pc <= 0x7e1c) return rows;
    return NULL;
}
