/* $02E444. Draw a 5..12 tick delay once for the entire team list.
 * Each eligible team either counts down or runs a single EMC step. */
#include "unit_internal.h"

enum { NOW = 0xffc598, NEXT = 0xffdca4, HOUSE_PTR = 0xffc204, STOP = 0xffc02c };

static uint32_t team_tick(void) {
    uint32_t sp = CPU.a[7], team = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x2e444:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.d[3] = 0;
        CPU.d[0] = m68k_read32(NOW);
        cmp32(CPU.d[0], m68k_read32(NEXT));
        return resume(104, cond_lt() ? 0x2e47a : 0x2e45a);
    case 0x2e45a:
        CPU.d[3] = 1;
        flags_logic32(1);
        return call(36, 0x4396, 0x2e462);
    case 0x2e462:
        CPU.d[0] &= 7;
        CPU.d[2] = add32(m68k_read32(NOW) + CPU.d[0], 5);
        m68k_write32(NEXT, CPU.d[2]);
        flags_logic32(CPU.d[2]);
        return resume(84, 0x2e47a);
    case 0x2e47a:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x2e4f8 : 0x2e47e);
    case 0x2e47e:
        m68k_write16(sp, -1);
        result(0);
        push_long(0);
        return call(62, 0x2de7a, 0x2e48c);
    case 0x2e48c:
        CPU.a[7] += 4;
        CPU.a[2] = CPU.a[0];
        return resume(30, 0x2e4f4);
    case 0x2e492:
        m68k_write32(CURRENT_TEAM, team);
        m68k_write16(sp, m68k_read16(team + TEAM_HOUSE));
        flags_logic16(m68k_read16(sp));
        return call(64, 0x2291e, 0x2e4a2);
    case 0x2e4a2:
        m68k_write32(HOUSE_PTR, CPU.a[0]);
        move_word(2, m68k_read16(CPU.a[0] + 4));
        CPU.z = !(CPU.d[2] & 8);
        return resume(50, CPU.z ? 0x2e4de : 0x2e4b2);
    case 0x2e4b2:
        flags_logic16(m68k_read16(team + 28));
        return resume(22, CPU.z ? 0x2e4b8 : 0x2e4da);
    case 0x2e4b8: case 0x2e4c8: {
        bool execute = m68k_cur_block == 0x2e4c8;
        CPU.a[execute ? 2 : 0] = team + 30;
        m68k_write32(sp, team + 30);
        flags_logic32(team + 30);
        return execute ? call(56, 0x16ef0, 0x2e4d4) : call(56, 0x16edc, 0x2e4c4);
    }
    case 0x2e4c4:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x2e4de : 0x2e4c8);
    case 0x2e4d4:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x2e4f8 : 0x2e4d8);
    case 0x2e4d8: return resume(10, 0x2e4de);
    case 0x2e4da:
        m68k_write16(team + 28, sub16(m68k_read16(team + 28), 1));
        return resume(16, 0x2e4de);
    case 0x2e4de:
        result(0);
        m68k_write32(sp, 0);
        return call(48, 0x2de9e, 0x2e4e8);
    case 0x2e4e8:
        CPU.a[2] = CPU.a[0];
        flags_logic16(m68k_read16(STOP));
        return resume(30, CPU.z ? 0x2e4f4 : 0x2e4f2);
    case 0x2e4f2:
        CPU.a[2] = 0;
        return resume(8, 0x2e4f4);
    case 0x2e4f4:
        result(team);
        return resume(14, CPU.z ? 0x2e4f8 : 0x2e492);
    case 0x2e4f8:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn team_tick_lookup(uint32_t pc) {
    return pc >= 0x2e444 && pc <= 0x2e4f8 ? team_tick : NULL;
}
