/* $046BA6. Damage is a signed word. The third argument requests an
 * impact effect on nonlethal hits. D3 and D4 retain both through the
 * nested calls, while A2 and A3 hold the unit and its type record. */
#include "unit_internal.h"

enum { WORM = 25, DONE = 0x46f5e, PROTECT_PLAYER = 0xffc018 };

static uint32_t damage_unit(void) {
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x46ba6:
        save(CPU.a[3]);
        save(unit);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        word(3, m68k_read16(CPU.a[7] + 28));
        word(4, m68k_read16(CPU.a[7] + 30));
        /* The type lookup precedes even the null test. */
        CPU.a[3] = type_record(CPU.a[2]);
        result(CPU.a[2]);
        return resume(182, CPU.z ? DONE : 0x46bd0);
    case 0x46bd0:
        test_word_bit(unit + OBJECT_FLAGS, 2);
        return resume(38, CPU.z ? DONE : 0x46bde);
    case 0x46bde:
        flags_logic16(m68k_read16(PROTECT_PLAYER));
        return resume(26, CPU.z ? 0x46bf8 : 0x46be6);
    case 0x46be6:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x46bf4 : 0x46bf8);
    case 0x46bf4:
        return resume(10, DONE);
    case 0x46bf8:
        test_word_bit(CPU.a[3] + 0x38, 0x8000);
        return resume(38, CPU.z ? 0x46c04 : 0x46c0e);
    case 0x46c04:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x46c0e : DONE);
    case 0x46c0e:
        cmp16(CPU.d[3], m68k_read16(unit + HIT_POINTS));
        return resume(22, cond_gt() ? 0x46c1a : 0x46c14);
    case 0x46c14:
        m68k_write16(unit + HIT_POINTS, sub16(m68k_read16(unit + HIT_POINTS), CPU.d[3]));
        return resume(22, 0x46c20);
    case 0x46c1a:
        m68k_write16(unit + HIT_POINTS, 0);
        flags_logic16(0);
        return resume(16, 0x46c20);
    case 0x46c20:
        slot_word(0);
        push_long(unit);
        return call(54, 0x47a5a, 0x46c2c);
    case 0x46c2c:
        CPU.a[7] += 4;
        flags_logic16(m68k_read16(unit + HIT_POINTS));
        return resume(38, CPU.z ? 0x46c36 : 0x46d2a);
    case DONE:
        result(0);
        return resume(8, 0x46f60);
    case 0x46f60:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

static void impact_args(uint32_t unit) {
    CPU.d[0] = 0;
    slot_word(0);
    push_word(0);
    push_long(m68k_read32(unit + POSITION));
}

static uint32_t lethal_hit(void) {
    uint32_t unit = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case 0x46c36:
        slot_long(unit);
        return call(40, 0x49136, 0x46c3e);
    case 0x46c3e:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x46c46 : 0x46c78);
    case 0x46c46:
        slot_word(sx8(asr8(m68k_read8(unit + AMOUNT), 5)));
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        push_word(CPU.d[0]);
        return call(200, 0x1acc4, 0x46c76);
    case 0x46c76:
        CPU.a[7] += 2;
        return resume(16, 0x46c78);
    case 0x46c78:
        word(0, m68k_read16(CPU.a[3] + MOVEMENT_CLASS));
        cmp16(CPU.d[0], 1);
        return resume(34, CPU.z ? 0x46ca6 : 0x46c82);
    case 0x46c82: case 0x46c88: case 0x46c8e: {
        static const uint32_t targets[] = {0x46c96, 0x46ce6, 0x46cf6};
        unsigned index = (pc - 0x46c82) / 6;
        cmp16(CPU.d[0], 2 + index);
        return resume(22, CPU.z ? targets[index] : pc + 6);
    }
    case 0x46c94: case 0x46ce4:
        return resume(10, 0x46d0c);
    case 0x46c96: case 0x46ca6: case 0x46ce6: case 0x46cf6:
        impact_args(unit);
        push_word(pc == 0x46c96 ? 19 : pc == 0x46ce6 ? 1 : 3);
        if (pc == 0x46ca6) return call(94, 0xa934, 0x46cba);
        return resume(pc == 0x46cf6 ? 66 : 76, 0x46d04);
    case 0x46cba:
        /* Unlike the nonlethal path, this passes a sign-extended tile
         * index where the callee normally expects packed coordinates. */
        CPU.a[7] += 8;
        CPU.d[0] = sx16(position_tile(m68k_read32(unit + POSITION)));
        slot_long(CPU.d[0]);
        return call(184, 0x273ea, 0x46ce4);
    case 0x46d04:
        return call(28, 0xa934, 0x46d0a);
    case 0x46d0a:
        CPU.a[7] += 8;
        return resume(16, 0x46d0c);
    case 0x46d0c:
        slot_word(10);
        push_long(unit);
        return call(54, 0x436a0, 0x46d18);
    case 0x46d18:
        CPU.a[7] += 4;
        slot_word(m68k_read16(unit + 0x10));
        return call(60, 0x4362, 0x46d24);
    case 0x46d24:
        result(1);
        return resume(18, 0x46f60);
    default: abort();
    }
}
/* A nonlethal hit can interrupt action 8. Below half health,
 * infantry groups shrink and vehicles start their damage effect. */
static uint32_t surviving_hit(void) {
    uint32_t unit = CPU.a[2], type = CPU.a[3], pc = m68k_cur_block;
    switch (pc) {
    case 0x46d2a:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x46d64 : 0x46d2e);
    case 0x46d2e:
        impact_args(unit);
        cmp16(CPU.d[3], 25);
        return resume(74, cond_ge() ? 0x46d40 : 0x46d3e);
    case 0x46d3e:
        return resume(10, 0x46d42);
    case 0x46d40:
        result(1);
        return resume(8, 0x46d42);
    case 0x46d42:
        push_word(CPU.d[0]);
        return call(38, 0xa934, 0x46d4a);
    case 0x46d4a:
        CPU.a[7] += 8;
        cmp8(m68k_read8(unit + OBJECT_TYPE), 23);
        return resume(46, CPU.z ? 0x46d54 : 0x46d5a);
    case 0x46d54:
        flags_logic8(m68k_read8(unit + LINKED_UNIT));
        return resume(22, CPU.n ? 0x46d64 : 0x46d5a);
    case 0x46d5a:
        slot_long(m68k_read32(unit + POSITION));
        return call(52, 0x273ea, 0x46d64);
    case 0x46d64:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x46d90 : 0x46d72);
    case 0x46d72:
        cmp8(m68k_read8(unit + ACTION), 8);
        return resume(30, CPU.z ? 0x46d7a : 0x46d90);
    case 0x46d7a:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x46d90 : 0x46d82);
    case 0x46d82: case 0x46da6: case 0x46e6c:
        slot_word(pc == 0x46d82 ? 0 : pc == 0x46da6 ? 10 : 2);
        push_long(unit);
        return call(54, 0x436a0, pc + 12);
    case 0x46d8e: case 0x46db2: case 0x46e78:
        CPU.a[7] += 4;
        return resume(16, pc + 2);
    case 0x46d90:
        word(0, asr16(m68k_read16(type + MAX_HIT_POINTS), 1));
        cmp16(CPU.d[0], m68k_read16(unit + HIT_POINTS));
        return resume(48, cond_le() ? 0x46ea8 : 0x46d9e);
    case 0x46d9e:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x46da6 : 0x46db4);
    case 0x46db4:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 3);
        return resume(30, CPU.z ? 0x46dc6 : 0x46dbc);
    case 0x46dbc:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0x46dc6 : 0x46e7a);
    case 0x46dc6:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        push_long(m68k_read32(unit + POSITION));
        push_word(21);
        return call(92, 0xaeda, 0x46ddc);
    case 0x46ddc: {
        CPU.a[7] += 6;
        uint32_t house = sx8(m68k_read8(unit + HOUSE));
        uint32_t counts = m68k_read32(0x4aa06 + house * 4);
        CPU.d[2] = sx8(m68k_read8(unit + OBJECT_TYPE));
        CPU.d[0] = counts + CPU.d[2];
        CPU.a[0] = CPU.d[0];
        m68k_write8(CPU.a[0], m68k_read8(CPU.a[0]) - 1);
        m68k_write8(unit + OBJECT_TYPE, m68k_read8(unit + OBJECT_TYPE) + 2);
        uint32_t next = counts + sx8(m68k_read8(unit + OBJECT_TYPE));
        m68k_write8(next, m68k_read8(next) + 1);
        CPU.a[3] = type_record(unit);
        m68k_write16(unit + HIT_POINTS, m68k_read16(CPU.a[3] + MAX_HIT_POINTS));
        slot_long(unit);
        push_word(2);
        return call(346, 0x19b48, 0x46e36);
    }
    case 0x46e36:
        CPU.a[7] += 2;
        return call(44, 0x4396, 0x46e3e);
    case 0x46e3e: {
        CPU.d[0] &= 255;
        uint16_t twice = 2 * sx8(m68k_read8(unit + HOUSE));
        word(1, twice);
        CPU.a[1] = 0x6c752 + sx16(sub16(twice << 4, twice));
        CPU.d[2] = m68k_read16(CPU.a[1] + 4);
        cmp32(CPU.d[0], CPU.d[2]);
        return resume(122, cond_ge() ? 0x46e7a : 0x46e64);
    }
    case 0x46e64:
        cmp8(m68k_read8(unit + HOUSE), 4);
        return resume(30, CPU.z ? 0x46e7a : 0x46e6c);
    case 0x46e7a: case 0x46e82: case 0x46e8a:
        cmp16(m68k_read16(type + MOVEMENT_CLASS), pc == 0x46e7a ? 2 : pc == 0x46e82 ? 1 : 3);
        return resume(30, CPU.z ? 0x46e94 : pc == 0x46e8a ? DONE : pc + 8);
    case 0x46e94:
        m68k_write8(unit + 5, m68k_read8(unit + 5) | 8);
        CPU.d[0] = 0;
        m68k_write8(unit + 0x73, 0);
        m68k_write16(unit + 0x76, 0);
        flags_logic16(0);
        return resume(62, DONE);
    default: abort();
    }
}
/* A worm without a target gets up to ten attempts to pick sand
 * within [-8,7] on each axis. Even a valid last draw is discarded
 * when the retry counter reaches zero. */
static uint32_t worm_target(void) {
    switch (m68k_cur_block) {
    case 0x46ea8:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x46eb2 : DONE);
    case 0x46eb2:
        flags_logic16(m68k_read16(CPU.a[2] + ATTACK_TARGET));
        return resume(22, CPU.z ? 0x46eba : DONE);
    case 0x46eba:
        CPU.d[3] = 0;
        CPU.d[4] = 10;
        flags_logic32(10);
        return resume(26, 0x46f2e);
    case 0x46ec0:
        CPU.d[3] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        slot_word(15);
        push_word(0);
        return call(178, 0x437e, 0x46eec);
    case 0x46eec:
        CPU.a[7] += 2;
        CPU.d[0] = sx16(CPU.d[0]);
        push_long(CPU.d[0]);
        push_word(15);
        push_word(0);
        return call(90, 0x437e, 0x46f00);
    case 0x46f00:
        CPU.a[7] += 4;
        word(2, CPU.d[0]);
        CPU.d[0] = restore();
        word(0, (CPU.d[0] - 8) << 6);
        word(2, CPU.d[2] + CPU.d[0] - 8);
        word(3, add16(CPU.d[3], CPU.d[2]));
        slot_word(CPU.d[3]);
        return call(106, 0x5798, 0x46f18);
    case 0x46f18:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x46f28 : 0x46f1c);
    case 0x46f1c:
        slot_word(CPU.d[3]);
        return call(36, 0x57e6, 0x46f24);
    case 0x46f24:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x46f2a : 0x46f28);
    case 0x46f28:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x46f2a);
    case 0x46f2a:
        word(4, sub16(CPU.d[4], 1));
        return resume(18, CPU.z ? 0x46f32 : 0x46f2e);
    case 0x46f2e:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x46ec0 : 0x46f32);
    case 0x46f32:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? DONE : 0x46f36);
    case 0x46f36:
        slot_word(11);
        push_long(CPU.a[2]);
        return call(54, 0x436a0, 0x46f42);
    case 0x46f42:
        CPU.a[7] += 4;
        slot_word(3);
        push_word(CPU.d[3]);
        return call(66, 0x2e17c, 0x46f50);
    case 0x46f50:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_long(CPU.a[2]);
        return call(66, 0x47bcc, 0x46f5c);
    case 0x46f5c:
        CPU.a[7] += 4;
        return resume(16, DONE);
    default: abort();
    }
}

native_fn unit_damage_lookup(uint32_t pc) {
    if (pc < 0x46ba6 || pc > 0x46f60) return NULL;
    if (pc < 0x46c36 || pc >= DONE) return damage_unit;
    if (pc < 0x46d2a) return lethal_hit;
    if (pc < 0x46ea8) return surviving_hit;
    return worm_target;
}
