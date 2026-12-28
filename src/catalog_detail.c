/* The text panel consists of a 12-character label and three numbers
 * in eight-character fields. A3 points at the source name. D3..D5
 * hold price, power or damage, and strength, in that order. */
#include "unit_internal.h"

static void copy_chars(unsigned count) {
    for (unsigned i = 0; i < count; ++i) {
        uint8_t c = m68k_read8(CPU.a[0]++);
        m68k_write8(CPU.a[1]++, c);
        flags_logic8(c);
    }
}

static uint32_t label(void) {
    uint32_t pc = m68k_cur_block, frame = CPU.a[6];
    switch (pc) {
    case 0x276e8:
        frame = link_frame(60);
        CPU.a[7] = frame;
        save_regs(3, 6, 2, 4);
        CPU.a[7] = frame - 60;
        word(3, m68k_read16(frame + 8));
        CPU.a[0] = 0x276ba;
        CPU.a[1] = frame - 42;
        result(1);
        return resume(150, 0x27716);
    case 0x2793c:
        frame = link_frame(80);
        CPU.a[7] = frame;
        save_regs(3, 6, 2, 5);
        CPU.a[7] = frame - 80;
        word(3, m68k_read16(frame + 8));
        CPU.a[0] = 0x27900;
        CPU.a[1] = frame - 46;
        result(1);
        return resume(158, 0x2796a);
    case 0x27972: case 0x2799a:
        CPU.a[0] = pc == 0x27972 ? 0x2790e : 0x2791c;
        CPU.a[1] = frame - (pc == 0x27972 ? 60 : 74);
        result(1);
        return resume(50, pc + 32);
    case 0x27956: case 0x2797e: case 0x279a6:
    case 0x27702: case 0x2772a:
        copy_chars(10);
        return resume(120, pc + 20);
    case 0x2796a: case 0x27992: case 0x279ba:
    case 0x27716: case 0x2773e:
        copy_chars(2);
        return resume(34, dbra_word(0) ? pc - 20 : pc + 8);
    case 0x2771e:
        CPU.a[0] = 0x276c8;
        CPU.a[1] = frame - 56;
        result(1);
        return resume(50, 0x2773e);
    case 0x27746:
        CPU.a[4] = 0xffc5b0;
        flags_logic16(CPU.d[3]);
        return resume(34, CPU.n ? 0x27872 : 0x27752);
    case 0x27752:
        word(0, sx8(m68k_read8(0xffbfa1)));
        cmp16(CPU.d[3], CPU.d[0]);
        return resume(34, CPU.z ? 0x2775e : 0x277b8);
    case 0x2775e:
        flags_logic16(m68k_read16(frame + 10));
        return resume(22, CPU.z ? 0x27790 : 0x27764);
    case 0x27764: case 0x27790: {
        bool building = pc == 0x27764;
        word(3, lsl16(CPU.d[3], 2));
        uint32_t info = m68k_read32((building ? BUILDING_TYPES : UNIT_TYPES) + sx16(CPU.d[3]));
        CPU.a[2] = info;
        CPU.a[3] = m68k_read32(info + 2);
        word(3, m68k_read16(info + 22));
        if (building) {
            word(0, sub16(0, m68k_read16(info + 58)));
            word(4, CPU.d[0]);
        } else word(4, m68k_read16(info + DAMAGE));
        word(5, m68k_read16(info + MAX_HIT_POINTS));
        slot_word(building ? m68k_read16(info + FOOTPRINT) : 65535);
        if (building) return call(156, 0x7e30, 0x2778e);
        return call(144, 0x7e30, 0x277b6);
    }
    case 0x2778e: case 0x277b6: return resume(10, 0x277e2);
    case 0x277b8:
        CPU.a[3] = frame - 42;
        CPU.a[1] = m68k_read32(0xffc578);
        word(0, lsl16(sx8(m68k_read8(CPU.a[1] + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        move_word(3, m68k_read16(CPU.a[0] + 22));
        return resume(126, CPU.n ? 0x277da : 0x277dc);
    case 0x277da:
        word(3, add16(CPU.d[3], 1));
        return resume(8, 0x277dc);
    case 0x277dc:
        word(3, asr16(CPU.d[3], 1));
        CPU.d[5] = CPU.d[4] = 0;
        flags_logic32(0);
        return resume(26, 0x277e2);
    /* Starport stock is a nine-entry table. The price was rolled
     * on panel entry. Stock zero replaces the name, not the numbers. */
    case 0x279c2:
        CPU.a[4] = 0xffc5b0;
        cmp16(CPU.d[3], 28);
        return resume(42, cond_ge() ? 0x27ac8 : 0x279d0);
    case 0x279d0:
        CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[2] = 0xffc2d8;
        CPU.a[3] = CPU.a[2] + 3;
        CPU.a[5] = CPU.a[2] + 4;
        CPU.a[0] = 9;
        return resume(76, 0x279e4);
    case 0x279e4:
        cmp16(CPU.d[3], m68k_read16(CPU.a[2]));
        return resume(18, CPU.z ? 0x279e8 : 0x279ee);
    case 0x279e8:
        word(6, sx8(m68k_read8(CPU.a[3])));
        move_word(4, m68k_read16(CPU.a[5]));
        return resume(20, 0x279ee);
    case 0x279ee:
        CPU.a[2] += 12;
        CPU.a[3] += 12;
        CPU.a[5] += 12;
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], CPU.a[0]);
        return resume(70, cond_lt() ? 0x279e4 : 0x27a00);
    case 0x27a00:
        cmp16(CPU.d[3], 27);
        return resume(22, cond_gt() ? 0x27a2c : 0x27a06);
    case 0x27a06:
        word(3, lsl16(CPU.d[3], 2));
        CPU.a[2] = m68k_read32(0x6c5b4 + sx16(CPU.d[3]));
        flags_logic16(CPU.d[6]);
        return resume(66, CPU.z ? 0x27a1c : 0x27a16);
    case 0x27a16: case 0x27a1c:
        CPU.a[0] = pc == 0x27a16 ? m68k_read32(CPU.a[2] + 2) : frame - 46;
        return resume(pc == 0x27a16 ? 26 : 16, 0x27a20);
    case 0x27a20:
        CPU.a[3] = CPU.a[0];
        word(3, m68k_read16(CPU.a[2] + DAMAGE));
        move_word(5, m68k_read16(CPU.a[2] + MAX_HIT_POINTS));
        return resume(38, 0x27a3a);
    case 0x27a2c:
        CPU.a[3] = frame - 60;
        word(4, m68k_read16(0xffbff4));
        CPU.d[5] = CPU.d[3] = 0;
        flags_logic32(0);
        return resume(44, 0x27a3a);
    case 0x27a3a: case 0x27ac8:
    case 0x277e2: case 0x2787c:
        slot_long(12);
        CPU.d[0] = 32;
        push_long(32);
        push_long(CPU.a[4]);
        return call(84, 0x49cd4, pc + 16);
    case 0x277f2: case 0x27a4a:
        CPU.a[7] += 8;
        slot_long(CPU.a[3]);
        return call(56, 0x49a40, pc + 10);
    case 0x277fc: case 0x27a54:
        word(6, CPU.d[0]);
        cmp16(CPU.d[6], 12);
        return resume(26, pc + (cond_le() ? 10 : 8));
    case 0x27804: case 0x27a5c:
        CPU.d[6] = 12;
        flags_logic32(12);
        return resume(8, pc + 2);
    case 0x27806: case 0x27a5e:
        CPU.d[0] = add32(0u - sx16(CPU.d[6]), 12);
        return resume(48, pc + (CPU.n ? 14 : 16));
    case 0x27814: case 0x27a6c:
        CPU.d[0] = add32(CPU.d[0], 1);
        return resume(16, pc + 2);
    case 0x27816: case 0x27a6e:
        CPU.d[0] = asr32(CPU.d[0], 1);
        CPU.d[6] = sx16(CPU.d[6]);
        slot_long(CPU.d[6]);
        push_long(CPU.a[3]);
        CPU.a[0] = CPU.a[4] + sx16(CPU.d[0]);
        push_long(CPU.a[0]);
        return call(100, 0x49a58, pc + 20);
    case 0x27a82: case 0x27a96: case 0x27aaa:
    case 0x2782a: case 0x2783e: case 0x27852: {
        bool port = pc >= 0x27a82;
        unsigned i = (pc - (port ? 0x27a82 : 0x2782a))/20;
        unsigned reg = port && i < 2 ? 4 - i : 3 + i;
        CPU.a[7] += 8;
        CPU.d[reg] = sx16(CPU.d[reg]);
        slot_long(CPU.d[reg]);
        save((port ? 0x2792a : 0x276d6) + i*6);
        save(CPU.a[4] + 12 + i*8);
        return call(108, 0x491c2, pc + 20);
    }
    case 0x27866: case 0x27abe:
        CPU.a[7] += 8;
        return call(44, 0x808a, pc + 8);
    case 0x2786e: return resume(10, 0x278f4);
    case 0x27872:
        slot_word(-1);
        return call(40, 0x7e30, 0x2787c);
    case 0x27ac6: return resume(10, 0x27b40);
    case 0x27ad8:
        CPU.a[7] += 8;
        cmp16(CPU.d[3], 29);
        return resume(38, CPU.z ? 0x27ae6 : 0x27ae0);
    case 0x27ae0:
        cmp16(CPU.d[3], 31);
        return resume(22, CPU.z ? 0x27ae6 : 0x27b00);
    case 0x2788c:
        CPU.a[7] += 8;
        cmp16(CPU.d[3], -2);
        return resume(38, CPU.z ? 0x2789a : 0x27894);
    case 0x27894:
        cmp16(CPU.d[3], -4);
        return resume(22, CPU.z ? 0x2789a : 0x278b4);
    case 0x2789a: case 0x27ae6:
        CPU.d[0] = 12;
        slot_long(12);
        save(frame - (pc == 0x27ae6 ? 74 : 56));
        push_long(CPU.a[4]);
        return call(86, 0x49a58, pc + 16);
    case 0x278aa: case 0x27af6:
        CPU.a[7] += 8;
        return call(44, 0x7e1e, pc + 8);
    case 0x278b2: return resume(10, 0x278ba);
    case 0x278b4: return call(28, 0x808a, 0x278ba);
    case 0x27afe: return resume(10, 0x27b06);
    case 0x27b00: return call(28, 0x808a, 0x27b06);
    case 0x27b06: case 0x27b18: case 0x27b2c:
    case 0x278ba: case 0x278cc: case 0x278e0: {
        bool first = pc == 0x278ba || pc == 0x27b06;
        bool last = pc == 0x278e0 || pc == 0x27b2c;
        if (!first) CPU.a[7] += 8;
        slot_long(last ? 9 : 8);
        CPU.d[0] = 32;
        push_long(32);
        save(CPU.a[4] + (first ? 12 : last ? 28 : 20));
        return call(first ? 94 : 110, 0x49cd4, pc + (first ? 18 : 20));
    }
    case 0x27b40:
        CPU.a[0] = CPU.a[4];
        CPU.a[7] = frame - 32;
        restore_regs(3, 6, 2, 5);
        return leave_frame(108);
    case 0x278f4:
        CPU.a[0] = CPU.a[4];
        CPU.a[7] = frame - 28;
        restore_regs(3, 6, 2, 4);
        return leave_frame(100);
    default: abort();
    }
}

native_fn catalog_detail_lookup(uint32_t pc) {
    if (pc >= 0x2793c && pc <= 0x27b40) return label;
    return pc >= 0x276e8 && pc <= 0x278f4 ? label : NULL;
}
