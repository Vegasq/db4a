/* Directory at $052C2C. The two name searches return different
 * results. $46A4 yields the data pointer in A0 and D0, while $4A30
 * yields a one-based file number, with zero for a missing name. */
#include "unit_internal.h"

enum { DIRECTORY = 0x52c2c, NAME = 0xffc5b0, TEXT = 0x54455854,
       ORDR = 0x4f524452, DATA = 0x44415441 };

static uint32_t directory(void) {
    uint32_t pc = m68k_cur_block;
    bool by_name = pc < 0x4a30;
    switch (pc) {
    case 0x16078:
        push_long(m68k_read32(CPU.a[7] + 4));
        return call(54, 0x4a30, 0x16082);
    case 0x16082:
        CPU.a[7] += 4;
        return return_to_caller(32);
    case 0x46a4: case 0x4a30:
        save(CPU.a[3]);
        save(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        CPU.a[3] = DIRECTORY;
        result(by_name ? 0 : 1);
        return resume(72, pc + 16);
    case 0x46b4: case 0x4a40:
        CPU.a[0] = CPU.a[2];
        CPU.d[1] = m68k_read32(CPU.a[3]);
        flags_logic32(CPU.d[1]);
        return resume(26, CPU.z ? (by_name ? 0x46d0 : 0x4a5a) : pc + 6);
    case 0x46ba: case 0x4a46:
        CPU.a[1] = CPU.d[1];
        return resume(4, pc + 2);
    case 0x46bc: case 0x4a48: {
        uint8_t input = m68k_read8(CPU.a[0]++);
        cmp8(m68k_read8(CPU.a[1]++), input);
        return resume(30, CPU.z ? pc + 4 : by_name ? 0x46cc : 0x4a54);
    }
    case 0x46c0: case 0x4a4c:
        flags_logic8(m68k_read8(CPU.a[0] - 1));
        return resume(22, CPU.z ? pc + 6 : pc - 4);
    case 0x46c6:
        result(m68k_read32(CPU.a[3] + 4));
        return resume(26, 0x46d0);
    case 0x4a52: return resume(10, 0x4a5c);
    case 0x46cc: case 0x4a54:
        CPU.a[3] += 8;
        if (by_name) return resume(26, 0x46b4);
        word(0, add16(CPU.d[0], 1));
        return resume(34, 0x4a40);
    case 0x4a5a:
        result(0);
        return resume(8, 0x4a5c);
    case 0x46d0: case 0x4a5c:
        if (by_name) CPU.a[0] = CPU.d[0];
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(by_name ? 48 : 44);
    default: abort();
    }
}

/* Both failed REA entries take an unpadded word index and long tag.
 * A0 skips the FORM header, then advances in even-sized steps. The
 * first negative tag terminates the walk regardless of FORM length. */
static uint32_t chunk(void) {
    uint32_t pc = m68k_cur_block;
    bool size = pc >= 0x4a6c;
    switch (pc) {
    case 0x46d8: case 0x4a6c:
        CPU.d[0] = sx16(m68k_read16(CPU.a[7] + 4));
        CPU.d[1] = m68k_read32(CPU.a[7] + 6);
        word(0, lsl16(CPU.d[0], 3));
        CPU.a[0] = m68k_read32(DIRECTORY - 4 + CPU.d[0]) + 12;
        return resume(106, pc + 28);
    case 0x46f4: case 0x4a88:
        CPU.a[1] = CPU.a[0];
        CPU.a[0] += 8;
        result(m68k_read32(CPU.a[1]));
        return resume(42, cond_lt() ? (size ? 0x4aae : 0x4712) : pc + 8);
    case 0x46fc: case 0x4a90:
        cmp32(CPU.d[1], CPU.d[0]);
        return resume(16, CPU.z ? (size ? 0x4aa2 : 0x470e) : pc + 4);
    case 0x4700: case 0x4a94: case 0x4aa2:
        CPU.d[0] = add32(m68k_read32(CPU.a[1] + 4), 1);
        move_word(0, CPU.d[0] & 0xfffe);
        if (pc == 0x4aa2) return return_to_caller(60);
        CPU.a[0] += CPU.d[0];
        return resume(62, size ? 0x4a88 : 0x46f4);
    case 0x470e:
        result(CPU.a[0]);
        return return_to_caller(20);
    case 0x4712:
        CPU.a[0] = CPU.d[0];
        return return_to_caller(20);
    case 0x4aae:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

static uint32_t script_name(void) {
    uint32_t fp = CPU.a[6];
    switch (m68k_cur_block) {
    case 0x16d30:
        fp = link_frame(4);
        push_long(m68k_read32(fp + 8));
        save(0x16d28);
        save(NAME);
        return call(126, 0x491c2, 0x16d48);
    case 0x16d48:
        CPU.a[7] += 12;
        push_long(m68k_read32(fp + 20));
        push_long(m68k_read32(fp + 16));
        push_long(m68k_read32(fp + 12));
        save(NAME);
        return call(150, 0x16d7e, 0x16d64);
    case 0x16d64: return leave_frame(28);
    case 0x16d68:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x16d7c : 0x16d70);
    case 0x16d70:
        result(0);
        m68k_write32(CPU.a[0], 0);
        m68k_write32(CPU.a[0] + 8, 0);
        m68k_write32(CPU.a[0] + 4, 0);
        return resume(52, 0x16d7c);
    case 0x16d7c: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t find_chunk(uint32_t tag, bool size, unsigned cycles, uint32_t back) {
    slot_long(tag);
    push_word(CPU.d[4]);
    return call(cycles, size ? 0x4a6c : 0x46d8, back);
}

/* $16D7E installs a script descriptor. TEXT is optional, ORDR and
 * DATA are mandatory. Only the three pointers are cleared on error.
 * The descriptor lengths are words but the returned total is bytes. */
static uint32_t load_script(void) {
    uint32_t pc = m68k_cur_block, desc = CPU.a[3];
    switch (pc) {
    case 0x16d7e:
        save(desc);
        save(CPU.a[2]);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CPU.a[7] + 32);
        CPU.a[3] = m68k_read32(CPU.a[7] + 36);
        result(CPU.a[3]);
        return resume(114, CPU.z ? 0x16d90 : 0x16d96);
    case 0x16d90: case 0x16d9a:
        result(0);
        return resume(18, 0x16e70);
    case 0x16d96:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x16d9a : 0x16da0);
    case 0x16da0: case 0x16e66:
        slot_long(desc);
        return call(36, 0x16d68, pc + 6);
    case 0x16da6:
        CPU.d[5] = 0;
        flags_logic32(m68k_read32(CPU.a[7] + 44));
        return resume(34, CPU.z ? 0x16db2 : 0x16dae);
    case 0x16dae: case 0x16db2:
        result(pc == 0x16dae ? CPU.d[5] : 1);
        return resume(pc == 0x16dae ? 14 : 8, 0x16db4);
    case 0x16db4:
        m68k_write16(desc + 20, CPU.d[0]);
        CPU.a[1] = m68k_read32(CPU.a[7] + 40);
        m68k_write32(desc + 16, CPU.a[1]);
        slot_long(CPU.a[2]);
        return call(84, 0x4a30, 0x16dc8);
    case 0x16dc8:
        flags_logic32(CPU.d[0]);
        return resume(14, CPU.z ? 0x16e6e : 0x16dce);
    case 0x16dce:
        slot_long(CPU.a[2]);
        return call(40, 0x16078, 0x16dd6);
    case 0x16dd6:
        word(4, CPU.d[0]);
        return find_chunk(TEXT, true, 62, 0x16de6);
    case 0x16de6:
        CPU.a[7] += 2;
        CPU.d[5] = add32(CPU.d[5], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(38, CPU.z ? 0x16e00 : 0x16dee);
    case 0x16dee: return find_chunk(TEXT, false, 58, 0x16dfc);
    case 0x16dfc:
        CPU.a[7] += 2;
        m68k_write32(desc, CPU.a[0]);
        flags_logic32(CPU.a[0]);
        return resume(28, 0x16e00);
    case 0x16e00: return find_chunk(ORDR, true, 58, 0x16e0e);
    case 0x16e0e: case 0x16e40:
        CPU.a[7] += 2;
        CPU.d[3] = CPU.d[0];
        CPU.d[5] = add32(CPU.d[5], CPU.d[3]);
        flags_logic32(CPU.d[3]);
        return resume(42, CPU.z ? 0x16e66 : pc + 10);
    case 0x16e18: return find_chunk(ORDR, false, 58, 0x16e26);
    case 0x16e26:
        CPU.a[7] += 2;
        m68k_write32(desc + 8, CPU.a[0]);
        CPU.d[3] = lsr32(CPU.d[3], 1);
        m68k_write16(desc + 12, CPU.d[3]);
        return find_chunk(DATA, true, 118, 0x16e40);
    case 0x16e4a: return find_chunk(DATA, false, 58, 0x16e58);
    case 0x16e58:
        CPU.a[7] += 2;
        m68k_write32(desc + 4, CPU.a[0]);
        CPU.d[3] = lsr32(CPU.d[3], 1);
        m68k_write16(desc + 14, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(70, 0x16e6e);
    case 0x16e6c:
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(8, 0x16e6e);
    case 0x16e6e:
        move_word(0, CPU.d[5]);
        return resume(4, 0x16e70);
    case 0x16e70:
        CPU.a[7] += 8;
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

native_fn resource_lookup(uint32_t pc) {
    if ((pc >= 0x46a4 && pc <= 0x46d0) || (pc >= 0x4a30 && pc <= 0x4a5c) ||
        pc == 0x16078 || pc == 0x16082) return directory;
    if ((pc >= 0x46d8 && pc <= 0x4712) || (pc >= 0x4a6c && pc <= 0x4aae)) return chunk;
    if (pc >= 0x16d30 && pc <= 0x16d7c) return script_name;
    if (pc >= 0x16d7e && pc <= 0x16e70) return load_script;
    return NULL;
}
