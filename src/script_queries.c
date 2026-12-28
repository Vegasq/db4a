/* Script-style entry points outside the resolved dispatch set. Preserve
 * the signed stack index and low-word results. A direct test of one of
 * these routines does not imply that a script actually selects it. */
#include "unit_internal.h"

static uint32_t inspect(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xc64e: case 0x11106: case 0x2e500: case 0x43cec:
        result(0);
        return return_to_caller(24);
    case 0x2e504:
        CPU.a[0] = m68k_read32(CURRENT_TEAM);
        /* The player comparison is overwritten by MOVEQ #0. */
        result(0);
        return return_to_caller(104);
    case 0x457ee:
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        test_word_bit(CPU.a[0] + OBJECT_FLAGS, 256);
        return resume(58, CPU.z ? 0x45800 : 0x45804);
    case 0x45800: case 0x45804:
        result(pc == 0x45804);
        return resume(pc == 0x45800 ? 18 : 8, 0x45806);
    case 0x45806: return return_to_caller(16);
    case 0xcd06: case 0x11260: {
        push_long(CPU.d[3]);
        unsigned reg = pc == 0xcd06 ? 1 : 0;
        CPU.a[reg] = m68k_read32(CPU.a[7] + 8);
        word(3, unit_argument(CPU.a[reg]));
        push_word(CPU.d[3]);
        return call(102, 0x2e2fa, pc + 26);
    }
    case 0xcd20: case 0x1127a:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? (pc == 0xcd20 ? 0xcd5c : 0x1128c) : pc + 6);
    case 0xcd26: case 0x11280:
        push_word(CPU.d[3]);
        return call(38, pc == 0xcd26 ? 0x2e256 : 0x2e3b2, pc + 8);
    case 0x11288:
        CPU.a[7] += 2;
        return resume(26, 0x1128e);
    case 0x1128c:
        result(-1);
        return resume(8, 0x1128e);
    case 0x1128e: case 0xcd68:
        if (pc == 0xcd68) word(0, CPU.d[3]);
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(pc == 0xcd68 ? 32 : 28);
    case 0xcd2e:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        CPU.d[0] = add32(m68k_read32(CPU.a[0] + POSITION), 0x800080);
        push_long(CPU.d[0]);
        return call(132, 0x115f4, 0xcd4a);
    case 0xcd4a:
        CPU.a[7] += 8;
        word(0, lsl16(((CPU.d[0] + 16) & 255) >> 5, 5));
        move_word(3, CPU.d[0]);
        return resume(82, 0xcd68);
    case 0xcd5c:
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        word(3, lsl16(m68k_read16(CPU.a[0] + 0x4e), 5));
        return resume(46, 0xcd68);
    case 0xcfe2:
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(78, CPU.z ? 0xcffa : 0xd00e);
    case 0xcffa:
        push_word(unit_argument(CPU.a[1]));
        return call(68, 0xa7d8, 0xd00c);
    case 0xd00c:
        CPU.a[7] += 2;
        return resume(16, 0xd00e);
    case 0xd00e:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

/* A typed building reference asks whether that building is friendly
 * and idle. A plain type number looks for the first idle match. */
static uint32_t idle(void) {
    switch (m68k_cur_block) {
    case 0x1143e:
        save_regs(3, 3, 2, 2);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        word(3, unit_argument(CPU.a[2]));
        result(CPU.d[3] & TILE_TAG);
        return resume(132, CPU.z ? 0x1149e : 0x1145e);
    case 0x1145e:
        compare_kind(CPU.d[3], 2);
        return resume(84, CPU.z ? 0x11476 : 0x1149a);
    case 0x11476:
        slot_word(CPU.d[3]);
        return call(36, 0x2e1d0, 0x1147e);
    case 0x1147e:
        CPU.a[2] = CPU.a[0];
        CPU.a[1] = m68k_read32(SCRIPT_OBJECT);
        byte(0, m68k_read8(CPU.a[2] + HOUSE));
        cmp8(CPU.d[0], m68k_read8(CPU.a[1] + HOUSE));
        return resume(58, CPU.z ? 0x11490 : 0x1149a);
    case 0x11490:
        flags_logic16(m68k_read16(CPU.a[2] + BUILDING_STATE));
        return resume(22, CPU.z ? 0x11496 : 0x1149a);
    case 0x11496: case 0x1149a:
        result(m68k_cur_block == 0x11496);
        return resume(18, 0x114e4);
    case 0x1149e:
        slot_word(CPU.d[3]);
        CPU.a[1] = m68k_read32(SCRIPT_OBJECT);
        push_word(sx8(m68k_read8(CPU.a[1] + HOUSE)));
        CPU.d[0] = 0;
        push_long(0);
        return call(104, 0xb850, 0x114b8);
    case 0x114b8:
        CPU.a[7] += 6;
        return resume(26, 0x114dc);
    case 0x114bc:
        flags_logic16(m68k_read16(CPU.a[2] + BUILDING_STATE));
        return resume(22, CPU.z ? 0x114c2 : 0x114d2);
    case 0x114c2:
        slot_word(2);
        push_word(m68k_read16(CPU.a[2]));
        return call(54, 0x2e17c, 0x114ce);
    case 0x114ce:
        CPU.a[7] += 6;
        return resume(26, 0x114e6);
    case 0x114d2:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0xb87a, 0x114dc);
    case 0x114dc:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x114e2 : 0x114bc);
    case 0x114e2:
        result(0);
        return resume(8, 0x114e4);
    case 0x114e4:
        CPU.a[7] += 4;
        return resume(16, 0x114e6);
    case 0x114e6:
        restore_regs(3, 3, 2, 2);
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t score(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x43cf0:
        save_regs(3, 3, 2, 2);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        word(3, unit_argument(CPU.a[2]));
        push_word(CPU.d[3]);
        return call(116, 0x2e38c, 0x43d0c);
    case 0x43d0c: case 0x43d36:
        CPU.a[7] += 2;
        result(CPU.a[0]);
        return resume(30, CPU.z ? pc + 34 : pc + 6);
    case 0x43d12: case 0x43d2e: case 0x43d3c:
        push_word(CPU.d[3]);
        return call(38, pc == 0x43d12 ? 0x2e38c : 0x2e1d0, pc + 8);
    case 0x43d1a: case 0x43d44:
        CPU.a[7] += 2;
        push_long(CPU.a[0]);
        push_long(m68k_read32(CURRENT_UNIT));
        return call(88, pc == 0x43d1a ? 0x47166 : 0x10688, pc + 16);
    case 0x43d2a: case 0x43d54:
        CPU.a[7] += 8;
        return resume(26, 0x43d5a);
    case 0x43d58:
        result(0);
        return resume(8, 0x43d5a);
    case 0x43d5a:
        restore_regs(3, 3, 2, 2);
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t message(void) {
    if (m68k_cur_block == 0x11014) {
        save_regs(1, 0, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        CPU.a[0] = m68k_read32(CPU.a[2] + 4);
        push_long(CPU.a[0]);
        CPU.d[2] = m68k_read32(CPU.a[0]);
        CPU.d[0] = sx16(unit_argument(CPU.a[2])) * 2;
        CPU.a[1] = CPU.d[2] = CPU.d[2] + CPU.d[0];
        CPU.a[3] = m68k_read32(restore()) + sx16(m68k_read16(CPU.a[1]));
        for (unsigned i = 3; i; --i) {
            unsigned top = sx8(m68k_read8(CPU.a[2] + 11));
            word(0, add16(top, top));
            CPU.d[0] = sx16(m68k_read16(CPU.a[2] + 22 + sx16(CPU.d[0]) + 2*i));
            push_long(CPU.d[0]);
        }
        push_long(CPU.a[3]);
        save(0xffc5b0);
        return call(418, 0x491c2, 0x1107e);
    }
    CPU.a[7] += 20;
    result(0);
    restore_regs(1, 0, 2, 3);
    return return_to_caller(68);
}

native_fn script_queries_lookup(uint32_t pc) {
    if (pc == 0x11014 || pc == 0x1107e) return message;
    if (pc >= 0x1143e && pc <= 0x114e6) return idle;
    if (pc >= 0x43cf0 && pc <= 0x43d5a) return score;
    if ((pc >= 0xcd06 && pc <= 0xcd68) || (pc >= 0xcfe2 && pc <= 0xd00e) ||
        (pc >= 0x11260 && pc <= 0x1128e) || (pc >= 0x457ee && pc <= 0x45806) ||
        pc == 0xc64e || pc == 0x11106 || pc == 0x2e500 || pc == 0x2e504 ||
        pc == 0x43cec) return inspect;
    return NULL;
}
