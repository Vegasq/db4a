/* UNIT[58] installs a target and requests the corresponding heading.
 * UNIT[28] returns a candidate handle without installing it. */
#include "unit_internal.h"

/* Type 16 ignores the request. Type 25 retains its shared attack/move
 * tile until it reaches that tile with both low seven-bit offsets zero. */
static uint32_t aim_at_handle(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x44e04:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        word(3, unit_argument(CPU.a[2]));
        cmp8(m68k_read8(CPU.a[3] + OBJECT_TYPE), 16);
        return resume(144, CPU.z ? 0x44e26 : 0x44e2c);
    case 0x44e26:
        result(0);
        return resume(18, 0x44f28);
    case 0x44e2c:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x44e34 : 0x44ea4);
    case 0x44e34:
        compare_kind(m68k_read16(unit + ATTACK_TARGET), 3);
        return resume(92, CPU.z ? 0x44e4e : 0x44ea4);
    case 0x44e4e:
        word(0, m68k_read16(unit + ATTACK_TARGET));
        cmp16(CPU.d[0], m68k_read16(unit + MOVE_TARGET));
        return resume(34, CPU.z ? 0x44e58 : 0x44ea4);
    case 0x44e58:
        push_word(m68k_read16(unit + ATTACK_TARGET));
        return call(46, 0x2e1f6, 0x44e62);
    case 0x44e62:
        CPU.a[7] += 2;
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        cmp16(CPU.d[0], CPU.a[0]);
        return resume(158, CPU.z ? 0x44e88 : 0x44e9c);
    case 0x44e88:
        result(m68k_read32(unit + POSITION) & 0x007f007f);
        return resume(50, CPU.z ? 0x44ea4 : 0x44e94);
    case 0x44e94: case 0x44e9c:
        move_word(0, m68k_read16(unit + ATTACK_TARGET));
        return resume(22, 0x44f28);
    case 0x44ea4:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x44eb6 : 0x44ea8);
    case 0x44ea8:
        push_word(CPU.d[3]);
        return call(38, 0x2e2fa, 0x44eb0);
    case 0x44eb0:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x44eb6 : 0x44ebe);
    case 0x44eb6:
        result(0);
        m68k_write16(unit + ATTACK_TARGET, 0);
        return resume(30, 0x44f28);
    case 0x44ebe:
        push_word(CPU.d[3]);
        return call(38, 0x2e256, 0x44ec6);
    case 0x44ec6:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        push_long(m68k_read32(unit + POSITION));
        return call(84, 0x115f4, 0x44ed4);
    case 0x44ed4:
        CPU.a[7] += 8;
        word(4, CPU.d[0]);
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        test_word_bit(CPU.a[0] + TYPE_FLAGS, TURRET_FLAG);
        return resume(78, CPU.z ? 0x44ef0 : 0x44eea);
    case 0x44eea:
        m68k_write16(unit + ATTACK_TARGET, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(22, 0x44f0e);
    case 0x44ef0:
        CPU.a[1] = unit + MOVE_TARGET;
        m68k_write16(CPU.a[1], CPU.d[3]);
        m68k_write16(unit + ATTACK_TARGET, CPU.d[3]);
        result(0);
        push_word(0);
        push_word(0);
        push_word(CPU.d[4]);
        push_long(unit);
        return call(120, 0x47e1c, 0x44f0a);
    case 0x44f0a:
        CPU.a[7] += 10;
        return resume(16, 0x44f0e);
    case 0x44f0e: /* The turret request also follows a body turn. */
        push_word(1);
        push_word(0);
        push_word(CPU.d[4]);
        push_long(unit);
        return call(80, 0x47e1c, 0x44f20);
    case 0x44f20:
        CPU.a[7] += 10;
        move_word(0, m68k_read16(unit + ATTACK_TARGET));
        return resume(28, 0x44f28);
    case 0x44f28:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* $048F00. Mode 4 prefers any building over a unit. Other modes compare
 * scores, giving the building a tie. Type 8 skips the building search
 * outside mode 4. Return the chosen object as a tagged word. */
static uint32_t choose_target(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0x43d60:
        CPU.a[0] = m68k_read32(sp + 4);
        push_word(unit_argument(CPU.a[0]));
        push_long(m68k_read32(CURRENT_UNIT));
        return call(114, 0x48f00, 0x43d7c);
    case 0x43d7c:
        CPU.a[7] += 6;
        return return_to_caller(32);
    case 0x48f00:
        save(CPU.a[4]);
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(sp + 4);
        word(3, m68k_read16(sp + 8));
        CPU.a[4] = 0;
        result(CPU.a[2]);
        return resume(110, CPU.z ? 0x48f14 : 0x48f18);
    case 0x48f14:
        return resume(10, 0x49004);
    case 0x48f18:
        cmp16(CPU.d[3], 4);
        return resume(22, CPU.z ? 0x48f1e : 0x48f6c);
    case 0x48f1e: case 0x48f80:
        slot_word(CPU.d[3]);
        push_long(CPU.a[2]);
        return call(50, 0x1072c, pc + 10);
    case 0x48f28:
        CPU.a[7] += 4;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x48f42 : 0x48f30);
    case 0x48f42: case 0x48f6c:
        slot_word(CPU.d[3]);
        push_long(CPU.a[2]);
        return call(46, 0x4730c, pc + 8);
    case 0x48f4a:
        CPU.a[7] += 4;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x48f64 : 0x48f52);
    case 0x48f64: case 0x49004:
        result(0);
        CPU.a[7] += 4;
        return resume(pc == 0x48f64 ? 34 : 24, 0x49008);
    case 0x48f74:
        CPU.a[7] += 4;
        CPU.a[3] = CPU.a[0];
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 8);
        return resume(50, CPU.z ? 0x48f8e : 0x48f80);
    case 0x48f8a:
        CPU.a[7] += 4;
        CPU.a[4] = CPU.a[0];
        return resume(20, 0x48f8e);
    case 0x48f8e:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x48fdc : 0x48f92);
    case 0x48f92:
        result(CPU.a[4]);
        return resume(14, CPU.z ? 0x48fdc : 0x48f96);
    case 0x48f96:
        slot_long(CPU.a[4]);
        push_long(CPU.a[2]);
        return call(54, 0x10688, 0x48fa0);
    case 0x48fa0:
        CPU.a[7] += 4;
        CPU.d[2] = (uint16_t)CPU.d[0];
        push_long(CPU.d[2]);
        push_long(CPU.a[3]);
        push_long(CPU.a[2]);
        return call(94, 0x47166, 0x48fb0);
    case 0x48fb0:
        CPU.a[7] += 8;
        CPU.d[0] &= 0xffff;
        cmp32(CPU.d[0], restore());
        return resume(52, cond_le() ? 0x48fcc : 0x48fbc);
    case 0x48fdc:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x48ff0 : 0x48fe0);
    case 0x48ff0:
        result(CPU.a[4]);
        return resume(14, CPU.z ? 0x49004 : 0x48ff4);
    case 0x48f30: case 0x48f52: case 0x48fbc: case 0x48fcc:
    case 0x48fe0: case 0x48ff4: {
        bool building = pc == 0x48f30 || pc == 0x48fcc || pc == 0x48ff4;
        unsigned reg = pc == 0x48f52 ? 2 : (building && pc != 0x48f30 ? 4 : 3);
        slot_word(building ? 2 : 1);
        push_word(m68k_read16(CPU.a[reg] + OBJECT_ID));
        return call(54, 0x2e17c, pc + 12);
    }
    case 0x48f3c: case 0x48f5e: case 0x48fc8: case 0x48fd8:
    case 0x48fec: case 0x49000:
        CPU.a[7] += 6;
        return resume(26, 0x49008);
    case 0x49008:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[4] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn select_lookup(uint32_t pc) {
    if (pc >= 0x44e04 && pc <= 0x44f28) return aim_at_handle;
    if (pc == 0x43d60 || pc == 0x43d7c || (pc >= 0x48f00 && pc <= 0x49008))
        return choose_target;
    return NULL;
}
