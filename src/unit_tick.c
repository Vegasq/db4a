/* $043784. Six independent deadlines govern each pass over the active
 * unit list. The CPU registers keep the due flags across every call,
 * including any EMC instructions dispatched by this routine. */
#include "unit_internal.h"

enum {
    NOW = 0xffc598, MOVE_AT = 0xffde98, TURN_AT = 0xffde94, AIM_AT = 0xffde90,
    SCRIPT_AT = 0xffde8c, FRAME_AT = 0xffde88, DEVIATION_AT = 0xffde84,
    STOP_PASS = 0xffc02c, ORDERS = 0xffc348, SCRIPT_HOUSE = 0xffc204,
    BUDGET = 0xffc200, SCRIPT = 0x16, DELAY = 0x14, FRAME = 0x73,
    FRAME_DELAY = 0x76, CURSOR = 48
};

/* MOVE, TURN and AIM use unsigned comparisons. SCRIPT, FRAME and
 * DEVIATION use signed comparisons at the same 32-bit clock value. */
static bool pending(uint32_t deadline) {
    CPU.d[0] = m68k_read32(NOW);
    cmp32(CPU.d[0], m68k_read32(deadline));
    return deadline >= AIM_AT ? CPU.c : cond_lt();
}

static void schedule(uint32_t deadline, unsigned interval) {
    CPU.d[0] = add32(CPU.d[0], interval);
    m68k_write32(deadline, CPU.d[0]);
    flags_logic32(CPU.d[0]);
}

static uint32_t timers(void) {
    uint32_t frame = CPU.a[6];
    switch (m68k_cur_block) {
    case 0x43784:
        save(frame);
        CPU.a[6] = frame = CPU.a[7];
        CPU.a[7] -= 52;
        for (int i = 3; i <= 7; ++i) m68k_write32(frame - 36 + (i-3)*4, CPU.d[i]);
        for (int i = 2; i <= 5; ++i) m68k_write32(frame - 16 + (i-2)*4, CPU.a[i]);
        for (int i = 4; i <= 7; ++i) CPU.d[i] = 0;
        CPU.a[4] = CPU.a[5] = 0;
        return resume(192, pending(MOVE_AT) ? 0x437b2 : 0x437a8);
    case 0x437a8:
        schedule(MOVE_AT, 3);
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(44, 0x437b2);
    case 0x437b2:
        return resume(52, pending(TURN_AT) ? 0x437ca : 0x437c0);
    case 0x437c0:
        schedule(TURN_AT, 2);
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(44, 0x437ca);
    case 0x437ca:
        return resume(52, pending(AIM_AT) ? 0x437e8 : 0x437d8);
    case 0x437d8:
        CPU.a[5] = 1;
        schedule(AIM_AT, 20);
        return resume(52, 0x437e8);
    case 0x437e8:
        return resume(52, pending(SCRIPT_AT) ? 0x43800 : 0x437f6);
    case 0x437f6:
        CPU.d[6] = 1;
        schedule(SCRIPT_AT, 5);
        return resume(44, 0x43800);
    case 0x43800:
        return resume(52, pending(FRAME_AT) ? 0x43818 : 0x4380e);
    case 0x4380e:
        CPU.d[7] = 1;
        schedule(FRAME_AT, 5);
        return resume(44, 0x43818);
    case 0x43818:
        return resume(52, pending(DEVIATION_AT) ? 0x43836 : 0x43826);
    case 0x43826:
        CPU.a[4] = 1;
        schedule(DEVIATION_AT, 60);
        return resume(52, 0x43836);
    case 0x43836:
        CPU.d[0] = UINT32_MAX;
        slot_word(0xffff);
        push_word(0xffff);
        save(frame - CURSOR);
        return call(78, 0x4321c, 0x43846);
    case 0x43846:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        return resume(30, 0x43cdc);
    default: abort();
    }
}

static void clear_bit(uint32_t address, unsigned bit) {
    uint8_t flags = m68k_read8(address);
    CPU.z = !(flags & bit);
    m68k_write8(address, flags & ~bit);
}

static uint32_t select_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2];
    switch (pc) {
    case 0x4384e:
        m68k_write32(CURRENT_UNIT, unit);
        cmp8(m68k_read8(unit + OBJECT_TYPE), 26);
        return resume(50, CPU.z ? 0x4385c : 0x43894);
    case 0x4385c:
        test_word_bit(unit + OBJECT_FLAGS2, 0x200);
        return resume(38, CPU.z ? 0x43894 : 0x43868);
    case 0x43868:
        flags_logic16(m68k_read16(ORDERS));
        return resume(26, CPU.z ? 0x4388e : 0x43870);
    case 0x43870:
        CPU.a[0] = CPU.a[6] - CURSOR;
        slot_long(CPU.a[0]);
        return call(56, 0x43246, 0x4387c);
    case 0x4387c:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x43882 : 0x43886);
    case 0x43882:
        return resume(10, 0x43ce2);
    case 0x43886:
        m68k_write32(CURRENT_UNIT, unit);
        flags_logic32(unit);
        return resume(30, 0x43894);
    case 0x4388e:
        clear_bit(unit + OBJECT_FLAGS2, 2);
        return resume(22, 0x43894);
    case 0x43894:
        cmp8(m68k_read8(unit + HOUSE), 3);
        return resume(30, CPU.z ? 0x4389c : 0x4390a);
    case 0x4389c: case 0x438bc: {
        bool first = pc == 0x4389c;
        cmp8(m68k_read8(unit + OBJECT_TYPE), first ? 3 : 5);
        return resume(30, CPU.z ? pc + 8 : first ? 0x438bc : 0x4390a);
    }
    case 0x438a4: case 0x438c4: {
        unsigned reg = pc == 0x438a4 ? 0 : 1;
        CPU.a[reg] = m68k_read32(UNIT_TYPES + (reg ? 20 : 12));
        uint32_t max = sx16(m68k_read16(CPU.a[reg] + MAX_HIT_POINTS));
        CPU.d[0] = add32(max, max);
        CPU.d[2] = sx16(m68k_read16(unit + HIT_POINTS));
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(76, cond_lt() ? 0x438dc : reg ? 0x4390a : 0x438bc);
    }
    case 0x438dc:
        cmp8(m68k_read8(unit + ACTION), 11);
        return resume(30, CPU.z ? 0x4390a : 0x438e4);
    case 0x438e4:
        slot_word(11);
        push_long(unit);
        return call(50, 0x436a0, 0x438ee);
    case 0x438ee:
        CPU.a[7] += 4;
        slot_word(4);
        push_long(unit);
        return call(70, 0x48f00, 0x438fc);
    case 0x438fc:
        CPU.a[7] += 4;
        slot_word(CPU.d[0]);
        push_long(unit);
        return call(66, 0x47bcc, 0x43908);
    case 0x43908:
        CPU.a[7] += 4;
        return resume(16, 0x4390a);
    case 0x4390a:
        test_word_bit(unit + OBJECT_FLAGS2, 0x800);
        return resume(38, CPU.z ? 0x4392c : 0x43916);
    case 0x43916:
        CPU.a[1] = unit + POSITION;
        slot_long(CPU.a[1]);
        return call(56, 0xa786, 0x43922);
    case 0x43922:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x43926 : 0x4392c);
    case 0x43926:
        clear_bit(unit + OBJECT_FLAGS2, 8);
        return resume(22, 0x4392c);
    case 0x4392c:
        test_word_bit(unit + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0x4393a : 0x43cc4);
    case 0x4393a:
        m68k_write32(SCRIPT_OBJECT, unit);
        CPU.a[3] = type_record(unit);
        m68k_write32(UNIT_TYPE_INFO, CPU.a[3]);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        return call(160, 0x2291e, 0x43966);
    default: abort();
    }
}
/* Target tracking and motion. The turret uses the target's position.
 * An airborne projectile follows a live air target when available,
 * otherwise it continues toward its stored destination. */
static uint32_t motion(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x43966:
        m68k_write32(SCRIPT_HOUSE, CPU.a[0]);
        move_word(0, CPU.a[5]);
        return resume(34, CPU.z ? 0x439be : 0x43970);
    case 0x43970:
        flags_logic16(m68k_read16(unit + ATTACK_TARGET));
        return resume(22, CPU.z ? 0x439be : 0x43976);
    case 0x43976:
        test_word_bit(info + TYPE_FLAGS, TURRET_FLAG);
        return resume(38, CPU.z ? 0x439be : 0x43982);
    case 0x43982: case 0x43a2a:
        if (pc == 0x43a2a) CPU.d[0] = 0;
        slot_word(pc == 0x43982);
        push_word(0);
        push_word(m68k_read16(unit + ATTACK_TARGET));
        return call(72, 0x2e256, pc == 0x43982 ? 0x43994 : 0x43a3a);
    case 0x43994:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        push_long(m68k_read32(unit + POSITION));
        return call(84, 0x115f4, 0x439a2);
    case 0x439a2: case 0x43a54:
        CPU.a[7] += 8;
        push_word(CPU.d[0]);
        push_long(unit);
        return call(68, 0x47e1c, pc + 12);
    case 0x439ae:
        CPU.a[7] += 8;
        slot_long(unit);
        return call(56, 0x1220c, 0x439b8);
    case 0x439b8: case 0x43a9a:
        clear_bit(unit + 7, 64);
        return resume(22, pc + 6);
    case 0x439be:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x43a66 : 0x439c4);
    case 0x439c4:
        slot_long(unit);
        return call(40, 0x47fba, 0x439cc);
    case 0x439cc:
        flags_logic8(m68k_read8(unit + FIRE_DELAY));
        return resume(22, CPU.z ? 0x43a66 : 0x439d4);
    case 0x439d4:
        cmp16(m68k_read16(info + MOVEMENT_CLASS), 4);
        return resume(30, CPU.z ? 0x439de : 0x43a62);
    case 0x439de:
        test_word_bit(info + 0x38, 0x8000);
        return resume(38, CPU.z ? 0x439ea : 0x43a62);
    case 0x439ea:
        compare_kind(m68k_read16(unit + ATTACK_TARGET), 1);
        return resume(92, CPU.z ? 0x43a04 : 0x43a40);
    case 0x43a04:
        slot_word(m68k_read16(unit + ATTACK_TARGET));
        return call(44, 0x2e38c, 0x43a0e);
    case 0x43a0e:
        CPU.a[1] = CPU.a[0];
        CPU.a[0] = type_record(CPU.a[1]);
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(102, CPU.z ? 0x43a2a : 0x43a40);
    case 0x43a3a:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        return resume(40, 0x43a4a);
    case 0x43a40:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        push_long(m68k_read32(unit + DESTINATION));
        return resume(52, 0x43a4a);
    case 0x43a4a:
        push_long(m68k_read32(unit + POSITION));
        return call(54, 0x115f4, 0x43a54);
    case 0x43a60:
        CPU.a[7] += 8;
        return resume(16, 0x43a62);
    case 0x43a62:
        m68k_write8(unit + FIRE_DELAY, sub8(m68k_read8(unit + FIRE_DELAY), 1));
        return resume(16, 0x43a66);
    case 0x43a66:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x43aa0 : 0x43a6a);
    case 0x43a6a: case 0x43a84:
        slot_word(pc == 0x43a84);
        push_long(unit);
        return call(54, 0x47e94, pc + 12);
    case 0x43a76:
        CPU.a[7] += 4;
        test_word_bit(info + TYPE_FLAGS, TURRET_FLAG);
        return resume(54, CPU.z ? 0x43a92 : 0x43a84);
    case 0x43a90: case 0x43ab0:
        CPU.a[7] += 4;
        return resume(16, pc + 2);
    case 0x43a92:
        slot_long(unit);
        return call(40, 0x1220c, 0x43a9a);
    case 0x43aa0:
        move_word(0, CPU.a[4]);
        return resume(14, CPU.z ? 0x43ab2 : 0x43aa4);
    case 0x43aa4:
        slot_word(1);
        push_long(unit);
        return call(54, 0x47a5a, 0x43ab0);
    case 0x43ab2:
        cmp16(m68k_read16(info + MOVEMENT_CLASS), 4);
        return resume(30, CPU.z ? 0x43af2 : 0x43aba);
    case 0x43aba:
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        slot_word(CPU.d[0]);
        return call(160, 0x1a8d8, 0x43ae0);
    case 0x43ae0:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x43ae4 : 0x43af2);
    case 0x43ae4:
        slot_long(unit);
        push_word(1);
        return call(54, 0x19b48, 0x43af0);
    case 0x43af0:
        CPU.a[7] += 2;
        return resume(16, 0x43af2);
    default: abort();
    }
}

/* A negative foot frame freezes walking animation. The harvester
 * uses its own three-frame cycle on the two spice terrain classes. */
static uint32_t animate(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x43af2:
        flags_logic16(CPU.d[7]);
        return resume(14, CPU.z ? 0x43bd0 : 0x43af8);
    case 0x43af8:
        flags_logic16(m68k_read16(unit + FRAME_DELAY));
        return resume(22, CPU.z ? 0x43b00 : 0x43bcc);
    case 0x43b00:
        flags_logic16(m68k_read16(info + MOVEMENT_CLASS));
        return resume(22, CPU.z ? 0x43b06 : 0x43b2a);
    case 0x43b06:
        flags_logic8(m68k_read8(unit + SPEED));
        return resume(22, CPU.z ? 0x43b2a : 0x43b0c);
    case 0x43b0c:
        flags_logic8(m68k_read8(unit + FRAME));
        return resume(22, CPU.n ? 0x43b2a : 0x43b12);
    case 0x43b12: {
        uint8_t value = m68k_read8(unit + FRAME) & 63;
        m68k_write8(unit + FRAME, add8(value, 1));
        int period = (int16_t)m68k_read16(info + 0x40);
        CPU.d[0] = ((uint32_t)(period % 5) << 16) | (uint16_t)(period / 5);
        flags_logic16(CPU.d[0]);
        m68k_write16(unit + FRAME_DELAY, CPU.d[0]);
        return resume(226, 0x43b2a);
    }
    case 0x43b2a:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x43b34 : 0x43bd0);
    case 0x43b34:
        test_word_bit(unit + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0x43b42 : 0x43bd0);
    case 0x43b42:
        cmp8(m68k_read8(unit + ACTION), 5);
        return resume(30, CPU.z ? 0x43b4a : 0x43bc0);
    case 0x43b4a:
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        slot_word(CPU.d[0]);
        return call(160, 0x57e6, 0x43b70);
    case 0x43b70:
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 8);
        return resume(26, CPU.z ? 0x43b7e : 0x43b78);
    case 0x43b78:
        cmp16(CPU.d[3], 9);
        return resume(22, CPU.z ? 0x43b7e : 0x43bb4);
    case 0x43b7e:
        m68k_write8(unit + FRAME, add8(m68k_read8(unit + FRAME), 1));
        cmp8(m68k_read8(unit + FRAME), 2);
        return resume(46, cond_le() ? 0x43b90 : 0x43b8a);
    case 0x43b8a:
        m68k_write8(unit + FRAME, 0);
        flags_logic8(0);
        return resume(16, 0x43b90);
    case 0x43b90:
        word(0, sx8(m68k_read8(unit + FRAME)));
        slot_word(CPU.d[0]);
        word(0, m68k_read8(unit + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_word(m68k_read16(unit + HARVEST_EFFECT));
        return call(96, 0x9678, 0x43baa);
    case 0x43baa:
        CPU.a[7] += 4;
        m68k_write16(unit + FRAME_DELAY, 1);
        flags_logic16(1);
        return resume(42, 0x43bd0);
    case 0x43bb4: case 0x43bc0:
        slot_word(m68k_read16(unit + HARVEST_EFFECT));
        return call(44, 0x4362, pc + 10);
    case 0x43bbe: case 0x43bca:
        return resume(10, 0x43bd0);
    case 0x43bcc:
        m68k_write16(unit + FRAME_DELAY, sub16(m68k_read16(unit + FRAME_DELAY), 1));
        return resume(16, 0x43bd0);
    default: abort();
    }
}
/* The initial counter is 48 on screen or with type flag 11, 16
 * elsewhere. Testing the old counter for a negative value includes
 * zero, allowing 49 or 17 instructions and leaving -2 in RAM. */
static uint32_t scripts(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x43bd0:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x43c4e : 0x43bd4);
    case 0x43bd4:
        flags_logic16(m68k_read16(unit + DELAY));
        return resume(22, CPU.z ? 0x43bda : 0x43c4a);
    case 0x43bda: case 0x43c22:
        CPU.a[1] = unit + SCRIPT;
        slot_long(CPU.a[1]);
        return call(56, pc == 0x43bda ? 0x16edc : 0x16ef0, pc + 12);
    case 0x43be6: case 0x43c2e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x43c4e : pc + 4);
    case 0x43bea:
        test_word_bit(info + TYPE_FLAGS, 0x800);
        return resume(38, CPU.z ? 0x43bf6 : 0x43c04);
    case 0x43bf6:
        slot_long(m68k_read32(unit + POSITION));
        return call(52, 0x5de6, 0x43c00);
    case 0x43c00:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x43c0e : 0x43c04);
    case 0x43c04: case 0x43c0e: {
        uint16_t limit = pc == 0x43c04 ? 48 : 16;
        m68k_write16(BUDGET, limit);
        flags_logic16(limit);
        return resume(pc == 0x43c04 ? 30 : 20, 0x43c16);
    }
    case 0x43c16:
        move_word(0, m68k_read16(PLAYER_HOUSE));
        m68k_write16(unit + 0x28, CPU.d[0]);
        return resume(38, 0x43c32);
    case 0x43c32: {
        uint16_t old = m68k_read16(BUDGET);
        m68k_write16(BUDGET, sub16(old, 1));
        move_word(0, old);
        return resume(50, CPU.n ? 0x43c4e : 0x43c42);
    }
    case 0x43c42:
        flags_logic16(m68k_read16(unit + DELAY));
        return resume(22, CPU.z ? 0x43c22 : 0x43c48);
    case 0x43c48:
        return resume(10, 0x43c4e);
    case 0x43c4a:
        m68k_write16(unit + DELAY, sub16(m68k_read16(unit + DELAY), 1));
        return resume(16, 0x43c4e);
    default: abort();
    }
}

static uint32_t finish_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2];
    switch (pc) {
    case 0x43c4e:
        cmp8(m68k_read8(unit + PENDING_ACTION), 255);
        return resume(30, CPU.z ? 0x43c72 : 0x43c56);
    case 0x43c56:
        flags_logic32(m68k_read32(unit + DESTINATION));
        return resume(26, CPU.z ? 0x43c5c : 0x43c72);
    case 0x43c5c:
        word(0, sx8(m68k_read8(unit + PENDING_ACTION)));
        slot_word(CPU.d[0]);
        push_long(unit);
        return call(62, 0x436a0, 0x43c6a);
    case 0x43c6a:
        CPU.a[7] += 4;
        m68k_write8(unit + PENDING_ACTION, 255);
        flags_logic8(255);
        return resume(32, 0x43c72);
    case 0x43c72:
        test_word_bit(unit + OBJECT_FLAGS2, 128);
        return resume(38, CPU.z ? 0x43cc4 : 0x43c7e);
    case 0x43c7e:
        CPU.a[1] = unit + POSITION;
        slot_long(CPU.a[1]);
        return call(56, 0xa786, 0x43c8a);
    case 0x43c8a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x43c8e : 0x43cc4);
    case 0x43c8e:
        clear_bit(unit + 7, 128);
        cmp8(m68k_read8(unit + OBJECT_TYPE), 17);
        return resume(52, CPU.z ? 0x43c9c : 0x43cb0);
    case 0x43c9c:
        return call(28, 0x45f86, 0x43ca2);
    case 0x43ca2:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x43ca6 : 0x43cb0);
    case 0x43ca6:
        slot_word(47);
        return call(40, 0xa7d8, 0x43cb0);
    case 0x43cb0:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 11);
        return resume(30, CPU.z ? 0x43cb8 : 0x43cc4);
    case 0x43cb8:
        slot_word(10);
        push_long(unit);
        return call(50, 0x436a0, 0x43cc2);
    case 0x43cc2:
        CPU.a[7] += 4;
        return resume(16, 0x43cc4);
    case 0x43cc4:
        CPU.a[1] = CPU.a[6] - CURSOR;
        slot_long(CPU.a[1]);
        return call(56, 0x43246, 0x43cd0);
    case 0x43cd0:
        CPU.a[2] = CPU.a[0];
        flags_logic16(m68k_read16(STOP_PASS));
        return resume(30, CPU.z ? 0x43cdc : 0x43cda);
    case 0x43cda:
        CPU.a[2] = 0;
        return resume(8, 0x43cdc);
    case 0x43cdc:
        result(unit);
        return resume(14, CPU.z ? 0x43ce2 : 0x4384e);
    case 0x43ce2: {
        uint32_t frame = CPU.a[6];
        for (int i = 3; i <= 7; ++i) CPU.d[i] = m68k_read32(frame - 36 + (i-3)*4);
        for (int i = 2; i <= 5; ++i) CPU.a[i] = m68k_read32(frame - 16 + (i-2)*4);
        CPU.a[7] = frame;
        CPU.a[6] = restore();
        return return_to_caller(112);
    }
    default: abort();
    }
}

native_fn unit_tick_lookup(uint32_t pc) {
    if (pc < 0x43784 || pc > 0x43ce2) return NULL;
    if (pc < 0x4384e) return timers;
    if (pc < 0x43966) return select_unit;
    if (pc < 0x43af2) return motion;
    if (pc < 0x43bd0) return animate;
    if (pc < 0x43c4e) return scripts;
    return finish_unit;
}
