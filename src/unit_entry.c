/* $048802. A unit entering a building leaves the map first. Friendly
 * buildings chain their occupants. A hostile unit can damage the
 * building or take it over when it is below one quarter strength. */
#include "unit_internal.h"

enum {
    REFINERY = 12, REPAIR = 13, SABOTEUR = 6, SPRITE = 0x10,
    REPAIR_TIME = 0x56, BUILD_TIME = 0x18, HOME_HOUSE = 0x74,
    TYPE_COUNTS = 0x4aa06, BUILDING_COUNTS = 0x4a9f2, OWNED_TYPES = 0xe,
    CANDIDATE = 0x60, UNIT_NODE = 0x4c, PRODUCTION_TYPE = 0x52
};

static void signed_arg(uint32_t addr) {
    word(0, sx8(m68k_read8(addr)));
    slot_word(CPU.d[0]);
}

static uint32_t enter(void) {
    uint32_t unit = CPU.a[2], building = CPU.a[3], type = CPU.a[4];
    switch (m68k_cur_block) {
    case 0x48802:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[3]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CPU.a[7] + 32);
        CPU.a[3] = m68k_read32(CPU.a[7] + 36);
        result(CPU.a[2]);
        return resume(114, CPU.z ? 0x48d1c : 0x48816);
    case 0x48816:
        result(building);
        return resume(14, CPU.z ? 0x4881a : 0x4881e);
    case 0x4881a: case 0x4885e: case 0x489b4:
        return resume(10, 0x48d1c);
    case 0x4881e:
        cmp32(unit, m68k_read32(SELECTED_UNIT));
        return resume(32, CPU.z ? 0x48826 : 0x48834);
    case 0x48826:
        return call(28, 0x4c58, 0x4882c);
    case 0x4882c:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return resume(28, 0x48834);
    case 0x48834:
        CPU.a[4] = building_type(building);
        test_word_bit(unit + OBJECT_FLAGS, 2);
        return resume(106, CPU.z ? 0x48858 : 0x48852);
    case 0x48852:
        flags_logic16(m68k_read16(building + HIT_POINTS));
        return resume(22, CPU.z ? 0x48858 : 0x48862);
    case 0x48858:
        slot_long(unit);
        return call(36, 0x4706a, 0x4885e);
    case 0x48862:
        byte(0, m68k_read8(building + VISIBILITY));
        m68k_write8(unit + VISIBILITY, m68k_read8(unit + VISIBILITY) | CPU.d[0]);
        slot_long(unit);
        return call(60, 0x4869c, 0x48870);
    case 0x48870:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x48878 : 0x4887e);
    case 0x48878: {
        uint16_t target = m68k_read16(unit + ATTACK_TARGET);
        m68k_write16(building + 0x4e, target);
        flags_logic16(target);
        return resume(20, 0x4887e);
    }
    case 0x4887e:
        signed_arg(unit + HOUSE);
        word(0, sx8(m68k_read8(building + HOUSE)));
        push_word(CPU.d[0]);
        return call(78, 0x23720, 0x48894);
    case 0x48894:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x4898c : 0x4889c);
    case 0x4889c:
        test_word_bit(type + TYPE_FLAGS, 16);
        return resume(38, CPU.z ? 0x488ae : 0x488a8);
    case 0x488a8: case 0x488ae: {
        bool busy = m68k_cur_block == 0x488a8;
        slot_word(busy ? 2 : 1);
        return resume(busy ? 22 : 12, 0x488b2);
    }
    case 0x488b2:
        push_long(building);
        return call(42, 0xfa0e, 0x488ba);
    case 0x488ba:
        CPU.a[7] += 4;
        cmp8(m68k_read8(building + OBJECT_TYPE), REPAIR);
        return resume(46, CPU.z ? 0x488c4 : 0x48932);
    case 0x488c4:
        CPU.a[4] = type_record(unit);
        CPU.d[0] = sx16(m68k_read16(CPU.a[4] + MAX_HIT_POINTS));
        CPU.d[2] = sx16(m68k_read16(unit + HIT_POINTS));
        result(sub32(CPU.d[0], CPU.d[2]));
        slot_word(CPU.d[0]);
        push_word(m68k_read16(CPU.a[4] + MAX_HIT_POINTS));
        return call(162, 0x199f6, 0x488f0);
    case 0x488f0:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        CPU.d[0] = lsl32(sx16(m68k_read16(type + BUILD_TIME)), 6);
        push_word(CPU.d[0]);
        return call(94, 0x199d8, 0x48904);
    case 0x48904:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 1);
        return resume(42, cond_ls() ? 0x48914 : 0x4890e);
    case 0x4890e:
        CPU.d[0] = (uint16_t)CPU.d[3];
        flags_logic16(CPU.d[0]);
        return resume(22, 0x48916);
    case 0x48914:
        result(1);
        return resume(8, 0x48916);
    case 0x48916:
        m68k_write16(building + REPAIR_TIME, CPU.d[0]);
        m68k_write16(unit + ATTACK_TARGET, m68k_read16(building + REPAIR_TIME));
        m68k_write16(unit + HIT_POINTS, m68k_read16(type + MAX_HIT_POINTS));
        m68k_write8(unit + 5, m68k_read8(unit + 5) & ~8);
        m68k_write8(unit + 0x73, 0);
        flags_logic8(0);
        return resume(90, 0x48932);
    case 0x48932:
        cmp8(m68k_read8(building + OBJECT_TYPE), REFINERY);
        return resume(30, CPU.z ? 0x4893a : 0x4896e);
    case 0x4893a:
        m68k_write16(unit + BODY_TURN, 0);
        m68k_write8(unit + BODY_DIRECTION, 128);
        slot_long(unit);
        return call(88, 0x1220c, 0x48954);
    case 0x48954:
        CPU.d[0] = add32(m68k_read32(building + POSITION), 0x01800280);
        m68k_write32(unit + POSITION, CPU.d[0]);
        slot_word(m68k_read16(unit + SPRITE));
        return call(100, 0x43d6, 0x4896c);
    case 0x4896c:
        return resume(10, 0x4897c);
    case 0x4896e:
        CPU.d[0] = add32(m68k_read32(building + POSITION), 0x01000100);
        m68k_write32(unit + POSITION, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(56, 0x4897c);
    case 0x4897c:
        m68k_write8(unit + LINKED_UNIT, m68k_read8(building + LINKED_UNIT));
        word(0, m68k_read16(unit));
        m68k_write8(building + LINKED_UNIT, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(50, 0x48d1c);
    case 0x4898c:
        cmp8(m68k_read8(unit + OBJECT_TYPE), SABOTEUR);
        return resume(30, CPU.z ? 0x48994 : 0x489b8);
    case 0x48994:
        slot_word(0);
        push_word(500);
        push_long(m68k_read32(unit + POSITION));
        push_word(4);
        return call(94, 0xa934, 0x489aa);
    case 0x489aa:
        CPU.a[7] += 8;
        slot_long(unit);
        return call(56, 0x434fc, 0x489b4);
    case 0x489b8:
        word(0, asr16(m68k_read16(type + MAX_HIT_POINTS), 2));
        cmp16(CPU.d[0], m68k_read16(building + HIT_POINTS));
        return resume(48, cond_le() ? 0x48c76 : 0x489c6);
    default: abort();
    }
}
/* Transferring the contents of a refinery or repair facility also
 * requires changing each occupant's counters, list and sprite palette. */
static void unit_counter(uint32_t owner, uint32_t occupant, bool add) {
    CPU.d[0] = lsl32(sx8(m68k_read8(owner + HOUSE)), 2);
    CPU.a[4] = m68k_read32(m68k_read32(CPU.a[7] + 4) + CPU.d[0]);
    word(0, sx8(m68k_read8(occupant + OBJECT_TYPE)));
    uint32_t addr = CPU.a[4] + sx16(CPU.d[0]);
    uint8_t count = m68k_read8(addr);
    m68k_write8(addr, add ? add8(count, 1) : sub8(count, 1));
}

static uint32_t contents(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], building = CPU.a[3], occupant = CPU.a[5];
    switch (pc) {
    case 0x489c6:
        cmp8(m68k_read8(building + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x48afc : 0x489d0);
    case 0x489d0:
        CPU.d[0] = sub32(sx8(m68k_read8(building + OBJECT_TYPE)), 3);
        return resume(46, CPU.n ? 0x48ada : 0x489de);
    case 0x489de:
        cmp32(CPU.d[0], 10);
        return resume(32, cond_gt() ? 0x48ada : 0x489e8);
    case 0x489e8:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x489f2 + CPU.d[0]));
        return resume(40, 0x489f2 + sx16(CPU.d[0]));
    case 0x48a08: case 0x48a22: case 0x48ac2: case 0x48ada:
        signed_arg(building + LINKED_UNIT);
        return call(52, pc == 0x48a08 ? 0xbafe : 0x43656, pc + 14);
    case 0x48a16: case 0x48ad0: case 0x48ae8:
        slot_long(CPU.a[0]);
        return call(40, pc == 0x48a16 ? 0xba52 : 0x434fc, pc + 8);
    case 0x48a1e: case 0x48ad8:
        return resume(10, 0x48af0);
    case 0x48a30:
        CPU.a[5] = CPU.a[0];
        m68k_write32(CPU.a[7] + 4, TYPE_COUNTS);
        flags_logic32(TYPE_COUNTS);
        return resume(38, 0x48aba);
    case 0x48a3c:
        unit_counter(occupant, occupant, false);
        slot_word(m68k_read16(occupant + UNIT_NODE));
        return call(148, 0x207dc, 0x48a62);
    case 0x48a62:
        m68k_write8(occupant + HOUSE, m68k_read8(unit + HOUSE));
        m68k_write8(occupant + HOME_HOUSE, m68k_read8(unit + HOUSE));
        slot_long(occupant);
        return call(80, 0x2058a, 0x48a76);
    case 0x48a76:
        m68k_write16(occupant + UNIT_NODE, CPU.d[0]);
        signed_arg(occupant + HOUSE);
        push_word(m68k_read16(occupant + SPRITE));
        return call(82, 0x476e, 0x48a8c);
    case 0x48a8c:
        CPU.a[7] += 2;
        unit_counter(unit, occupant, true);
        signed_arg(occupant + LINKED_UNIT);
        return call(172, 0x43656, 0x48ab8);
    case 0x48ab8:
        CPU.a[5] = CPU.a[0];
        return resume(4, 0x48aba);
    case 0x48aba:
        result(occupant);
        return resume(14, CPU.z ? 0x48afc : 0x48abe);
    case 0x48abe:
        return resume(10, 0x48a3c);
    case 0x48af0: {
        m68k_write8(building + LINKED_UNIT, 255);
        uint16_t flags = m68k_read16(building + OBJECT_FLAGS2) & 0x9fff;
        m68k_write16(building + OBJECT_FLAGS2, flags);
        flags_logic16(flags);
        return resume(36, 0x48afc);
    }
    default: abort();
    }
}

static uint32_t change_owner(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], building = CPU.a[3];
    switch (pc) {
    case 0x48afc:
        slot_long(building);
        return call(40, 0x10cdc, 0x48b04);
    case 0x48b04:
        slot_word(m68k_read16(building + CANDIDATE));
        return call(44, 0x20736, 0x48b0e);
    case 0x48b0e: {
        CPU.d[0] = lsl32(sx8(m68k_read8(building + HOUSE)), 2);
        CPU.a[4] = m68k_read32(BUILDING_COUNTS + CPU.d[0]);
        word(0, sx8(m68k_read8(building + OBJECT_TYPE)));
        uint32_t addr = CPU.a[4] + sx16(CPU.d[0]);
        m68k_write8(addr, sub8(m68k_read8(addr), 1));
        return resume(118, CPU.z ? 0x48b2e : 0x48b54);
    }
    case 0x48b2e: case 0x48b54: {
        bool acquire = pc == 0x48b54;
        if (acquire) m68k_write8(building + HOUSE, m68k_read8(unit + HOUSE));
        CPU.d[2] = sx8(m68k_read8(building + OBJECT_TYPE));
        CPU.d[0] = lsl32(1, CPU.d[2] & 63);
        if (!acquire) CPU.d[0] = ~CPU.d[0];
        push_long(CPU.d[0]);
        word(0, sx8(m68k_read8((acquire ? unit : building) + HOUSE)));
        push_word(CPU.d[0]);
        return call(acquire ? 132 : 118, 0x2291e, acquire ? 0x48b76 : 0x48b4c);
    }
    case 0x48b4c: case 0x48b76: {
        CPU.a[7] += 2;
        CPU.d[0] = restore();
        uint32_t addr = CPU.a[0] + OWNED_TYPES, mask = m68k_read32(addr);
        if (pc == 0x48b4c) {
            mask &= CPU.d[0];
            m68k_write32(addr, mask);
            flags_logic32(mask);
            return resume(48, 0x48b54);
        }
        m68k_write32(addr, mask | CPU.d[0]);
        m68k_write8(building + OBJECT_FLAGS, m68k_read8(building + OBJECT_FLAGS) & ~32);
        word(0, sx8(m68k_read8(building + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(112, CPU.z ? 0x48b92 : 0x48b9a);
    }
    case 0x48b92:
        m68k_write8(building + VISIBILITY, 255);
        flags_logic8(255);
        return resume(26, 0x48baa);
    case 0x48b9a: {
        CPU.d[0] = sx8(m68k_read8(building + HOUSE));
        CPU.d[2] = lsl32(1, CPU.d[0] & 63);
        uint8_t visible = m68k_read8(building + VISIBILITY) | CPU.d[2];
        m68k_write8(building + VISIBILITY, visible);
        flags_logic8(visible);
        return resume(56, 0x48baa);
    }
    case 0x48baa:
        byte(0, m68k_read8(building + OBJECT_TYPE));
        cmp8(CPU.d[0], 3);
        return resume(34, CPU.z ? 0x48c0a : 0x48bb4);
    case 0x48bb4:
        cmp8(CPU.d[0], 4);
        return resume(22, CPU.z ? 0x48bc8 : 0x48bba);
    case 0x48bba:
        cmp8(CPU.d[0], 5);
        return resume(22, CPU.z ? 0x48bf2 : 0x48bc0);
    case 0x48bc0:
        cmp8(CPU.d[0], 8);
        return resume(22, CPU.z ? 0x48bfa : 0x48bc6);
    case 0x48bc6:
        return resume(10, 0x48c00);
    case 0x48bc8:
        word(0, m68k_read16(building + 0x4c));
        cmp16(CPU.d[0], 1);
        return resume(34, CPU.z ? 0x48bda : 0x48bd2);
    case 0x48bd2:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x48be2 : 0x48bd8);
    case 0x48bd8:
        return resume(10, 0x48bea);
    case 0x48bda: case 0x48be2: case 0x48bea: case 0x48bf2: case 0x48bfa: {
        uint16_t next = pc == 0x48bda ? 13 : pc == 0x48be2 ? 14 : pc == 0x48bea ? 15 :
                        pc == 0x48bf2 ? 0 : 1;
        m68k_write16(building + PRODUCTION_TYPE, next);
        flags_logic16(next);
        if (pc == 0x48bfa) return resume(16, 0x48c00);
        return resume(26, 0x48c0a);
    }
    case 0x48c00:
        move_word(0, sx8(m68k_read8(building + HOUSE)));
        m68k_write16(building + 0x4c, CPU.d[0]);
        return resume(28, 0x48c0a);
    case 0x48c0a:
        slot_long(building);
        return call(40, 0x204e4, 0x48c12);
    case 0x48c12: {
        m68k_write16(building + CANDIDATE, CPU.d[0]);
        CPU.d[2] = lsl32(sx8(m68k_read8(building + HOUSE)), 2);
        CPU.a[4] = m68k_read32(BUILDING_COUNTS + CPU.d[2]);
        word(0, sx8(m68k_read8(building + OBJECT_TYPE)));
        uint32_t addr = CPU.a[4] + sx16(CPU.d[0]);
        m68k_write8(addr, add8(m68k_read8(addr), 1));
        signed_arg(building + HOUSE);
        return call(172, 0x1048c, 0x48c42);
    }
    case 0x48c42:
        m68k_write8(building + 7, m68k_read8(building + 7) & ~16);
        word(2, lsl16(sx8(m68k_read8(building + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[2]));
        slot_word(m68k_read16(CPU.a[0] + SIGHT_RADIUS));
        push_long(m68k_read32(building + POSITION));
        return call(160, 0x19ffe, 0x48c68);
    case 0x48c68:
        CPU.a[7] += 4;
        slot_long(building);
        return call(56, 0xef22, 0x48c72);
    case 0x48c72:
        return resume(10, 0x48d0c);
    default: abort();
    }
}
/* A defended building takes the smaller of half its own current
 * health and twice the entering unit's health. The impact position
 * is the footprint center, with no carry between the coordinates. */
static uint32_t assault(void) {
    uint32_t unit = CPU.a[2], building = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x48c76:
        CPU.d[3] = asr16(m68k_read16(building + HIT_POINTS), 1);
        CPU.d[2] = sx16(m68k_read16(unit + HIT_POINTS));
        CPU.d[2] = add32(CPU.d[2], CPU.d[2]);
        cmp32(CPU.d[2], CPU.d[3]);
        return resume(78, cond_ge() ? 0x48c96 : 0x48c8e);
    case 0x48c8e: {
        uint16_t hp = m68k_read16(unit + HIT_POINTS);
        word(2, add16(hp, hp));
        return resume(26, 0x48c9a);
    }
    case 0x48c96:
        CPU.d[2] = (uint16_t)CPU.d[3];
        flags_logic16(CPU.d[2]);
        return resume(12, 0x48c9a);
    case 0x48c9a:
        slot_word(1);
        push_word(CPU.d[2]);
        push_long(building);
        return call(64, 0xf8d6, 0x48ca8);
    case 0x48ca8: {
        CPU.a[7] += 6;
        slot_word(0);
        push_word(0);
        uint32_t position = m68k_read32(building + POSITION);
        CPU.a[0] = 0x6b930;
        uint16_t shape = m68k_read16(CPU.a[4] + FOOTPRINT);
        uint32_t center = m68k_read32(CPU.a[0] + sx16(lsl16(shape, 2)));
        CPU.d[2] = (uint16_t)center;
        CPU.d[0] = (uint16_t)add32((uint16_t)position, CPU.d[2]);
        CPU.a[1] = ((position + (center & 0xffff0000)) & 0xffff0000) + CPU.d[0];
        push_long(CPU.a[1]);
        push_word(3);
        return call(406, 0xa934, 0x48d0a);
    }
    case 0x48d0a:
        CPU.a[7] += 8;
        return resume(16, 0x48d0c);
    case 0x48d0c:
        slot_long(building);
        return call(40, 0x23e04, 0x48d14);
    case 0x48d14:
        slot_long(unit);
        return call(40, 0x434fc, 0x48d1c);
    case 0x48d1c:
        CPU.a[7] += 8;
        CPU.d[3] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

native_fn entry_lookup(uint32_t pc) {
    if (pc >= 0x48802 && pc <= 0x489b8) return enter;
    if (pc >= 0x489c6 && pc <= 0x48af0) return contents;
    if (pc >= 0x48afc && pc <= 0x48c72) return change_owner;
    if (pc >= 0x48c76 && pc <= 0x48d1c) return assault;
    return NULL;
}
