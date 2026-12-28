/* Shared cartridge fill, copy and overlapping move routines. These
 * operate on bus addresses, one transfer per unrolled block. Keep the
 * guest counters and pointers live across scanline interrupts. */
#include "unit_internal.h"

static void write_byte(uint8_t value) {
    m68k_write8(CPU.a[1]++, value);
    flags_logic8(value);
}

static void write_long(uint32_t value) {
    m68k_write32(CPU.a[1], value);
    CPU.a[1] += 4;
    flags_logic32(value);
}

static void copy_byte(void) {
    write_byte(m68k_read8(CPU.a[2]++));
}

static uint32_t transfer_table(uint32_t table) {
    CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
    move_word(0, m68k_read16(table + CPU.d[0]));
    return resume(40, table + sx16(CPU.d[0]));
}

/* DBRA decrements only the low word without changing the flags.
 * When it wraps, subtract one from the high word before deciding
 * whether the entire count has run out. */
static uint32_t count_low(unsigned reg, uint32_t again) {
    uint16_t left = CPU.d[reg] - 1;
    word(reg, left);
    return resume(10, left == 0xffff ? m68k_cur_block + 4 : again);
}

static uint32_t count_high(unsigned reg, uint32_t again) {
    CPU.d[reg] = sub32(CPU.d[reg], 0x10000);
    cmp32(CPU.d[reg], UINT32_MAX);
    return resume(56, CPU.z ? m68k_cur_block + 14 : again);
}

/* Split off the partial group of up to seven longwords. The low
 * byte mask and two EXT instructions set NZVC but leave X from ASR. */
static uint32_t long_count(unsigned bytes, unsigned groups, uint32_t tail) {
    uint32_t longs = CPU.d[bytes] >> 2;
    CPU.d[groups] = asr32(longs, 3);
    result(longs & 7);
    return resume(70, CPU.n ? tail : m68k_cur_block + 18);
}

static uint32_t tail_count(unsigned reg, uint32_t last) {
    byte(reg, CPU.d[reg] & 3);
    byte(0, CPU.d[reg]);
    cmp8(CPU.d[0], 1);
    return resume(38, CPU.z ? last : m68k_cur_block + 12);
}

/* $049CD4. Align the destination, fill using the repeated low byte of
 * the second argument and finish with zero to three individual bytes. */
static uint32_t fill(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x49cd4:
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[6] + 8);
        CPU.d[1] = m68k_read32(CPU.a[6] + 12);
        CPU.d[2] = m68k_read32(CPU.a[6] + 16);
        CPU.a[1] = CPU.a[2];
        CPU.d[0] = 3;
        cmp32(CPU.d[2], 3);
        return resume(132, cond_ls() ? 0x49d82 : 0x49cf4);
    case 0x49cf4:
        CPU.d[4] = (CPU.d[1] & 255) << 8;
        CPU.d[3] = (CPU.d[1] & 255) * 0x01010101u;
        CPU.x = 0;  /* adding 0xBBBB0000 and 0x0000BBBB cannot carry */
        CPU.d[0] = CPU.a[1] & 0xffffff03u;
        cmp8(CPU.d[0], 1);
        return resume(98, CPU.z ? 0x49d20 : 0x49d12);
    case 0x49d12:
        cmp8(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x49d24 : 0x49d18);
    case 0x49d18:
        cmp8(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x49d28 : 0x49d1e);
    case 0x49d1e:
        return resume(10, 0x49d2c);
    case 0x49d20: case 0x49d24: case 0x49d28:
        write_byte(CPU.d[1]);
        CPU.d[2] = sub32(CPU.d[2], 1);
        return resume(24, pc + 4);
    case 0x49d2c:
        return long_count(2, 4, 0x49d82);
    case 0x49d3e:
        cmp32(CPU.d[0], 7);
        return resume(32, cond_gt() ? 0x49d82 : 0x49d46);
    case 0x49d46:
        return transfer_table(0x49d50);
    case 0x49d60: case 0x49d62: case 0x49d64: case 0x49d66:
    case 0x49d68: case 0x49d6a: case 0x49d6c: case 0x49d6e:
        write_long(CPU.d[3]);
        return resume(12, pc + 2);
    case 0x49d70: return count_low(4, 0x49d60);
    case 0x49d74: return count_high(4, 0x49d60);
    case 0x49d82: return tail_count(2, 0x49da0);
    case 0x49d8e:
        cmp8(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x49d9e : 0x49d94);
    case 0x49d94:
        cmp8(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x49d9c : 0x49d9a);
    case 0x49d9a:
        return resume(10, 0x49da2);
    case 0x49d9c: case 0x49d9e: case 0x49da0:
        write_byte(CPU.d[1]);
        return resume(8, pc + 2);
    case 0x49da2:
        CPU.a[0] = CPU.a[2];
        CPU.a[7] = CPU.a[6] - 12;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[6] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* $049DB0. Always copy forward. Opposite parity prevents aligning
 * the two addresses together, so use the byte loop for that case. */
static uint32_t forward_copy(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x49db0:
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        save(CPU.a[3]);
        save(CPU.a[2]);
        CPU.a[7] -= 4;
        CPU.a[3] = m68k_read32(CPU.a[6] + 8);
        CPU.d[1] = m68k_read32(CPU.a[6] + 16);
        CPU.a[2] = m68k_read32(CPU.a[6] + 12);
        CPU.a[1] = CPU.a[3];
        flags_logic32(CPU.d[1]);
        return resume(110, CPU.n ? 0x49dca : 0x49dcc);
    case 0x49dca:
        CPU.d[1] = 0;
        flags_logic32(0);
        return resume(8, 0x49dcc);
    case 0x49dcc:
        word(0, sub16(CPU.a[1], CPU.a[2]));
        CPU.z = !(CPU.d[0] & 1);
        return resume(26, CPU.z ? 0x49dd8 : 0x49e7e);
    case 0x49dd8:
        CPU.d[0] = 4;
        cmp32(CPU.d[1], 4);
        return resume(24, cond_cs() ? 0x49e7e : 0x49de0);
    case 0x49de0:
        CPU.d[0] = CPU.a[1] & 0xffffff03u;
        cmp8(CPU.d[0], 1);
        return resume(38, CPU.z ? 0x49dfa : 0x49dec);
    case 0x49dec:
        cmp8(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x49dfe : 0x49df2);
    case 0x49df2:
        cmp8(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x49e02 : 0x49df8);
    case 0x49df8:
        return resume(10, 0x49e06);
    case 0x49dfa: case 0x49dfe: case 0x49e02:
        copy_byte();
        CPU.d[1] = sub32(CPU.d[1], 1);
        return resume(28, pc + 4);
    case 0x49e06:
        return long_count(1, 2, 0x49e5c);
    case 0x49e18: case 0x49e8e:
        cmp32(CPU.d[0], 7);
        return resume(32, cond_gt() ? (pc == 0x49e18 ? 0x49e5c : 0x49ed2) : pc + 8);
    case 0x49e20: return transfer_table(0x49e2a);
    case 0x49e96: return transfer_table(0x49ea0);
    case 0x49e3a: case 0x49e3c: case 0x49e3e: case 0x49e40:
    case 0x49e42: case 0x49e44: case 0x49e46: case 0x49e48:
        write_long(m68k_read32(CPU.a[2]));
        CPU.a[2] += 4;
        return resume(20, pc + 2);
    case 0x49e4a: return count_low(2, 0x49e3a);
    case 0x49e4e: return count_high(2, 0x49e3a);
    case 0x49e5c: return tail_count(1, 0x49e7a);
    case 0x49e68:
        cmp8(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x49e78 : 0x49e6e);
    case 0x49e6e:
        cmp8(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x49e76 : 0x49e74);
    case 0x49e74:
        return resume(10, 0x49ed2);
    case 0x49e76: case 0x49e78: case 0x49e7a:
    case 0x49eb0: case 0x49eb2: case 0x49eb4: case 0x49eb6:
    case 0x49eb8: case 0x49eba: case 0x49ebc: case 0x49ebe:
        copy_byte();
        return pc == 0x49e7a ? resume(22, 0x49ed2) : resume(12, pc + 2);
    case 0x49e7e:
        CPU.d[2] = lsr32(CPU.d[1], 3);
        byte(1, CPU.d[1] & 7);
        result((uint8_t)CPU.d[1]);
        return resume(54, CPU.n ? 0x49ed2 : 0x49e8e);
    case 0x49ec0: return count_low(2, 0x49eb0);
    case 0x49ec4: return count_high(2, 0x49eb0);
    case 0x49ed2:
        CPU.a[0] = CPU.a[3];
        CPU.a[7] = CPU.a[6] - 8;
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[6] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* $049EE0. Overlap-safe move. Copy backwards for source <= destination,
 * including identical addresses. The saved registers live in D1/D2. */
static uint32_t move_bytes(void) {
    switch (m68k_cur_block) {
    case 0x49ee0:
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        CPU.a[7] -= 4;
        CPU.d[2] = CPU.a[2];
        CPU.d[1] = CPU.a[3];
        CPU.a[3] = m68k_read32(CPU.a[6] + 8);
        CPU.d[0] = m68k_read32(CPU.a[6] + 16);
        CPU.a[1] = CPU.a[3];
        CPU.a[2] = m68k_read32(CPU.a[6] + 12);
        cmp32(CPU.a[2], CPU.a[1]);
        return resume(96, cond_ls() ? 0x49f12 : 0x49efa);
    case 0x49efa:
        return resume(10, 0x49efe);
    case 0x49efc:
        copy_byte();
        return resume(12, 0x49efe);
    case 0x49efe: return count_low(0, 0x49efc);
    case 0x49f02: return count_high(0, 0x49efc);
    case 0x49f10:
        return resume(10, 0x49f2c);
    case 0x49f12:
        CPU.a[2] += CPU.d[0];
        CPU.a[1] += CPU.d[0];
        return resume(26, 0x49f1a);
    case 0x49f18: {
        uint8_t value = m68k_read8(--CPU.a[2]);
        m68k_write8(--CPU.a[1], value);
        flags_logic8(value);
        return resume(16, 0x49f1a);
    }
    case 0x49f1a: return count_low(0, 0x49f18);
    case 0x49f1e: return count_high(0, 0x49f18);
    case 0x49f2c:
        CPU.a[0] = CPU.a[3];
        CPU.a[3] = CPU.d[1];
        CPU.a[2] = CPU.d[2];
        CPU.a[7] = CPU.a[6];
        CPU.a[6] = restore();
        return return_to_caller(40);
    default: abort();
    }
}

native_fn memory_lookup(uint32_t pc) {
    if (pc >= 0x49cd4 && pc <= 0x49da2) return fill;
    if (pc >= 0x49db0 && pc <= 0x49ed2) return forward_copy;
    if (pc >= 0x49ee0 && pc <= 0x49f2c) return move_bytes;
    return NULL;
}
