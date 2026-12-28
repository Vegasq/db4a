/* Object links use a tagged handle at +2A, distinct from the one-byte
 * occupant index at +03. The two ends can refer to different pools. */
#include "unit_internal.h"

/* $023CCC. Validate both ends before touching either. If their old
 * links differ, break both pairs before establishing a new one. */
static uint32_t pair_objects(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x23ccc:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[7] + 24));
        word(4, m68k_read16(CPU.a[7] + 26));
        slot_word(CPU.d[3]);
        return call(120, 0x2e2fa, 0x23ce2);
    case 0x23ce2: case 0x23cee:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x23cf2 : (pc == 0x23ce2 ? 0x23ce6 : 0x23cf6));
    case 0x23ce6:
        slot_word(CPU.d[4]);
        return call(36, 0x2e2fa, 0x23cee);
    case 0x23cf2: case 0x23d12:
        result(0);
        return resume(18, 0x23d68);
    case 0x23cf6:
        slot_word(CPU.d[3]);
        return call(36, 0x2e352, 0x23cfe);
    case 0x23cfe:
        CPU.a[2] = CPU.a[0];
        slot_word(CPU.d[4]);
        return call(40, 0x2e352, 0x23d08);
    case 0x23d08:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x23d12 : 0x23d0e);
    case 0x23d0e:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x23d12 : 0x23d16);
    case 0x23d16:
        slot_long(CPU.a[3]);
        return call(40, 0x23df2, 0x23d1e);
    case 0x23d1e:
        CPU.d[0] = sx16(CPU.d[0]);
        push_long(CPU.d[0]);
        push_long(CPU.a[2]);
        return call(60, 0x23df2, 0x23d2a);
    case 0x23d2a:
        CPU.a[7] += 4;
        CPU.d[0] = sx16(CPU.d[0]);
        cmp32(CPU.d[0], restore());
        return resume(44, CPU.z ? 0x23d42 : 0x23d32);
    case 0x23d32: case 0x23d3a:
        slot_long(CPU.a[pc == 0x23d32 ? 2 : 3]);
        return call(40, 0x23e04, pc + 8);
    case 0x23d42:
        slot_long(CPU.a[2]);
        return call(40, 0x23dd0, 0x23d4a);
    case 0x23d4a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x23d4e : 0x23d66);
    case 0x23d4e: case 0x23d58: {
        bool first = pc == 0x23d4e;
        if (!first) CPU.a[7] += 4;
        slot_word(CPU.d[first ? 4 : 3]);
        push_long(CPU.a[first ? 2 : 3]);
        return call(first ? 50 : 66, 0x23d70, first ? 0x23d58 : 0x23d64);
    }
    case 0x23d64:
        CPU.a[7] += 4;
        return resume(16, 0x23d66);
    case 0x23d66:
        result(1);
        return resume(8, 0x23d68);
    case 0x23d68:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* $023D70 sets a link and $023E9E clears one end. Both can also
 * change the state of an empty building with type flag 4. */
static uint32_t write_link(void) {
    uint32_t pc = m68k_cur_block;
    bool set = pc < 0x23e9e;
    uint32_t done = set ? 0x23dca : 0x23ef6;
    switch (pc) {
    case 0x23d70: case 0x23e9e:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        result(CPU.a[2]);
        if (set) return resume(44, CPU.z ? 0x23d7a : 0x23d7e);
        return resume(44, CPU.z ? 0x23ea8 : 0x23eaa);
    case 0x23d7a:
        result(0);
        return resume(18, 0x23dcc);
    case 0x23ea8:
        return resume(10, done);
    case 0x23d7e: case 0x23eaa:
        m68k_write16(CPU.a[2] + OBJECT_LINK, set ? m68k_read16(CPU.a[7] + 12) : 0);
        test_word_bit(CPU.a[2] + OBJECT_FLAGS2, 1);
        return resume(set ? 58 : 54, CPU.z ? pc + 18 : done);
    case 0x23d90: case 0x23ebc:
        CPU.a[1] = building_type(CPU.a[2]);
        test_word_bit(CPU.a[1] + TYPE_FLAGS, 16);
        return resume(106, CPU.z ? done : pc + 30);
    case 0x23dae: case 0x23eda:
        push_long(CPU.a[2]);
        return call(42, 0x48eb4, pc + 8);
    case 0x23db6: case 0x23ee2:
        CPU.a[7] += 4;
        result(CPU.a[0]);
        return resume(30, CPU.z ? pc + 6 : done);
    case 0x23dbc: case 0x23ee8:
        push_word(set);
        push_long(CPU.a[2]);
        return call(56, 0xfa0e, pc + 12);
    case 0x23dc8: case 0x23ef4:
        CPU.a[7] += 6;
        return resume(16, done);
    case 0x23dca:
        result(1);
        return resume(8, 0x23dcc);
    case 0x23dcc: case 0x23ef6:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

/* $023DD0 normalises the raw word returned by $023DF2. */
static uint32_t read_link(void) {
    switch (m68k_cur_block) {
    case 0x23dd0: case 0x23df2:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[0]);
        if (m68k_cur_block == 0x23dd0) return resume(30, CPU.z ? 0x23dee : 0x23dd8);
        return resume(30, CPU.z ? 0x23e00 : 0x23dfa);
    case 0x23dd8:
        push_long(CPU.a[0]);
        return call(42, 0x23df2, 0x23de0);
    case 0x23de0:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x23de6 : 0x23dea);
    case 0x23de6: case 0x23dea:
        result(m68k_cur_block == 0x23dea);
        return resume(CPU.z ? 18 : 8, 0x23dec);
    case 0x23dec:
        return return_to_caller(16);
    case 0x23dfa:
        move_word(0, m68k_read16(CPU.a[0] + OBJECT_LINK));
        return return_to_caller(28);
    case 0x23dee: case 0x23e00:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

/* $023E04. Clear both ends first. The cartridge then re-resolves the
 * old handle and compares a unit's zero-extended move target with its
 * sign-extended link as it exists after those calls. */
static uint32_t unlink_pair(void) {
    switch (m68k_cur_block) {
    case 0x23e04:
        save(CPU.a[4]);
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        result(CPU.a[2]);
        return resume(74, CPU.z ? 0x23e96 : 0x23e12);
    case 0x23e12:
        word(3, m68k_read16(CPU.a[2] + OBJECT_LINK));
        push_word(CPU.d[3]);
        return call(50, 0x2e352, 0x23e1e);
    case 0x23e1e:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        push_long(CPU.a[2]);
        return call(62, 0x23e9e, 0x23e2a);
    case 0x23e2a:
        CPU.a[7] += 4;
        push_long(CPU.a[3]);
        return call(58, 0x23e9e, 0x23e34);
    case 0x23e34:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[3]);
        return resume(30, CPU.z ? 0x23e96 : 0x23e3a);
    case 0x23e3a:
        CPU.a[3] = 0;
        push_word(CPU.d[3]);
        return call(46, 0x2e38c, 0x23e44);
    case 0x23e44:
        CPU.a[7] += 2;
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(34, CPU.z ? 0x23e6c : 0x23e4c);
    case 0x23e4c: {
        CPU.a[3] = CPU.a[4];
        CPU.d[0] = CPU.a[2];
        uint32_t target = m68k_read16(CPU.a[4] + MOVE_TARGET);
        CPU.d[2] = sx16(m68k_read16(CPU.a[4] + OBJECT_LINK));
        cmp32(target, CPU.d[2]);
        return resume(68, CPU.z ? 0x23e64 : 0x23e86);
    }
    case 0x23e64:
        m68k_write16(CPU.a[4] + MOVE_TARGET, 0);
        flags_logic16(0);
        return resume(26, 0x23e86);
    case 0x23e6c: case 0x23e7a:
        push_word(CPU.d[3]);
        return call(38, 0x2e1d0, m68k_cur_block + 8);
    case 0x23e74:
        CPU.a[7] += 2;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x23e86 : 0x23e7a);
    case 0x23e82:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        return resume(20, 0x23e86);
    case 0x23e86:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x23e90 : 0x23e8a);
    case 0x23e8a: case 0x23e90:
        m68k_write16(CPU.a[m68k_cur_block == 0x23e8a ? 3 : 2] + OBJECT_LINK, 0);
        flags_logic16(0);
        return resume(16, m68k_cur_block + 6);
    case 0x23e96:
        result(0);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[4] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* $048EB4 returns the carried unit in A0. $00FA0E refreshes the
 * building after writing its new state. */
static uint32_t linked_unit(void) {
    switch (m68k_cur_block) {
    case 0x48eb4:
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[1]);
        return resume(30, CPU.z ? 0x48ed6 : 0x48ebc);
    case 0x48ebc:
        cmp8(m68k_read8(CPU.a[1] + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0x48ed6 : 0x48ec4);
    case 0x48ec4:
        word(0, sx8(m68k_read8(CPU.a[1] + LINKED_UNIT)));
        push_word(CPU.d[0]);
        return call(54, 0x43656, 0x48ed2);
    case 0x48ed2:
        CPU.a[7] += 2;
        return return_to_caller(32);
    case 0x48ed6:
        CPU.a[0] = 0;
        return return_to_caller(24);
    case 0xfa0e:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0xfa16 : 0xfa18);
    case 0xfa16:
        return return_to_caller(16);
    case 0xfa18:
        m68k_write16(CPU.a[0] + BUILDING_STATE, m68k_read16(CPU.a[7] + 8));
        push_long(CPU.a[0]);
        return call(58, 0xef22, 0xfa24);
    case 0xfa24:
        CPU.a[7] += 4;
        return return_to_caller(32);
    default: abort();
    }
}

/* UNIT[36] cancels a type 0 transport. UNIT[55] keeps a partner
 * only while it links back to this unit and belongs to the same house. */
static uint32_t check_partner(void) {
    switch (m68k_cur_block) {
    case 0x459d8:
        push_long(CPU.a[2]);
        CPU.a[0] = m68k_read32(SCRIPT_OBJECT);
        move_word(1, m68k_read16(CPU.a[0] + OBJECT_LINK));
        return resume(56, CPU.z ? 0x45a10 : 0x459e6);
    case 0x459e6:
        push_word(CPU.d[1]);
        return call(38, 0x2e38c, 0x459ee);
    case 0x459ee:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x45a10 : 0x459f6);
    case 0x459f6:
        flags_logic8(m68k_read8(CPU.a[2] + OBJECT_TYPE));
        return resume(22, CPU.z ? 0x459fc : 0x45a10);
    case 0x459fc:
        m68k_write16(CPU.a[2] + MOVE_TARGET, 0);
        push_long(m68k_read32(SCRIPT_OBJECT));
        return call(74, 0x23e04, 0x45a0e);
    case 0x45a0e:
        CPU.a[7] += 4;
        return resume(16, 0x45a10);
    case 0x45a10:
        result(0);
        CPU.a[2] = restore();
        return return_to_caller(36);
    case 0x45ef2:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(100, 0x23df2, 0x45f04);
    case 0x45f04:
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        return call(40, 0x2e352, 0x45f0e);
    case 0x45f0e:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x45f6c : 0x45f14);
    case 0x45f14:
        slot_word(1);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_word(m68k_read16(CPU.a[0] + OBJECT_ID));
        return call(74, 0x2e17c, 0x45f26);
    case 0x45f26:
        CPU.a[7] += 2;
        CPU.d[2] = sx16(m68k_read16(CPU.a[2] + OBJECT_LINK));
        CPU.d[0] &= 0xffff;
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(60, CPU.z ? 0x45f38 : 0x45f48);
    case 0x45f38:
        CPU.a[1] = m68k_read32(CURRENT_UNIT);
        byte(0, m68k_read8(CPU.a[2] + HOUSE));
        cmp8(CPU.d[0], m68k_read8(CPU.a[1] + HOUSE));
        return resume(54, CPU.z ? 0x45f68 : 0x45f48);
    case 0x45f48:
        word(3, CPU.d[3] & TILE_TAG);
        compare_kind(CPU.d[3], 1);
        return resume(84, CPU.z ? 0x45f60 : 0x45f6c);
    case 0x45f60:
        m68k_write16(CPU.a[2] + MOVE_TARGET, 0);
        flags_logic16(0);
        return resume(26, 0x45f6c);
    case 0x45f68:
        result(1);
        return resume(18, 0x45f7a);
    case 0x45f6c:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23e04, 0x45f78);
    case 0x45f78:
        result(0);
        return resume(8, 0x45f7a);
    case 0x45f7a:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn link_lookup(uint32_t pc) {
    if ((pc >= 0x459d8 && pc <= 0x45a10) || (pc >= 0x45ef2 && pc <= 0x45f7a))
        return check_partner;
    if (pc >= 0x23ccc && pc <= 0x23d68) return pair_objects;
    if ((pc >= 0x23d70 && pc <= 0x23dcc) || (pc >= 0x23e9e && pc <= 0x23ef6))
        return write_link;
    if (pc >= 0x23dd0 && pc <= 0x23e00) return read_link;
    if (pc >= 0x23e04 && pc <= 0x23e96) return unlink_pair;
    if ((pc >= 0x48eb4 && pc <= 0x48ed6) || (pc >= 0xfa0e && pc <= 0xfa24))
        return linked_unit;
    return NULL;
}
