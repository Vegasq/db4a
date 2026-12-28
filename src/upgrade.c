/* $010A98 sets the initial upgrade level by building type, campaign
 * stage and production house. $010BA2 tests for a further upgrade.
 * Some restrictions refer to the house at +4C, which can differ
 * from the current owner after capture. */
#include "unit_internal.h"

enum { CAMPAIGN = 0xffc050, FACTION = 0x4c, LEVEL = 0x54, REQUIREMENTS = 0x60 };

static uint32_t dispatch_type(uint32_t table) {
    CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
    move_word(0, m68k_read16(table + CPU.d[0]));
    return resume(40, table + sx16(CPU.d[0]));
}

static uint32_t initial_level(void) {
    uint32_t pc = m68k_cur_block, building = CPU.a[0];
    switch (pc) {
    case 0x10a98:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        CPU.d[0] = sub32(sx8(m68k_read8(CPU.a[0] + OBJECT_TYPE)), 3);
        return resume(62, CPU.n ? 0x10b9a : 0x10aaa);
    case 0x10aaa:
        cmp32(CPU.d[0], 7);
        return resume(32, cond_gt() ? 0x10b9a : 0x10ab4);
    case 0x10ab4:
        return dispatch_type(0x10abe);
    case 0x10ace: case 0x10aec: case 0x10b02: case 0x10b72: {
        int threshold = pc == 0x10ace ? 6 : pc == 0x10aec ? 2 : pc == 0x10b02 ? 5 : 3;
        cmp16(m68k_read16(CAMPAIGN), threshold);
        return resume(34, cond_lt() ? 0x10ba0 : pc + (pc == 0x10b72 ? 10 : 12));
    }
    case 0x10ada:
        flags_logic16(m68k_read16(building + FACTION));
        return resume(22, CPU.z ? 0x10ba0 : 0x10ae2);
    case 0x10ae2: case 0x10af8: case 0x10b0e: case 0x10b42: case 0x10b4a:
    case 0x10b52: case 0x10b6c: case 0x10b82: case 0x10b92: case 0x10b9a: {
        uint8_t level = pc == 0x10b42 ? 3 : pc == 0x10b4a ? 2 : pc == 0x10b9a ? 0 : 1;
        m68k_write8(building + LEVEL, level);
        flags_logic8(level);
        if (pc == 0x10b6c) return resume(16, 0x10b72);
        return resume(pc == 0x10b9a ? 16 : 26, 0x10ba0);
    }
    case 0x10b18:
        CPU.d[0] = sub32(sx16(m68k_read16(CAMPAIGN)), 3);
        return resume(46, CPU.n ? 0x10ba0 : 0x10b24);
    case 0x10b24:
        cmp32(CPU.d[0], 5);
        return resume(32, cond_gt() ? 0x10ba0 : 0x10b2c);
    case 0x10b2c:
        return dispatch_type(0x10b36);
    case 0x10b5a:
        cmp16(m68k_read16(CAMPAIGN), 5);
        return resume(34, cond_lt() ? 0x10b72 : 0x10b64);
    case 0x10b64:
        cmp16(m68k_read16(building + FACTION), 2);
        return resume(30, CPU.z ? 0x10b6c : 0x10b72);
    case 0x10b7c:
        flags_logic16(m68k_read16(building + FACTION));
        return resume(22, CPU.z ? 0x10b82 : 0x10ba0);
    case 0x10b8a:
        flags_logic16(m68k_read16(CAMPAIGN));
        return resume(26, CPU.z ? 0x10ba0 : 0x10b92);
    case 0x10ba0:
        return return_to_caller(16);
    default: abort();
    }
}

static void index_requirement(uint32_t building) {
    uint8_t level = m68k_read8(building + LEVEL);
    word(0, add16(level, level));
}

static uint32_t upgradeable(void) {
    uint32_t pc = m68k_cur_block, building = CPU.a[2], type = CPU.a[3];
    switch (pc) {
    case 0x10ba2:
        save(type);
        save(building);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        result(CPU.a[2]);
        return resume(58, CPU.z ? 0x10cd4 : 0x10bb0);
    case 0x10bb0:
        CPU.a[3] = building_type(building);
        flags_logic16(m68k_read16(building + FACTION));
        return resume(90, CPU.z ? 0x10bc8 : 0x10bd4);
    case 0x10bc8:
        cmp8(m68k_read8(building + OBJECT_TYPE), 5);
        return resume(30, CPU.z ? 0x10bd0 : 0x10bd4);
    case 0x10bd0:
        return resume(10, 0x10cd4);
    case 0x10bd4:
        cmp16(m68k_read16(building + FACTION), 2);
        return resume(30, CPU.z ? 0x10bdc : 0x10c18);
    case 0x10bdc:
        cmp8(m68k_read8(building + OBJECT_TYPE), 4);
        return resume(30, CPU.z ? 0x10be4 : 0x10c18);
    case 0x10be4:
        cmp16(m68k_read16(CAMPAIGN), 5);
        return resume(34, CPU.z ? 0x10bee : 0x10bf4);
    case 0x10bee: case 0x10cae: case 0x10cd0:
        result(1);
        return resume(18, 0x10cd6);
    case 0x10bf4:
        cmp16(m68k_read16(CAMPAIGN), 5);
        return resume(34, cond_gt() ? 0x10c12 : 0x10bfe);
    case 0x10bfe:
        cmp8(m68k_read8(building + LEVEL), 1);
        return resume(30, CPU.z ? 0x10c06 : 0x10c18);
    case 0x10c06:
        word(0, m68k_read16(CAMPAIGN));
        cmp16(CPU.d[0], m68k_read16(type + 100));
        return resume(38, cond_ge() ? 0x10c18 : 0x10c12);
    case 0x10c12: case 0x10c70: case 0x10c8c: case 0x10caa: case 0x10cd4:
        result(0);
        return resume(pc == 0x10cd4 ? 8 : 18, 0x10cd6);
    case 0x10c18:
        index_requirement(building);
        flags_logic16(m68k_read16(type + REQUIREMENTS + sx16(CPU.d[0])));
        return resume(44, CPU.z ? 0x10cb2 : 0x10c28);
    case 0x10c28:
        index_requirement(building);
        CPU.a[3] += sx16(CPU.d[0]);
        CPU.d[0] = add32(sx16(m68k_read16(CAMPAIGN)), 1);
        CPU.d[2] = sx16(m68k_read16(CPU.a[3] + REQUIREMENTS));
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(96, cond_gt() ? 0x10cb2 : 0x10c46);
    case 0x10c46:
        cmp8(m68k_read8(building + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x10c4e : 0x10c74);
    case 0x10c4e:
        push_word(m68k_read16(building + FACTION));
        return call(46, 0x2291e, 0x10c58);
    case 0x10c58: {
        CPU.a[7] += 2;
        CPU.a[1] = CPU.a[0];
        CPU.a[0] = m68k_read32(BUILDING_TYPES + 16*4);
        uint32_t required = m68k_read32(CPU.a[0] + 28);
        CPU.d[0] = m68k_read32(CPU.a[1] + 14) & required;
        cmp32(CPU.d[0], required);
        return resume(104, CPU.z ? 0x10c74 : 0x10c70);
    }
    case 0x10c74:
        cmp8(m68k_read8(building + OBJECT_TYPE), 10);
        return resume(30, CPU.z ? 0x10c7c : 0x10c90);
    case 0x10c7c:
        cmp16(m68k_read16(building + FACTION), 1);
        return resume(30, CPU.z ? 0x10c84 : 0x10c90);
    case 0x10c84:
        cmp8(m68k_read8(building + LEVEL), 1);
        return resume(30, CPU.z ? 0x10c8c : 0x10c90);
    case 0x10c90:
        cmp8(m68k_read8(building + OBJECT_TYPE), 4);
        return resume(30, CPU.z ? 0x10c98 : 0x10cae);
    case 0x10c98:
        cmp16(m68k_read16(building + FACTION), 2);
        return resume(30, CPU.z ? 0x10ca0 : 0x10cae);
    case 0x10ca0:
        cmp16(m68k_read16(CAMPAIGN), 7);
        return resume(34, cond_lt() ? 0x10cae : 0x10caa);
    case 0x10cb2:
        cmp8(m68k_read8(building + OBJECT_TYPE), 7);
        return resume(30, CPU.z ? 0x10cba : 0x10cd4);
    case 0x10cba:
        flags_logic16(m68k_read16(building + FACTION));
        return resume(22, CPU.z ? 0x10cc0 : 0x10cd4);
    case 0x10cc0:
        flags_logic8(m68k_read8(building + LEVEL));
        return resume(22, CPU.z ? 0x10cc6 : 0x10cd4);
    case 0x10cc6:
        cmp16(m68k_read16(CAMPAIGN), 3);
        return resume(34, cond_lt() ? 0x10cd4 : 0x10cd0);
    case 0x10cd6:
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* $010D9E. Product to advertise in the upgrade slot. This routine
 * uses both the production faction and the building's current owner. */
static uint32_t unlock(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x10d9e:
        save(b);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        push_word(m68k_read16(CPU.a[2] + FACTION));
        return call(98, 0x2291e, 0x10db0);
    case 0x10db0:
        CPU.a[7] += 2;
        CPU.d[4] = m68k_read32(CPU.a[0] + 14);
        CPU.d[0] = sub32(sx8(m68k_read8(b + OBJECT_TYPE)), 3);
        return resume(78, CPU.n ? 0x10e4a : 0x10dc4);
    case 0x10dc4:
        cmp32(CPU.d[0], 7);
        return resume(32, cond_gt() ? 0x10e4a : 0x10dcc);
    case 0x10dcc:
        return dispatch_type(0x10dd6);
    case 0x10de6:
        CPU.d[3] = 15;
        cmp8(m68k_read8(b + LEVEL), 1);
        return resume(38, CPU.z ? 0x10df0 : 0x10e4c);
    case 0x10df4:
        CPU.d[3] = 16;
        flags_logic32(16);
        CPU.z = !(CPU.d[4] & (1 << 18));
        return resume(26, CPU.z ? 0x10e4c : 0x10dfc);
    case 0x10dfc:
        word(0, m68k_read8(b + LEVEL));
        cmp16(CPU.d[0], 1);
        return resume(38, CPU.z ? 0x10e10 : 0x10e08);
    case 0x10e08:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x10e1c : 0x10e0e);
    case 0x10e0e:
        return resume(10, 0x10e20);
    case 0x10e10:
        cmp16(m68k_read16(b + FACTION), 2);
        return resume(30, CPU.z ? 0x10e1c : 0x10e18);
    case 0x10e24:
        CPU.d[3] = 0;
        flags_logic8(m68k_read8(b + HOUSE));
        return resume(30, CPU.z ? 0x10e4c : 0x10e2c);
    case 0x10e30:
        CPU.d[3] = 2;
        cmp8(m68k_read8(b + HOUSE), 2);
        return resume(38, CPU.z ? 0x10e3a : 0x10e4c);
    case 0x10e3a:
        cmp8(m68k_read8(b + LEVEL), 1);
        return resume(30, CPU.z ? 0x10e42 : 0x10e4c);
    case 0x10df0: case 0x10e18: case 0x10e1c: case 0x10e20:
    case 0x10e2c: case 0x10e42: case 0x10e46: case 0x10e4a:
        CPU.d[3] = pc == 0x10df0 ? 16 : pc == 0x10e18 ? 7 : pc == 0x10e1c ? 10 :
                   pc == 0x10e20 ? 17 : pc == 0x10e2c ? 1 : pc == 0x10e42 ? 5 :
                   pc == 0x10e46 ? 3 : 0;
        flags_logic32(CPU.d[3]);
        return resume(pc == 0x10e4a ? 8 : 18, 0x10e4c);
    case 0x10e4c:
        move_word(0, CPU.d[3]);
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        return return_to_caller(56);
    default: abort();
    }
}

native_fn upgrade_lookup(uint32_t pc) {
    if (pc >= 0x10d9e && pc <= 0x10e4c) return unlock;
    if (pc >= 0x10a98 && pc <= 0x10ba0) return initial_level;
    if (pc >= 0x10ba2 && pc <= 0x10cd6) return upgradeable;
    return NULL;
}
