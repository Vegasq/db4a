/* Scenario object lists. The ROM allocates houses by slot and teams
 * either by slot or first fit. Restoring a game reconstructs the lists
 * from the active bits, counting units per house in the last pass. */
#include "unit_internal.h"

enum { HOUSES = 0xffdc08, TEAMS = 0xffdc5c, BUILDINGS = 0xffd318, UNITS = 0xffdcbc };

static void append_record(uint32_t count, uint32_t list, uint32_t record) {
    uint16_t n = m68k_read16(count);
    m68k_write16(count, n + 1);
    word(0, lsl16(n, 2));
    m68k_write32(list + sx16(CPU.d[0]), record);
    flags_logic32(record);
}

static void record_offset(bool team) {
    uint32_t index = sx16(CPU.d[3]);
    CPU.d[2] = index * (team ? 20 : 6);
    CPU.d[0] = add32(index * 64, CPU.d[2]);
}

static uint32_t allocate(void) {
    uint32_t pc = m68k_cur_block;
    bool team = pc >= 0x2defe;
    switch (pc) {
    case 0x2282a: case 0x2defe:
        save_regs(3, 3, 2, 2);
        word(3, m68k_read16(CPU.a[7] + 12));
        CPU.a[2] = 0;
        flags_logic32(m68k_read32(team ? TEAM_TABLE : HOUSE_TABLE));
        if (team) return resume(78, CPU.z ? 0x2dfac : 0x2df12);
        return resume(78, CPU.z ? 0x228b4 : 0x2283c);
    case 0x2283c:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.n ? 0x228b4 : 0x22840);
    case 0x22840:
        cmp16(CPU.d[3], 6);
        return resume(22, cond_ge() ? 0x228b4 : 0x22846);
    case 0x22846:
        record_offset(false);
        CPU.a[0] = m68k_read32(HOUSE_TABLE);
        move_word(0, m68k_read16(CPU.a[0] + CPU.d[0] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & 1);
        return resume(112, CPU.z ? 0x22866 : 0x228b4);
    case 0x2df12:
        cmp16(CPU.d[3], -1);
        return resume(22, CPU.z ? 0x2df18 : 0x2df44);
    case 0x2df18:
        CPU.d[3] = 0;
        CPU.a[1] = 16;
        flags_logic32(0);
        return resume(16, 0x2df1e);
    case 0x2df1e: case 0x2df44:
        record_offset(true);
        CPU.a[0] = m68k_read32(TEAM_TABLE);
        flags_logic16(m68k_read16(CPU.a[0] + CPU.d[0] + 2));
        if (pc == 0x2df1e) return resume(120, CPU.z ? 0x2df3a : 0x2df3c);
        return resume(120, CPU.z ? 0x2df60 : 0x2df74);
    case 0x2df3a:
        return resume(10, 0x2df60);
    case 0x2df3c:
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], CPU.a[1]);
        return resume(22, cond_ge() ? 0x2df74 : 0x2df42);
    case 0x2df42:
        return resume(10, 0x2df1e);
    case 0x2df60:
        record_offset(true);
        CPU.a[2] = CPU.a[0] + CPU.d[0];
        return resume(88, 0x2df74);
    case 0x2df74:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x2dfac : 0x2df78);
    case 0x22866: case 0x2df78:
        if (!team) {
            record_offset(false);
            CPU.a[2] = CPU.a[0] + CPU.d[0];
        }
        save(team ? 84 : 70);
        CPU.d[0] = 0;
        save(0);
        push_long(CPU.a[2]);
        return call(team ? 86 : 158, 0x49cd4, team ? 0x2df88 : 0x2288a);
    case 0x2288a: case 0x2df88:
        CPU.a[7] += 12;
        m68k_write16(CPU.a[2], CPU.d[3]);
        if (!team) m68k_write16(CPU.a[2] + 48, -1);
        m68k_write16(CPU.a[2] + (team ? 2 : 4), 1);
        CPU.a[0] = (team ? TEAMS : HOUSES) + 4;
        append_record(CPU.a[0] - 4, CPU.a[0], CPU.a[2]);
        return resume(team ? 128 : 144, team ? 0x2dfac : 0x228b4);
    case 0x228b4: case 0x2dfac:
        CPU.a[0] = CPU.a[2];
        restore_regs(3, 3, 2, 2);
        return return_to_caller(48);
    default: abort();
    }
}

static uint32_t remove_house(void) {
    switch (m68k_cur_block) {
    case 0x228bc:
        save_regs(3, 3, 2, 4);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        CPU.d[3] = 0;
        CPU.a[3] = HOUSES + 4;
        result(4);
        CPU.a[4] = CPU.a[3] + 4;
        return resume(118, 0x22910);
    case 0x228d4:
        cmp32(CPU.a[2], m68k_read32(CPU.a[3]));
        return resume(24, CPU.z ? 0x228d8 : 0x2290a);
    case 0x228d8:
        m68k_write16(HOUSES, sub16(m68k_read16(HOUSES), 1));
        m68k_write16(CPU.a[2] + OBJECT_FLAGS, 0);
        cmp16(CPU.d[3], m68k_read16(HOUSES));
        return resume(62, cond_ge() ? 0x2290a : 0x228ec);
    case 0x228ec:
        CPU.d[3] = sx16(CPU.d[3]);
        CPU.d[0] = lsl32(sx16(m68k_read16(HOUSES)) - CPU.d[3], 2);
        save(CPU.d[0]);
        save(CPU.a[4]);
        push_long(CPU.a[3]);
        return call(118, 0x49db0, 0x22906);
    case 0x22906:
        CPU.a[7] += 12;
        return resume(16, 0x2290a);
    case 0x2290a:
        CPU.a[3] += 4;
        CPU.a[4] += 4;
        word(3, add16(CPU.d[3], 1));
        return resume(40, 0x22910);
    case 0x22910:
        cmp16(CPU.d[3], m68k_read16(HOUSES));
        return resume(26, cond_lt() ? 0x228d4 : 0x22918);
    case 0x22918:
        restore_regs(3, 3, 2, 4);
        return return_to_caller(60);
    default: abort();
    }
}

static uint32_t create_team(void) {
    uint32_t team = CPU.a[2], sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x2dfb4:
        save(team);
        push_word(-1);
        return call(52, 0x2defe, 0x2dfbe);
    case 0x2dfbe:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x2e01a : 0x2dfc6);
    case 0x2dfc6:
        m68k_write16(team + 2, 1);
        m68k_write16(team + TEAM_HOUSE, m68k_read16(sp + 8));
        CPU.a[0] = team + TEAM_ORDER;
        m68k_write16(CPU.a[0], m68k_read16(sp + 10));
        m68k_write16(team + TEAM_DEFAULT, m68k_read16(CPU.a[0]));
        m68k_write16(team + TEAM_MOVEMENT, m68k_read16(sp + 12));
        m68k_write16(team + TEAM_MIN, m68k_read16(sp + 14));
        m68k_write16(team + TEAM_MAX, m68k_read16(sp + 16));
        flags_logic16(m68k_read16(team + TEAM_MAX));
        save(0xffc1e0);
        save(team + 30);
        return call(224, 0x16e78, 0x2e000);
    case 0x2e000:
        CPU.a[7] += 8;
        word(0, m68k_read16(CPU.a[7] + 10));
        push_word(CPU.d[0]);
        save(team + 30);
        return call(90, 0x16e9c, 0x2e012);
    case 0x2e012:
        CPU.a[7] += 6;
        m68k_write16(team + 28, 0);
        flags_logic16(0);
        return resume(32, 0x2e01a);
    case 0x2e01a:
        CPU.a[0] = team;
        CPU.a[2] = restore();
        return return_to_caller(32);
    default: abort();
    }
}

static uint32_t rebuild(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xb790: case 0x4318e:
        save_regs(3, 3, 2, 4);
        CPU.d[0] = 0;
        push_long(0);
        return call(108, 0x2295a, pc + 16);
    case 0xb7a0: case 0x4319e:
        return resume(10, pc + 16);
    case 0xb7a2: case 0x431a0:
        CPU.d[0] = 0;
        m68k_write16(CPU.a[2] + 6, 0);
        slot_long(0);
        return call(60, 0x2297a, pc + 14);
    case 0xb7b0: case 0x431ae:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? pc + 6 : pc - 14);
    case 0xb7b6: case 0x431b4: {
        bool units = pc == 0x431b4;
        CPU.d[3] = 0;
        m68k_write16(units ? UNITS : BUILDINGS, 0);
        CPU.a[3] = units ? UNIT_TABLE : BUILDING_TABLE;
        CPU.a[4] = (units ? UNITS : BUILDINGS) + 4;
        if (!units) {
            CPU.a[0] = 73;
            CPU.d[1] = 0;
        }
        flags_logic32(0);
        return resume(units ? 64 : 80, units ? 0x431c8 : 0xb7d0);
    }
    case 0xb7d0: case 0x431c8:
        CPU.a[2] = m68k_read32(CPU.a[3]);
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, pc == 0xb7d0 ? 1u << (CPU.d[1] & 31) : 1);
        if (pc == 0xb7d0) return resume(48, CPU.z ? 0xb7ee : 0xb7dc);
        return resume(50, CPU.z ? 0x431fa : 0x431d6);
    case 0xb7dc:
        append_record(BUILDINGS, CPU.a[4], CPU.a[2]);
        return resume(68, 0xb7ee);
    case 0x431d6:
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0x431e4);
    case 0x431e4:
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[0] + 6) + 1);
        append_record(UNITS, CPU.a[4], CPU.a[2]);
        return resume(84, 0x431fa);
    case 0xb7ee: case 0x431fa:
        CPU.a[3] += 4;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], pc == 0xb7ee ? CPU.a[0] : 102);
        if (pc == 0xb7ee) return resume(38, cond_lt() ? 0xb7d0 : 0xb7f6);
        return resume(46, cond_lt() ? 0x431c8 : 0x43204);
    case 0xb7f6: case 0x43204:
        CPU.a[7] += 4;
        restore_regs(3, 3, 2, 4);
        return return_to_caller(76);
    case 0x2dde4:
        save(CPU.a[2]);
        CPU.d[2] = CPU.d[1] = 0;
        m68k_write16(TEAMS, 0);
        flags_logic32(0);
        CPU.a[2] = TEAMS + 4;
        CPU.a[0] = 16;
        return resume(70, 0x2ddfa);
    case 0x2ddfa:
        CPU.a[1] = m68k_read32(TEAM_TABLE) + CPU.d[2];
        flags_logic16(m68k_read16(CPU.a[1] + 2));
        return resume(50, CPU.z ? 0x2de1a : 0x2de08);
    case 0x2de08:
        append_record(TEAMS, CPU.a[2], CPU.a[1]);
        return resume(68, 0x2de1a);
    case 0x2de1a:
        CPU.d[0] = 84;
        CPU.d[2] += 84;
        word(1, add16(CPU.d[1], 1));
        cmp16(CPU.d[1], CPU.a[0]);
        return resume(38, cond_lt() ? 0x2ddfa : 0x2de24);
    case 0x2de24:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

native_fn scenario_roster_lookup(uint32_t pc) {
    if ((pc >= 0x2282a && pc <= 0x228b4) || (pc >= 0x2defe && pc <= 0x2dfac))
        return allocate;
    if (pc >= 0x228bc && pc <= 0x22918) return remove_house;
    if (pc >= 0x2dfb4 && pc <= 0x2e01a) return create_team;
    if ((pc >= 0xb790 && pc <= 0xb7f6) || (pc >= 0x4318e && pc <= 0x43204) ||
        (pc >= 0x2dde4 && pc <= 0x2de24)) return rebuild;
    return NULL;
}
