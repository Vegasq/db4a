/* $00A934. Apply a blast to nearby units, buildings and wall tiles,
 * trigger retaliation, then allocate an effect and select its sound.
 * D4 holds packed coordinates, D6 the tile, D7 the damage and D3 the
 * attacker handle. The iterator is local so nested queries are safe. */
#include "unit_internal.h"

enum {
    KIND = 8, CENTER = 10, STRENGTH = 14, ATTACKER = 16,
    SAVED = 36, TYPES = 40, RADIUS = 42, DELAY = 44, ITERATOR = 50
};

static uint32_t start_blast(void) {
    uint32_t frame = CPU.a[6];
    switch (m68k_cur_block) {
    case 0xa934: {
        save(frame);
        CPU.a[6] = frame = CPU.a[7];
        CPU.a[7] -= 56;
        uint32_t out = frame - SAVED;
        for (int i = 3; i <= 7; ++i, out += 4) m68k_write32(out, CPU.d[i]);
        for (int i = 2; i <= 5; ++i, out += 4) m68k_write32(out, CPU.a[i]);
        CPU.d[4] = m68k_read32(frame + CENTER);
        word(7, m68k_read16(frame + STRENGTH));
        word(3, m68k_read16(frame + ATTACKER));
        cmp16(m68k_read16(frame + KIND), 6);
        return resume(174, CPU.z ? 0xa952 : 0xa96e);
    }
    case 0xa952:
        /* Kind 6 reuses strength as a delay even when the attacker
         * test below suppresses the area damage. */
        m68k_write16(frame - DELAY, CPU.d[7]);
        slot_word(CPU.d[3]);
        return call(48, 0x2e38c, 0xa95e);
    case 0xa95e:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0xa96e : 0xa964);
    case 0xa964:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 11);
        return resume(30, CPU.z ? 0xa96e : 0xa96c);
    case 0xa96c:
        CPU.d[7] = 0;
        flags_logic32(0);
        return resume(8, 0xa96e);
    case 0xa96e:
        cmp16(m68k_read16(frame + KIND), 11);
        return resume(30, CPU.z ? 0xa976 : 0xa97a);
    case 0xa976: case 0xa97a:
        result(m68k_cur_block == 0xa976 ? 32 : 16);
        return resume(m68k_cur_block == 0xa976 ? 18 : 8, 0xa97c);
    case 0xa97c:
        m68k_write16(frame - RADIUS, CPU.d[0]);
        CPU.d[6] = position_tile(CPU.d[4]);
        flags_logic16(CPU.d[7]);
        return resume(126, CPU.z ? 0xabda : 0xa9a0);
    case 0xa9a0:
        CPU.d[0] = UINT32_MAX;
        slot_word(0xffff);
        push_word(0xffff);
        save(frame - ITERATOR);
        return call(78, 0x4321c, 0xa9b0);
    case 0xa9b0:
        CPU.a[7] += 6;
        CPU.a[3] = CPU.a[0];
        m68k_write32(frame - TYPES, UNIT_TYPES);
        flags_logic32(UNIT_TYPES);
        return resume(54, 0xabd4);
    default: abort();
    }
}

static uint32_t blast_type(uint32_t unit) {
    word(0, lsl16(sx8(m68k_read8(unit + OBJECT_TYPE)), 2));
    return m68k_read32(m68k_read32(CPU.a[6] - TYPES) + sx16(CPU.d[0]));
}

/* D5 is the approximate distance in sixteenths of a tile. Damage
 * halves for each four sixteenths. The shift is on a zero-extended
 * word in a long register, even for a strength with bit 15 set. */
static uint32_t blast_unit(void) {
    uint32_t frame = CPU.a[6], unit = CPU.a[3], attacker = CPU.a[4], team = CPU.a[5];
    switch (m68k_cur_block) {
    case 0xa9c0:
        CPU.a[2] = blast_type(unit);
        slot_long(m68k_read32(unit + POSITION));
        push_long(CPU.d[4]);
        return call(130, 0x115ce, 0xa9dc);
    case 0xa9dc:
        CPU.a[7] += 4;
        word(0, asr16(CPU.d[0], 4));
        word(5, CPU.d[0]);
        cmp16(CPU.d[5], m68k_read16(frame - RADIUS));
        return resume(56, cond_ge() ? 0xabc6 : 0xa9ea);
    case 0xa9ea:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0xa9f2 : 0xa9fa);
    case 0xa9f2:
        cmp16(m68k_read16(frame + KIND), 13);
        return resume(30, CPU.z ? 0xaa1a : 0xa9fa);
    case 0xa9fa:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 26);
        return resume(30, CPU.z ? 0xaa1a : 0xaa02);
    case 0xaa02:
        slot_word(0);
        word(5, asr16(CPU.d[5], 2));
        CPU.d[0] = asr32((uint16_t)CPU.d[7], CPU.d[5] & 63);
        push_word(CPU.d[0]);
        push_long(unit);
        return call(106, 0x46ba6, 0xaa18);
    case 0xaa18:
        CPU.a[7] += 6;
        return resume(16, 0xaa1a);
    case 0xaa1a:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0xabc6 : 0xaa2a);
    case 0xaa2a:
        slot_word(CPU.d[3]);
        return call(36, 0x2e38c, 0xaa32);
    case 0xaa32:
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(18, CPU.z ? 0xabc6 : 0xaa3a);
    case 0xaa3a:
        cmp32(attacker, unit);
        return resume(16, CPU.z ? 0xabc6 : 0xaa40);
    case 0xaa40:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        word(0, sx8(m68k_read8(attacker + HOUSE)));
        push_word(CPU.d[0]);
        return call(78, 0x23720, 0xaa56);
    case 0xaa56:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xaa5e : 0xabc6);
    case 0xaa5e:
        slot_long(unit);
        return call(40, 0x43672, 0xaa66);
    case 0xaa66:
        CPU.a[5] = CPU.a[0];
        result(CPU.a[5]);
        return resume(18, CPU.z ? 0xaac8 : 0xaa6c);
    case 0xaa6c:
        cmp16(m68k_read16(team + TEAM_ORDER), 1);
        return resume(30, CPU.z ? 0xaa74 : 0xaa8c);
    case 0xaa74:
        slot_long(unit);
        return call(40, 0x2e406, 0xaa7c);
    case 0xaa7c: case 0xab46:
        slot_word(11);
        push_long(unit);
        return call(54, 0x436a0, m68k_cur_block + 12);
    case 0xaa88:
        return resume(10, 0xabc4);
    case 0xaa8c: case 0xaa9c:
        slot_word(m68k_read16(team + TEAM_TARGET));
        return call(44, 0x2e38c, m68k_cur_block + 10);
    case 0xaa96:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0xabc6 : 0xaa9c);
    case 0xaaa6:
        CPU.a[1] = blast_type(CPU.a[0]);
        cmp16(m68k_read16(CPU.a[1] + PROJECTILE), 0xffff);
        return resume(94, CPU.z ? 0xaac0 : 0xabc6);
    case 0xaac0:
        m68k_write16(team + TEAM_TARGET, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(22, 0xabc6);
    default: abort();
    }
}
/* A lone harvester can move towards an attacker on foot. Armed
 * units keep an existing target if it is already within range. */
static uint32_t retaliate(void) {
    uint32_t unit = CPU.a[3];
    switch (m68k_cur_block) {
    case 0xaac8:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0xaad0 : 0xab0a);
    case 0xaad0:
        CPU.a[1] = blast_type(CPU.a[4]);
        flags_logic16(m68k_read16(CPU.a[1] + MOVEMENT_CLASS));
        return resume(86, CPU.z ? 0xaae6 : 0xab0a);
    case 0xaae6:
        flags_logic16(m68k_read16(unit + MOVE_TARGET));
        return resume(22, CPU.z ? 0xaaec : 0xab0a);
    case 0xaaec:
        cmp8(m68k_read8(unit + ACTION), 1);
        return resume(30, CPU.z ? 0xab02 : 0xaaf4);
    case 0xaaf4:
        slot_word(1);
        push_long(unit);
        return call(54, 0x436a0, 0xab00);
    case 0xab00:
        CPU.a[7] += 4;
        return resume(16, 0xab02);
    case 0xab02:
        m68k_write16(unit + MOVE_TARGET, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(22, 0xabc6);
    case 0xab0a:
        CPU.a[1] = blast_type(unit);
        cmp16(m68k_read16(CPU.a[1] + PROJECTILE), 0xffff);
        return resume(94, CPU.z ? 0xabc6 : 0xab24);
    case 0xab24:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0xab54 : 0xab32);
    case 0xab32:
        cmp8(m68k_read8(unit + ACTION), 3);
        return resume(30, CPU.z ? 0xab3a : 0xab54);
    case 0xab3a:
        CPU.d[0] = m68k_read16(unit + OBJECT_FLAGS);
        flags_logic16(CPU.d[0]);
        CPU.z = !(CPU.d[0] & 0x200);
        return resume(38, CPU.z ? 0xab54 : 0xab46);
    case 0xab52:
        CPU.a[7] += 4;
        return resume(16, 0xab54);
    case 0xab54:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0xabc6 : 0xab5c);
    case 0xab5c:
        flags_logic16(m68k_read16(unit + ATTACK_TARGET));
        return resume(22, CPU.z ? 0xab6a : 0xab62);
    case 0xab62:
        cmp8(m68k_read8(unit + ACTION), 11);
        return resume(30, CPU.z ? 0xab70 : 0xab6a);
    case 0xab6a:
        flags_logic16(m68k_read16(unit + ATTACK_TARGET));
        return resume(22, CPU.z ? 0xab70 : 0xabc6);
    case 0xab70:
        slot_word(m68k_read16(unit + ATTACK_TARGET));
        return call(44, 0x2e38c, 0xab7a);
    case 0xab7a:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0xabba : 0xab7e);
    case 0xab7e:
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        slot_word(CPU.d[0]);
        push_word(m68k_read16(unit + ATTACK_TARGET));
        return call(178, 0x2e1f6, 0xaba8);
    case 0xaba8:
        CPU.a[7] += 2;
        push_word(CPU.d[0]);
        return call(54, 0x114ec, 0xabb2);
    case 0xabb2:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], m68k_read16(CPU.a[2] + RANGE));
        return resume(38, cond_lt() ? 0xabc6 : 0xabba);
    case 0xabba:
        slot_word(CPU.d[3]);
        push_long(unit);
        return call(50, 0x47bcc, 0xabc4);
    case 0xabc4:
        CPU.a[7] += 4;
        return resume(16, 0xabc6);
    case 0xabc6:
        CPU.a[1] = CPU.a[6] - ITERATOR;
        slot_long(CPU.a[1]);
        return call(56, 0x43246, 0xabd2);
    case 0xabd2:
        CPU.a[3] = CPU.a[0];
        return resume(4, 0xabd4);
    case 0xabd4:
        result(unit);
        return resume(14, CPU.z ? 0xabda : 0xa9c0);
    default: abort();
    }
}
static uint32_t blast_structure(void) {
    uint32_t frame = CPU.a[6], building = CPU.a[2];
    switch (m68k_cur_block) {
    case 0xabda:
        flags_logic16(CPU.d[7]);
        return resume(14, CPU.z ? 0xac3e : 0xabde);
    case 0xabde:
        slot_word(CPU.d[6]);
        return call(36, 0x1a96e, 0xabe6);
    case 0xabe6:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0xac3e : 0xabec);
    case 0xabec:
        cmp16(m68k_read16(frame + KIND), 2);
        return resume(30, CPU.z ? 0xabf4 : 0xac20);
    case 0xabf4:
        CPU.a[0] = building_type(building);
        word(0, asr16(m68k_read16(CPU.a[0] + MAX_HIT_POINTS), 1));
        CPU.d[2] = add32(building, HIT_POINTS);
        CPU.a[0] = CPU.d[2];
        cmp16(CPU.d[0], m68k_read16(CPU.a[0]));
        return resume(144, cond_le() ? 0xac20 : 0xac1a);
    case 0xac1a:
        /* The new animation ID is written into the caller's slot. */
        m68k_write16(frame + KIND, 15);
        flags_logic16(15);
        return resume(16, 0xac20);
    case 0xac20:
        word(0, sx8(m68k_read8(building + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2365c, 0xac2e);
    case 0xac2e:
        slot_word(0);
        push_word(CPU.d[7]);
        push_long(building);
        return call(64, 0xf8d6, 0xac3c);
    case 0xac3c:
        CPU.a[7] += 6;
        return resume(16, 0xac3e);
    case 0xac3e:
        slot_word(CPU.d[6]);
        return call(36, 0x57e6, 0xac46);
    case 0xac46:
        cmp16(CPU.d[0], 11);
        return resume(22, CPU.z ? 0xac4e : 0xacf4);
    case 0xac4e:
        flags_logic16(CPU.d[7]);
        return resume(14, CPU.z ? 0xacf4 : 0xac54);
    case 0xac54:
        CPU.a[0] = m68k_read32(BUILDING_TYPES + 14 * 4);
        CPU.d[7] &= 0xffff;
        CPU.d[0] = sx16(m68k_read16(CPU.a[0] + MAX_HIT_POINTS));
        cmp32(CPU.d[7], CPU.d[0]);
        return resume(64, cond_ge() ? 0xac6e : 0xac6a);
    case 0xac6a: case 0xac6e: case 0xac94: case 0xac98: {
        uint32_t pc = m68k_cur_block;
        result(pc == 0xac6e || pc == 0xac98);
        return resume(CPU.d[0] ? 8 : 18, pc < 0xac70 ? 0xac70 : 0xac9a);
    }
    case 0xac70:
        move_word(3, CPU.d[0]);
        return resume(14, CPU.z ? 0xac74 : 0xac9c);
    case 0xac74:
        slot_word(CPU.d[7]);
        CPU.a[0] = m68k_read32(BUILDING_TYPES + 14 * 4);
        push_word(m68k_read16(CPU.a[0] + MAX_HIT_POINTS));
        return call(74, 0x199f6, 0xac86);
    case 0xac86:
        CPU.a[7] += 2;
        move_word(3, CPU.d[0]);
        return call(48, 0x4396, 0xac90);
    case 0xac90:
        cmp16(CPU.d[0], CPU.d[3]);
        return resume(14, cond_le() ? 0xac98 : 0xac94);
    case 0xac9a:
        move_word(3, CPU.d[0]);
        return resume(4, 0xac9c);
    case 0xac9c:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0xacf4 : 0xaca0);
    case 0xaca0:
        slot_word(CPU.d[6]);
        return call(36, 0x1b160, 0xaca8);
    case 0xaca8:
        slot_word(3);
        push_word(CPU.d[6]);
        return call(50, 0x2e17c, 0xacb4);
    case 0xacb4:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_word(0xffff);
        push_word(0xffff);
        CPU.d[0] = 0;
        push_long(0);
        return call(96, 0x4321c, 0xacc8);
    case 0xacc8:
        CPU.a[7] += 6;
        return resume(26, 0xacee);
    case 0xaccc: case 0xacd8: {
        unsigned field = m68k_cur_block == 0xaccc ? ATTACK_TARGET : MOVE_TARGET;
        cmp16(CPU.d[3], m68k_read16(CPU.a[2] + field));
        return resume(22, m68k_cur_block + (CPU.z ? 6 : 12));
    }
    case 0xacd2: case 0xacde:
        m68k_write16(CPU.a[2] + (m68k_cur_block == 0xacd2 ? ATTACK_TARGET : MOVE_TARGET), 0);
        flags_logic16(0);
        return resume(16, m68k_cur_block + 6);
    case 0xace4:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x43246, 0xacee);
    case 0xacee:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0xacf4 : 0xaccc);
    default: abort();
    }
}
static uint32_t finish_blast(void) {
    uint32_t frame = CPU.a[6], pc = m68k_cur_block;
    switch (pc) {
    case 0xacf4:
        cmp16(m68k_read16(frame + KIND), 6);
        return resume(30, CPU.z ? 0xacfc : 0xad1e);
    case 0xacfc:
        slot_word(m68k_read16(frame - DELAY));
        push_word(3);
        push_long(CPU.d[4]);
        push_word(m68k_read16(frame + KIND));
        return call(90, 0xaeda, 0xad10);
    case 0xad10:
        CPU.a[7] += 8;
        push_long(CPU.a[0]);
        return call(58, 0xaf64, 0xad1a);
    case 0xad1a:
        CPU.a[7] += 4;
        return resume(26, 0xad3e);
    case 0xad1e:
        cmp16(m68k_read16(frame + KIND), 19);
        return resume(30, CPU.z ? 0xad2c : 0xad26);
    case 0xad26: case 0xad2c:
        slot_word(pc == 0xad26 ? 3 : 0);
        return resume(pc == 0xad26 ? 22 : 12, 0xad30);
    case 0xad30:
        push_long(CPU.d[4]);
        push_word(m68k_read16(frame + KIND));
        return call(60, 0xaeda, 0xad3c);
    case 0xad3c:
        CPU.a[7] += 6;
        return resume(16, 0xad3e);
    case 0xad3e:
        CPU.d[0] = sub32(sx16(m68k_read16(frame + KIND)), 1);
        return resume(42, CPU.n ? 0xadb4 : 0xad48);
    case 0xad48:
        cmp32(CPU.d[0], 18);
        return resume(32, cond_gt() ? 0xadb4 : 0xad50);
    case 0xad50:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0xad5a + CPU.d[0]));
        return resume(40, 0xad5a + sx16(CPU.d[0]));
    case 0xad80: case 0xad86: case 0xad8c: case 0xad92: case 0xad98:
    case 0xad9e: case 0xada4: case 0xadaa: {
        static const uint8_t sound[] = {41, 50, 49, 56, 57, 63, 51, 57};
        slot_word(sound[(pc - 0xad80) / 6]);
        return resume(pc == 0xadaa ? 12 : 22, 0xadae);
    }
    case 0xadae:
        return call(28, 0xa7d8, 0xadb4);
    case 0xadb4: {
        uint32_t in = frame - SAVED;
        for (int i = 3; i <= 7; ++i, in += 4) CPU.d[i] = m68k_read32(in);
        for (int i = 2; i <= 5; ++i, in += 4) CPU.a[i] = m68k_read32(in);
        CPU.a[7] = frame;
        CPU.a[6] = restore();
        return return_to_caller(112);
    }
    default: abort();
    }
}

native_fn blast_lookup(uint32_t pc) {
    if (pc < 0xa934 || pc > 0xadb4) return NULL;
    if (pc < 0xa9c0) return start_blast;
    if (pc < 0xaac8 || pc == 0xab46) return blast_unit;
    if (pc < 0xabda) return retaliate;
    if (pc < 0xacf4) return blast_structure;
    return finish_blast;
}
