/* Static map helpers. The first routine checks every possible origin
 * against the type's footprint. Classes 0 and 1 bypass the search. */
#include "unit_internal.h"

static uint32_t footprint(void) {
    switch (m68k_cur_block) {
    case 0xf05a:
        save_regs(3, 7, 2, 4);
        word(3, m68k_read16(CPU.a[7] + 36));
        word(4, m68k_read16(CPU.a[7] + 38));
        CPU.a[3] = m68k_read32(0x6b94c + sx16(CPU.d[3] << 2));
        CPU.a[1] = 0x6b826;
        word(0, m68k_read16(CPU.a[3] + 60));
        word(0, add16(CPU.d[0], CPU.d[0]));
        word(5, m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        flags_logic16(CPU.d[3]);
        return resume(220, CPU.z ? 0xf0f4 : 0xf088);
    case 0xf088:
        cmp16(CPU.d[3], 1);
        return resume(22, CPU.z ? 0xf0f4 : 0xf08e);
    case 0xf08e:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0xf090);
    case 0xf090:
        CPU.a[4] = 1;
        word(2, 2*m68k_read16(CPU.a[3] + 60));
        word(0, add16(CPU.d[2] << 3, CPU.d[2]));
        CPU.a[2] = 0x6b738 + sx16(CPU.d[0]);
        CPU.d[6] = 0;
        flags_logic32(0);
        return resume(92, 0xf0de);
    case 0xf0ac:
        word(7, add16(CPU.d[3], m68k_read16(CPU.a[2])));
        CPU.a[2] += 2;
        push_word(CPU.d[7]);
        return call(50, 0x57e6, 0xf0b8);
    case 0xf0b8:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], 10);
        return resume(38, CPU.z ? 0xf0c0 : 0xf0d8);
    case 0xf0c0:
        CPU.d[7] = lsl32(sx16(CPU.d[7]), 2);
        CPU.a[1] = m68k_read32(0x4aa1c);
        word(0, m68k_read8(CPU.a[1] + CPU.d[7] + 2) & 7);
        cmp16(CPU.d[0], CPU.d[4]);
        return resume(84, CPU.z ? 0xf0dc : 0xf0d8);
    case 0xf0d8:
        CPU.a[4] = 0;
        return resume(18, 0xf0e2);
    case 0xf0dc:
        word(6, add16(CPU.d[6], 1));
        return resume(8, 0xf0de);
    case 0xf0de:
        cmp16(CPU.d[6], CPU.d[5]);
        return resume(14, cond_lt() ? 0xf0ac : 0xf0e2);
    case 0xf0e2:
        move_word(0, CPU.a[4]);
        return resume(14, CPU.z ? 0xf0e8 : 0xf0e6);
    case 0xf0e6: return resume(10, 0xf0f4);
    case 0xf0e8:
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 4096);
        return resume(30, cond_lt() ? 0xf090 : 0xf0f0);
    case 0xf0f0: case 0xf0f4:
        result(m68k_cur_block == 0xf0f4);
        return resume(CPU.d[0] ? 8 : 18, 0xf0f6);
    case 0xf0f6:
        restore_regs(3, 7, 2, 4);
        return return_to_caller(92);
    default: abort();
    }
}

/* A second visit changes an 8 to a 9 and recurses once. A 9 examines
 * the nine linear neighbours, including itself. The bounds check is on
 * the packed cell index, so a row edge can reach the adjacent row. */
static uint32_t spread(void) {
    switch (m68k_cur_block) {
    case 0x16a68:
        save_regs(3, 6, 2, 4);
        word(1, m68k_read16(CPU.a[7] + 32));
        CPU.d[3] = lsl32(sx16(CPU.d[1]), 2);
        CPU.a[0] = m68k_read32(0x4aa1c);
        word(3, m68k_read16(CPU.a[0] + CPU.d[3]));
        word(0, CPU.d[3]);
        cmp16(CPU.d[0], 8);
        return resume(164, CPU.z ? 0x16a92 : 0x16a88);
    case 0x16a88:
        cmp16(CPU.d[0], 9);
        return resume(22, CPU.z ? 0x16ab0 : 0x16a8e);
    case 0x16a8e: return resume(10, 0x16b4a);
    case 0x16a92:
        CPU.d[0] = lsl32(sx16(CPU.d[1]), 2);
        CPU.a[0] = m68k_read32(0x4aa1c);
        m68k_write16(CPU.a[0] + CPU.d[0], 9);
        push_word(CPU.d[1]);
        return call(96, 0x16a68, 0x16aaa);
    case 0x16aaa:
        CPU.a[7] += 2;
        return resume(26, 0x16b6e);
    case 0x16ab0:
        CPU.d[6] = UINT32_MAX;
        flags_logic32(CPU.d[6]);
        return resume(8, 0x16ab2);
    case 0x16ab2:
        CPU.d[5] = UINT32_MAX;
        CPU.a[3] = asr16(CPU.d[1] & 0xfc0, 6);
        move_word(0, CPU.d[1] & 63);
        CPU.a[4] = CPU.d[0] & 63;
        CPU.a[2] = 0x6ccaa;
        return resume(82, 0x16acc);
    case 0x16acc:
        word(2, sx8(CPU.a[4]) + CPU.d[5]);
        word(0, add16((CPU.a[3] + CPU.d[6]) << 6, CPU.d[2]));
        move_word(3, CPU.d[0]);
        return resume(52, CPU.n ? 0x16b36 : 0x16ade);
    case 0x16ade:
        cmp16(CPU.d[3], 4096);
        return resume(22, cond_ge() ? 0x16b36 : 0x16ae4);
    case 0x16ae4:
        CPU.d[0] = sx16(CPU.d[3]) << 2;
        CPU.a[1] = m68k_read32(0x4aa1c);
        word(2, m68k_read16(CPU.a[1] + CPU.d[0]) << 2);
        word(0, sub16(CPU.d[2] << 3, CPU.d[2]));
        move_word(4, m68k_read16(CPU.a[2] + 18 + sx16(CPU.d[0])));
        return resume(118, CPU.z ? 0x16b02 : 0x16b16);
    case 0x16b02:
        CPU.d[0] = lsl32(sx16(CPU.d[1]), 2);
        CPU.a[1] = m68k_read32(0x4aa1c);
        m68k_write16(CPU.a[1] + CPU.d[0], 8);
        flags_logic16(8);
        return resume(72, 0x16b36);
    case 0x16b16:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] = m68k_read32(0x4aa1c);
        word(0, m68k_read16(CPU.a[1] + CPU.d[0]));
        cmp16(CPU.d[0], 9);
        return resume(80, CPU.z ? 0x16b36 : 0x16b2c);
    case 0x16b2c:
        CPU.d[3] = lsl32(sx16(CPU.d[3]), 2);
        m68k_write16(CPU.a[1] + CPU.d[3], 8);
        flags_logic16(8);
        return resume(38, 0x16b36);
    case 0x16b36:
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], 1);
        return resume(30, cond_le() ? 0x16acc : 0x16b3e);
    case 0x16b3e:
        word(6, add16(CPU.d[6], 1));
        cmp16(CPU.d[6], 1);
        return resume(30, cond_gt() ? 0x16b6e : 0x16b46);
    case 0x16b46: return resume(10, 0x16ab2);
    case 0x16b4a:
        CPU.a[1] = 0x6ccbc;
        word(0, CPU.d[3] << 2);
        word(3, sub16(CPU.d[0] << 3, CPU.d[0]));
        flags_logic16(m68k_read16(CPU.a[1] + sx16(CPU.d[3])));
        return resume(80, CPU.z ? 0x16b6e : 0x16b5e);
    case 0x16b5e:
        CPU.d[1] = lsl32(sx16(CPU.d[1]), 2);
        CPU.a[1] = m68k_read32(0x4aa1c);
        m68k_write16(CPU.a[1] + CPU.d[1], 8);
        flags_logic16(8);
        return resume(58, 0x16b6e);
    case 0x16b6e:
        restore_regs(3, 6, 2, 4);
        return return_to_caller(84);
    case 0x16b74:
        word(1, m68k_read16(CPU.a[7] + 4) & 63);
        word(0, add16(m68k_read16(CPU.a[7] + 6) << 6, CPU.d[1]));
        return return_to_caller(70);
    default: abort();
    }
}

native_fn map_legacy_lookup(uint32_t pc) {
    if (pc >= 0xf05a && pc <= 0xf0f6) return footprint;
    if (pc >= 0x16a68 && pc <= 0x16b74) return spread;
    return NULL;
}
