/* UNIT[8] ($0447E2). Each entry ends at the original scheduling boundary.
 * A3 holds the attacker, A5 the EMC context and D3 the original handle.
 * A2 is zero until an attack succeeds. The cartridge uses the original
 * handle for this shot even if it just resolved a tile to an occupant. */
#include "unit_internal.h"

enum { NO_SHOT = 0x44c3a, FIRE_RETURN = 0x44c3e, AFTER_SHOT = 0x44be0 };

/* D7 initially identifies type 25. D4 starts with the body or turret
 * heading and then holds the absolute error from the target bearing. */
static uint32_t check_aim(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x447e2:
        for (int r = 5; r >= 2; r--) save(CPU.a[r]);
        for (int r = 7; r >= 3; r--) save(CPU.d[r]);
        CPU.a[7] -= 8;
        CPU.a[5] = m68k_read32(CPU.a[7] + 48);
        CPU.a[2] = 0;
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        move_word(3, m68k_read16(CPU.a[3] + ATTACK_TARGET));
        return resume(166, CPU.z ? 0x447fa : 0x447fe);
    case 0x447fa: case 0x4480a:
        return resume(10, NO_SHOT);
    case 0x447fe:
        slot_word(CPU.d[3]);
        return call(36, 0x2e2fa, 0x44806);
    case 0x44806:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x4480a : 0x4480e);
    case 0x4480e:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x4481a : 0x44816);
    case 0x44816: case 0x4481a:
        result(pc == 0x4481a);
        return resume(pc == 0x44816 ? 18 : 8, 0x4481c);
    case 0x4481c:
        move_word(7, CPU.d[0]);
        return resume(14, CPU.z ? 0x44820 : 0x44856);
    case 0x44820:
        slot_word(3);
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        push_word(CPU.d[0]);
        return call(174, 0x2e17c, 0x4484a);
    case 0x4484a:
        CPU.a[7] += 2;
        cmp16(CPU.d[3], CPU.d[0]);
        return resume(30, CPU.z ? 0x44850 : 0x44856);
    case 0x44850:
        m68k_write16(unit + ATTACK_TARGET, 0);
        flags_logic16(0);
        return resume(16, 0x44856);
    case 0x44856:
        cmp16(CPU.d[3], m68k_read16(unit + ATTACK_TARGET));
        return resume(22, CPU.z ? 0x44870 : 0x4485c);
    case 0x4485c: case 0x448f6:
        slot_word(CPU.d[3]);
        push_long(unit);
        return call(50, 0x47bcc, pc + 10);
    case 0x44866: case 0x44896: case 0x448bc:
        CPU.a[7] += pc == 0x44866 ? 12 : 8;
        result(0);
        return resume(34, FIRE_RETURN);
    case 0x44870:
        flags_logic16(CPU.d[7]);
        return resume(14, CPU.z ? 0x44874 : 0x448c4);
    case 0x44874:
        CPU.a[1] = m68k_read32(UNIT_TYPE_INFO);
        test_word_bit(CPU.a[1] + TYPE_FLAGS, TURRET_FLAG);
        return resume(58, CPU.z ? 0x4489e : 0x44886);
    case 0x44886:
        word(4, m68k_read8(unit + TURRET_DIRECTION));
        byte(0, m68k_read8(unit + TURRET_GOAL));
        cmp8(CPU.d[0], CPU.d[4]);
        return resume(50, CPU.z ? 0x448ca : 0x44896);
    case 0x4489e:
        word(4, m68k_read8(unit + BODY_DIRECTION));
        CPU.a[1] = m68k_read32(UNIT_TYPE_INFO);
        cmp16(m68k_read16(CPU.a[1] + MOVEMENT_CLASS), 4);
        return resume(66, CPU.z ? 0x448ca : 0x448b2);
    case 0x448b2:
        byte(0, m68k_read8(unit + BODY_GOAL));
        cmp8(CPU.d[0], m68k_read8(unit + BODY_DIRECTION));
        return resume(34, CPU.z ? 0x448ca : 0x448bc);
    case 0x448c4:
        word(4, m68k_read8(unit + BODY_DIRECTION));
        flags_logic8(CPU.d[4]);
        return resume(16, 0x448ca);
    case 0x448ca:
        compare_kind(CPU.d[3], 3);
        return resume(84, CPU.z ? 0x448e2 : 0x44902);
    case 0x448e2:
        slot_word(CPU.d[3]);
        return call(36, 0x2e1f6, 0x448ea);
    case 0x448ea:
        slot_word(CPU.d[0]);
        return call(36, 0x1a8d8, 0x448f2);
    case 0x448f2:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x44902 : 0x448f6);
    case 0x44900:
        CPU.a[7] += 4;
        return resume(16, 0x44902);
    case 0x44902:
        flags_logic8(m68k_read8(unit + FIRE_DELAY));
        return resume(22, CPU.z ? 0x4490a : NO_SHOT);
    case 0x4490a:
        slot_word(CPU.d[3]);
        return call(36, 0x2e256, 0x44912);
    case 0x44912:
        CPU.d[5] = CPU.d[0];
        slot_word(CPU.d[3]);
        push_long(m68k_read32(SCRIPT_OBJECT));
        return call(70, 0x2e0a8, 0x44922);
    case 0x44922:
        CPU.a[7] += 4;
        word(6, CPU.d[0]);
        CPU.a[1] = m68k_read32(UNIT_TYPE_INFO);
        word(0, lsl16(m68k_read16(CPU.a[1] + RANGE), 8));
        cmp16(CPU.d[0], CPU.d[6]);
        return resume(80, cond_lt() ? NO_SHOT : 0x44938);
    case 0x44938:
        slot_long(CPU.d[5]);
        push_long(m68k_read32(unit + POSITION));
        return call(66, 0x115f4, 0x44944);
    case 0x44944:
        CPU.a[7] += 4;
        word(4, sub16(CPU.d[4], CPU.d[0]));
        return resume(30, CPU.n ? 0x4494a : 0x4494c);
    case 0x4494a:
        word(4, sub16(0, CPU.d[4]));
        return resume(4, 0x4494c);
    case 0x4494c:
        word(0, CPU.d[4]);
        CPU.a[1] = m68k_read32(UNIT_TYPE_INFO);
        cmp16(m68k_read16(CPU.a[1] + MOVEMENT_CLASS), 4);
        return resume(58, CPU.z ? 0x4495e : 0x44960);
    case 0x4495e:
        word(4, asr16(CPU.d[4], 3));
        return resume(14, 0x44960);
    case 0x44960:
        flags_logic16(CPU.d[7]);
        return resume(14, CPU.z ? 0x44966 : 0x44964);
    case 0x44964: case 0x449a2:
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(8, pc + 2);
    case 0x44966:
        compare_kind(CPU.d[3], 1);
        return resume(84, CPU.z ? 0x4497e : 0x449a4);
    case 0x4497e:
        slot_word(CPU.d[3]);
        return call(36, 0x2e38c, 0x44986);
    case 0x44986:
        CPU.a[1] = CPU.a[0];
        CPU.a[0] = type_record(CPU.a[1]);
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(102, CPU.z ? 0x449a2 : 0x449a4);
    case 0x449a4:
        cmp16(CPU.d[4], 8);
        return resume(22, cond_ge() ? NO_SHOT : 0x449ac);
    default: abort();
    }
}

/* D4 selects the projectile, D5 enables paired shots, D6 holds the
 * distance, D7 carries damage, and A4 carries the sound number. */
static uint32_t choose_weapon(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x449ac:
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        word(7, m68k_read16(CPU.a[0] + DAMAGE));
        CPU.a[4] = sx16(m68k_read16(CPU.a[0] + FIRE_SOUND));
        word(4, m68k_read16(CPU.a[0] + PROJECTILE));
        CPU.d[5] = 0;
        test_word_bit(CPU.a[0] + 0x38, 0x400);
        return resume(98, CPU.z ? 0x449da : 0x449cc);
    case 0x449cc:
        word(0, asr16(m68k_read16(CPU.a[0] + MAX_HIT_POINTS), 1));
        cmp16(CPU.d[0], m68k_read16(unit + HIT_POINTS));
        return resume(48, cond_ge() ? 0x449da : 0x449d8);
    case 0x449d8:
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(8, 0x449da);
    case 0x449da:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 3);
        return resume(30, CPU.z ? 0x449ea : 0x449e2);
    case 0x449e2:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 5);
        return resume(30, CPU.z ? 0x449ea : 0x44a00);
    case 0x449ea:
        cmp16(CPU.d[6], 0x200);
        return resume(22, cond_le() ? 0x449f6 : 0x449f0);
    case 0x449f0:
        CPU.d[4] = 22;
        CPU.a[4] = 42;
        flags_logic32(22);
        return resume(16, 0x449f6);
    case 0x449f6:
        cmp8(m68k_read8(unit + HOUSE), 3);
        return resume(30, CPU.z ? 0x449fe : 0x44a00);
    case 0x449fe:
        word(7, lsl16(CPU.d[7], 2));
        return resume(14, 0x44a00);
    case 0x44a00:
        CPU.d[0] = sub32(sx16(CPU.d[4]), 19);
        return resume(42, CPU.n ? AFTER_SHOT : 0x44a0e);
    case 0x44a0e:
        cmp32(CPU.d[0], 6);
        return resume(32, cond_gt() ? AFTER_SHOT : 0x44a18);
    case 0x44a18: {
        const uint32_t table = 0x44a22;
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(table + CPU.d[0]));
        return resume(40, table + sx16(CPU.d[0]));
    }
    default: abort();
    }
}

/* Type 25 consumes a target directly. Update selection, remove the
 * victim, trigger the effect, decrement the counter and delay the VM. */
static uint32_t consume_target(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x44a30: case 0x44aae:
        slot_long(unit);
        push_word(pc == 0x44aae);
        return call(54, 0x19b48, pc + 12);
    case 0x44a3c:
        CPU.a[7] += 2;
        slot_word(CPU.d[3]);
        return call(52, 0x2e38c, 0x44a46);
    case 0x44a46:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x44a88 : 0x44a4c);
    case 0x44a4c:
        cmp32(CPU.a[2], m68k_read32(SELECTED_UNIT));
        return resume(32, CPU.z ? 0x44a54 : 0x44a62);
    case 0x44a54:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(56, 0x4c58, 0x44a62);
    case 0x44a62:
        m68k_write16(CPU.a[2] + 0x24, 0xffff);
        slot_long(CPU.a[2]);
        return call(56, 0x49136, 0x44a70);
    case 0x44a70:
        slot_word(m68k_read16(PLAYER_HOUSE));
        push_long(CPU.a[2]);
        return call(62, 0x2344c, 0x44a7e);
    case 0x44a7e:
        CPU.a[7] += 4;
        slot_long(CPU.a[2]);
        return call(56, 0x4706a, 0x44a88);
    case 0x44a88:
        result(0);
        slot_word(0);
        push_word(0);
        push_long(m68k_read32(unit + POSITION));
        CPU.a[1] = m68k_read32(UNIT_TYPE_INFO);
        push_word(m68k_read16(CPU.a[1] + 0x56));
        return call(118, 0xa934, 0x44aa2);
    case 0x44aa2:
        CPU.a[7] += 8;
        slot_word(63);
        return call(56, 0xa7d8, 0x44aae);
    case 0x44aba:
        CPU.a[7] += 2;
        m68k_write8(unit + 0x5e, sub8(m68k_read8(unit + 0x5e), 1));
        CPU.a[5] -= 2;
        m68k_write16(CPU.a[5], 12);
        cmp8(m68k_read8(unit + 0x5e), 1);
        return resume(76, cond_ge() ? 0x44ad8 : 0x44acc);
    case 0x44acc:
        slot_word(10);
        push_long(unit);
        return call(50, 0x436a0, 0x44ad6);
    case 0x44ad6:
        CPU.a[7] += 4;
        return resume(16, 0x44ad8);
    case 0x44ad8:
        CPU.a[2] = unit;
        return resume(14, AFTER_SHOT);
    default: abort();
    }
}

/* The ROM dispatch for projectile 22 enters one block before the other
 * projectiles. It reduces the damage by a signed quarter. */
static uint32_t launch_projectile(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x44ade:
        word(0, asr16(CPU.d[7], 2));
        word(7, sub16(CPU.d[7], CPU.d[0]));
        return resume(22, 0x44ae4);
    case 0x44ae4:
        slot_word(CPU.d[3]);
        push_word(CPU.d[7]);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        push_word(CPU.d[4]);
        push_long(m68k_read32(unit + POSITION));
        return call(108, 0x4834a, 0x44afc);
    case 0x44afc:
        CPU.a[7] += 10;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? AFTER_SHOT : 0x44b08);
    case 0x44b08:
        slot_word(1);
        push_word(m68k_read16(unit + OBJECT_ID));
        return call(54, 0x2e17c, 0x44b14);
    case 0x44b14:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[2] + ORIGIN, CPU.d[0]);
        slot_word(CPU.a[4]);
        return call(64, 0xa7d8, 0x44b22);
    case 0x44b22:
        slot_word(20);
        push_long(unit);
        return call(54, 0x47a5a, 0x44b2e);
    case 0x44b2e:
        CPU.a[7] += 4;
        cmp16(CPU.d[4], 23);
        return resume(38, CPU.z ? 0x44b38 : 0x44bc2);
    case 0x44b38:
        byte(0, m68k_read8(unit + OBJECT_TYPE));
        cmp8(CPU.d[0], 9);
        return resume(34, CPU.z ? 0x44b50 : 0x44b42);
    case 0x44b42:
        cmp8(CPU.d[0], 10);
        return resume(22, CPU.z ? 0x44b82 : 0x44b48);
    case 0x44b48:
        cmp8(CPU.d[0], 11);
        return resume(22, CPU.z ? 0x44bb4 : 0x44b4e);
    case 0x44b4e:
        return resume(10, 0x44bbc);
    case 0x44b50: case 0x44b82:
        slot_word(sx8(m68k_read8(unit + HOUSE)));
        push_word(m68k_read8(unit + TURRET_DIRECTION));
        word(0, m68k_read8(unit + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_word(m68k_read16(unit + 0x10));
        return call(122, pc == 0x44b50 ? 0x2ec66 : 0x2ec6c, pc + 34);
    case 0x44b72: case 0x44ba4:
        CPU.a[7] += 6;
        m68k_write8(unit + 7, m68k_read8(unit + 7) | 0x40);
        m68k_write8(CPU.a[2] + LINKED_UNIT, 9);
        flags_logic8(9);
        return resume(62, 0x44bc2);
    case 0x44bb4: case 0x44bbc: {
        uint8_t link = pc == 0x44bb4 ? 9 : 0xff;
        m68k_write8(CPU.a[2] + LINKED_UNIT, link);
        flags_logic8(link);
        return resume(pc == 0x44bb4 ? 26 : 16, 0x44bc2);
    }
    case 0x44bc2:
        test_word_bit(unit + 6, 0x20);
        return resume(38, CPU.z ? AFTER_SHOT : 0x44bce);
    case 0x44bce:
        m68k_write8(unit + 7, m68k_read8(unit + 7) & ~0x20);
        slot_word(3);
        push_long(unit);
        return call(72, 0x436a0, 0x44bde);
    case 0x44bde:
        CPU.a[7] += 4;
        return resume(16, AFTER_SHOT);
    default: abort();
    }
}

/* A successful attack reloads for twice the type delay plus a random
 * low bit. A paired shot alternates between that delay and five ticks. */
static uint32_t finish_attack(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case AFTER_SHOT:
        result(CPU.a[2]);
        return resume(14, CPU.z ? NO_SHOT : 0x44be4);
    case 0x44be4: {
        CPU.a[1] = m68k_read32(UNIT_TYPE_INFO);
        uint16_t delay = m68k_read16(CPU.a[1] + RELOAD);
        word(3, add16(delay, delay));
        m68k_write8(unit + FIRE_DELAY, CPU.d[3]);
        flags_logic16(CPU.d[5]);
        return resume(62, CPU.z ? 0x44c12 : 0x44bf8);
    }
    case 0x44bf8:
        m68k_write8(unit + 5, m68k_read8(unit + 5) ^ 0x10);
        test_word_bit(unit + OBJECT_FLAGS, 0x10);
        return resume(58, CPU.z ? 0x44c18 : 0x44c0a);
    case 0x44c0a:
        m68k_write8(unit + FIRE_DELAY, 5);
        flags_logic8(5);
        return resume(26, 0x44c18);
    case 0x44c12: {
        uint8_t flags = m68k_read8(unit + 5);
        CPU.z = !(flags & 0x10);
        m68k_write8(unit + 5, flags & ~0x10);
        return resume(22, 0x44c18);
    }
    case 0x44c18:
        return call(28, 0x4396, 0x44c1e);
    case 0x44c1e:
        byte(0, CPU.d[0] & 1);
        m68k_write8(unit + FIRE_DELAY, add8(m68k_read8(unit + FIRE_DELAY), CPU.d[0]));
        slot_long(unit);
        push_word(2);
        return call(78, 0x19b48, 0x44c32);
    case 0x44c32:
        CPU.a[7] += 10;
        result(1);
        return resume(34, FIRE_RETURN);
    case NO_SHOT:
        result(0);
        CPU.a[7] += 8;
        return resume(24, FIRE_RETURN);
    case FIRE_RETURN:
        for (int r = 3; r <= 7; r++) CPU.d[r] = restore();
        for (int r = 2; r <= 5; r++) CPU.a[r] = restore();
        return return_to_caller(100);
    default: abort();
    }
}

native_fn attack_lookup(uint32_t pc) {
    if (pc < 0x447e2 || pc > FIRE_RETURN) return NULL;
    if (pc <= 0x449a4) return check_aim;
    if (pc <= 0x44a18) return choose_weapon;
    if (pc <= 0x44ad8) return consume_target;
    if (pc < AFTER_SHOT) return launch_projectile;
    return finish_attack;
}
