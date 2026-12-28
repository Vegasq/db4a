/* Object inspection callbacks from the UNIT table. */
#include "unit_internal.h"

/* UNIT[3] measures to a target centre. UNIT[62] measures to a facing
 * tile for buildings. Invalid handles return -1. UNIT[45] returns the
 * kind of a valid handle. UNIT[13] compares unit or building owners. */
static uint32_t target_query(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1110c: case 0x11152: case 0x11292: case 0x113ac: {
        bool owner = pc == 0x113ac;
        if (owner) save(CPU.a[2]);
        save(CPU.d[3]);
        uint32_t ctx = m68k_read32(CPU.a[7] + (owner ? 12 : 8));
        CPU.a[owner ? 2 : pc == 0x1110c ? 1 : 0] = ctx;
        word(3, unit_argument(ctx));
        push_word(CPU.d[3]);
        return call(owner ? 116 : 102, 0x2e2fa, pc + (owner ? 28 : 26));
    }
    case 0x11126: case 0x1116c: case 0x112ac: case 0x113c8:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        if (pc == 0x11126) return resume(30, CPU.z ? 0x1114c : 0x1112c);
        if (pc == 0x1116c) return resume(30, CPU.z ? 0x11184 : 0x11172);
        if (pc == 0x112ac) return resume(30, CPU.z ? 0x112be : 0x112b2);
        return resume(30, CPU.z ? 0x11436 : 0x113ce);
    case 0x1112c:
        push_word(CPU.d[3]);
        return call(38, 0x2e256, 0x11134);
    case 0x11134:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        CPU.a[0] = m68k_read32(SCRIPT_OBJECT);
        push_long(m68k_read32(CPU.a[0] + POSITION));
        return call(104, 0x115ce, 0x11148);
    case 0x11148:
        CPU.a[7] += 8;
        return resume(26, 0x1114e);
    case 0x11172:
        push_word(CPU.d[3]);
        push_long(m68k_read32(SCRIPT_OBJECT));
        return call(68, 0x2e0a8, 0x11180);
    case 0x11180:
        CPU.a[7] += 6;
        return resume(26, 0x11186);
    case 0x112b2:
        word(3, lsr16(CPU.d[3] & TILE_TAG, 14));
        result((uint16_t)CPU.d[3]);
        return resume(48, 0x112c0);
    case 0x1114c: case 0x11184: case 0x112be:
        result(UINT32_MAX);
        return resume(8, pc + 2);
    case 0x1114e: case 0x11186: case 0x112c0:
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]); /* MOVE.L here, MOVEM at $011438 */
        return return_to_caller(28);
    case 0x113ce:
        CPU.d[2] = 14;
        CPU.d[0] = asr32(CPU.d[3] & TILE_TAG, 14);
        cmp32(CPU.d[0], 1);
        return resume(84, CPU.z ? 0x113f0 : 0x113e6);
    case 0x113e6:
        cmp32(CPU.d[0], 2);
        return resume(32, CPU.z ? 0x11412 : 0x113ee);
    case 0x113ee: return resume(10, 0x11436);
    case 0x113f0:
        push_word(CPU.d[3]);
        return call(38, 0x2e38c, 0x113f8);
    case 0x11412:
        push_word(CPU.d[3]);
        return call(38, 0x2e1d0, 0x1141a);
    case 0x113f8: case 0x1141a: {
        CPU.a[7] += 2;
        uint32_t target = CPU.a[0], self = m68k_read32(SCRIPT_OBJECT);
        bool unit = pc == 0x113f8;
        CPU.a[0] = unit ? target : self;
        CPU.a[1] = unit ? self : target;
        uint8_t owner = m68k_read8(target + HOUSE);
        byte(0, owner);
        cmp8(owner, m68k_read8(self + HOUSE));
        return resume(unit ? 70 : 74, pc + (unit ? 18 : 20) + (CPU.z ? 0 : 4));
    }
    case 0x1140a: case 0x1142e: case 0x11436:
        result(0);
        return resume(pc == 0x11436 ? 8 : 18, 0x11438);
    case 0x1140e: case 0x11432:
        result(1);
        return resume(18, 0x11438);
    case 0x11438:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* UNIT[56] reads a referenced unit's direction with a default of 128.
 * UNIT[44] reads the type of a linked unit, or -1 for an empty link. */
static uint32_t unit_property(void) {
    switch (m68k_cur_block) {
    case 0x111e6:
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        push_word(unit_argument(CPU.a[1]));
        return call(84, 0x2e38c, 0x111fc);
    case 0x111fc:
        CPU.a[7] += 2;
        CPU.a[1] = CPU.a[0];
        result(CPU.a[1]);
        return resume(34, CPU.z ? 0x1120c : 0x11204);
    case 0x11204:
        word(0, m68k_read8(CPU.a[1] + BODY_DIRECTION));
        flags_logic8(CPU.d[0]);
        return return_to_caller(32);
    case 0x1120c:
        move_word(0, 128);
        return return_to_caller(24);
    case 0x112c4:
        CPU.a[0] = m68k_read32(SCRIPT_OBJECT);
        cmp8(m68k_read8(CPU.a[0] + LINKED_UNIT), 0xff);
        return resume(50, CPU.z ? 0x112ea : 0x112d2);
    case 0x112d2:
        word(0, sx8(m68k_read8(CPU.a[0] + LINKED_UNIT)));
        push_word(CPU.d[0]);
        return call(54, 0x43656, 0x112e0);
    case 0x112e0:
        CPU.a[7] += 2;
        move_word(0, sx8(m68k_read8(CPU.a[0] + OBJECT_TYPE)));
        return return_to_caller(48);
    case 0x112ea:
        result(UINT32_MAX);
        return return_to_caller(24);
    default: abort();
    }
}

/* UNIT[17] checks bits 0 and 2, then calls the owner comparison.
 * UNIT[59] tests for an absent object, with a special comparison for
 * buildings. That comparison extends the two handles differently. */
static uint32_t inspect_object(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1118a: case 0x11358: {
        bool absent = pc == 0x1118a;
        save(absent ? CPU.a[2] : CPU.a[3]);
        save(absent ? CPU.d[3] : CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        uint16_t ref = unit_argument(CPU.a[2]);
        word(absent ? 3 : 1, ref);
        push_word(ref);
        return call(116, absent ? 0x2e1d0 : 0x2e352, pc + 28);
    }
    case 0x111a6:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x111cc : 0x111ae);
    case 0x111ae:
        push_word(2);
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        return call(56, 0x2e17c, 0x111ba);
    case 0x111ba:
        CPU.a[7] += 4;
        CPU.d[0] &= 0xffff;
        CPU.d[3] = sx16(CPU.d[3]);
        cmp32(CPU.d[0], CPU.d[3]);
        return resume(48, CPU.z ? 0x111c8 : 0x111cc);
    case 0x111cc:
        push_word(CPU.d[3]);
        return call(38, 0x2e352, 0x111d4);
    case 0x111d4:
        CPU.a[7] += 2;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x111da : 0x111de);
    case 0x111c8: case 0x111da: case 0x111de:
        result(pc != 0x111de);
        return resume(pc == 0x111de ? 8 : 18, 0x111e0);
    case 0x111e0:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    case 0x11374:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x113a4 : 0x1137c);
    case 0x1137c:
        CPU.d[0] = m68k_read16(CPU.a[3] + OBJECT_FLAGS) & 5;
        cmp32(CPU.d[0], 1);
        return resume(68, CPU.z ? 0x1138e : 0x113a4);
    case 0x1138e:
        push_long(CPU.a[2]);
        return call(42, 0x113ac, 0x11396);
    case 0x11396:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x1139c : 0x113a0);
    case 0x1139c: case 0x113a0: case 0x113a4:
        result(pc == 0x1139c);
        return resume(pc == 0x113a4 ? 8 : 18, 0x113a6);
    case 0x113a6:
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* $047BCC accepts an attack handle. Resolve a tile to its occupant if
 * possible. A self reference becomes the unit's tile. Units without a
 * turret also follow the new target and discard their current route. */
static uint32_t assign_target(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0x47bcc:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(sp + 4);
        word(3, m68k_read16(sp + 8));
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 16);
        return resume(118, CPU.z ? 0x47be2 : 0x47be6);
    case 0x47be2: case 0x47bf8: case 0x47c02: case 0x47c4c:
        return resume(10, 0x47d10);
    case 0x47be6:
        slot_word(CPU.d[3]);
        return call(36, 0x2e2fa, 0x47bee);
    case 0x47bee:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x47d10 : 0x47bf4);
    case 0x47bf4:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x47bf8 : 0x47bfc);
    case 0x47bfc:
        cmp16(CPU.d[3], m68k_read16(CPU.a[2] + ATTACK_TARGET));
        return resume(22, CPU.z ? 0x47c02 : 0x47c06);
    case 0x47c06:
        slot_word(CPU.d[3]);
        return call(36, 0x2e38c, 0x47c0e);
    case 0x47c0e:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x47c50 : 0x47c14);
    case 0x47c14:
        CPU.a[0] = type_record(CPU.a[3]);
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(98, CPU.z ? 0x47c2e : 0x47c50);
    case 0x47c2e:
        CPU.a[1] = type_record(CPU.a[2]);
        test_word_bit(CPU.a[1] + TYPE_FLAGS, 0x1000);
        return resume(106, CPU.z ? 0x47c4c : 0x47c50);
    case 0x47c50:
        compare_kind(CPU.d[3], 3);
        return resume(84, CPU.z ? 0x47c68 : 0x47ca4);
    case 0x47c68:
        slot_word(CPU.d[3]);
        return call(36, 0x2e3b2, 0x47c70);
    case 0x47c70:
        word(4, CPU.d[0]);
        slot_word(CPU.d[4]);
        return call(40, 0x1a934, 0x47c7a);
    case 0x47c7a:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x47c86 : 0x47c80);
    case 0x47c80:
        slot_word(1);
        return resume(22, 0x47c98);
    case 0x47c86:
        slot_word(CPU.d[4]);
        return call(36, 0x1a96e, 0x47c8e);
    case 0x47c8e:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x47ca4 : 0x47c94);
    case 0x47c94:
        slot_word(2);
        return resume(12, 0x47c98);
    case 0x47c98:
        push_word(m68k_read16(CPU.a[3] + OBJECT_ID));
        return call(42, 0x2e17c, 0x47ca0);
    case 0x47ca0: case 0x47ce0:
        CPU.a[7] += 2;
        move_word(3, CPU.d[0]);
        return resume(20, pc + 4);
    case 0x47ca4:
        slot_word(1);
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        return call(54, 0x2e17c, 0x47cb0);
    case 0x47cb0:
        CPU.a[7] += 2;
        cmp16(CPU.d[3], CPU.d[0]);
        return resume(30, CPU.z ? 0x47cb6 : 0x47ce4);
    case 0x47cb6:
        slot_word(3);
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[0]);
        return call(174, 0x2e17c, 0x47ce0);
    case 0x47ce4:
        m68k_write16(CPU.a[2] + ATTACK_TARGET, CPU.d[3]);
        CPU.a[0] = type_record(CPU.a[2]);
        test_word_bit(CPU.a[0] + TYPE_FLAGS, TURRET_FLAG);
        return resume(118, CPU.z ? 0x47d06 : 0x47d10);
    case 0x47d06:
        m68k_write16(CPU.a[2] + MOVE_TARGET, CPU.d[3]);
        m68k_write8(CPU.a[2] + ROUTE, 0xff);
        flags_logic8(0xff);
        return resume(28, 0x47d10);
    case 0x47d10:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* UNIT[7] requests a gradual change and reports the current heading. */
static uint32_t turn_body(void) {
    switch (m68k_cur_block) {
    case 0x44c44:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        CPU.d[0] = 0;
        push_word(0);
        push_word(0);
        push_word(unit_argument(CPU.a[0]));
        push_long(m68k_read32(CURRENT_UNIT));
        return call(142, 0x47e1c, 0x44c66);
    case 0x44c66:
        CPU.a[7] += 10;
        CPU.a[1] = m68k_read32(CURRENT_UNIT);
        word(0, m68k_read8(CPU.a[1] + BODY_DIRECTION));
        flags_logic8(CPU.d[0]);
        return return_to_caller(68);
    default: abort();
    }
}

native_fn target_lookup(uint32_t pc) {
    if (pc == 0x44c44 || pc == 0x44c66) return turn_body;
    if (pc >= 0x47bcc && pc <= 0x47d10) return assign_target;
    if ((pc >= 0x1110c && pc <= 0x11186) || (pc >= 0x11292 && pc <= 0x112c0) ||
        (pc >= 0x113ac && pc <= 0x11438)) return target_query;
    if ((pc >= 0x111e6 && pc <= 0x1120c) || (pc >= 0x112c4 && pc <= 0x112ea))
        return unit_property;
    if ((pc >= 0x1118a && pc <= 0x111e0) || (pc >= 0x11358 && pc <= 0x113a6))
        return inspect_object;
    return NULL;
}
