/* Helpers for area damage and retaliation. */
#include "unit_internal.h"

/* $043672. Team numbers are one-based in the unit record, with
 * zero meaning that this unit reacts to an attack individually. */
static uint32_t unit_team(void) {
    switch (m68k_cur_block) {
    case 0x43672:
        push_long(CPU.a[2]);
        CPU.a[1] = m68k_read32(CPU.a[7] + 8);
        CPU.a[2] = 0;
        result(CPU.a[1]);
        return resume(52, CPU.z ? 0x43698 : 0x4367e);
    case 0x4367e:
        flags_logic8(m68k_read8(CPU.a[1] + TEAM_NUMBER));
        return resume(22, CPU.z ? 0x43698 : 0x43684);
    case 0x43684:
        word(0, sub16(sx8(m68k_read8(CPU.a[1] + TEAM_NUMBER)), 1));
        push_word(CPU.d[0]);
        return call(62, 0x2e080, 0x43694);
    case 0x43694:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        return resume(20, 0x43698);
    case 0x43698:
        CPU.a[0] = CPU.a[2];
        CPU.a[2] = restore();
        return return_to_caller(32);
    default: abort();
    }
}

/* $01B160. Remove only terrain class 11. Keep the overlay and
 * the high cell flags, clear the occupant, then update the map. */
static uint32_t remove_wall(void) {
    switch (m68k_cur_block) {
    case 0x1b160:
        push_long(CPU.d[3]);
        word(3, m68k_read16(CPU.a[7] + 8));
        push_word(CPU.d[3]);
        return call(64, 0x57e6, 0x1b16e);
    case 0x1b16e:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], 11);
        return resume(38, CPU.z ? 0x1b176 : 0x1b1cc);
    case 0x1b176: {
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.d[2] = lsl32(sx16(CPU.d[3]), 2);
        uint32_t cell = CPU.a[0] + CPU.d[2];
        uint16_t replacement = m68k_read16(0xffc234) & 511;
        m68k_write16(cell, (m68k_read16(cell) & 0xfe00) | replacement);
        m68k_write8(cell + 2, m68k_read8(cell + 2) & 0xc8);
        CPU.d[0] = 0;
        m68k_write8(cell + 3, 0);
        push_word(0);
        push_word(0);
        push_word(CPU.d[3]);
        return call(298, 0x19a8c, 0x1b1c6);
    }
    case 0x1b1c6:
        CPU.a[7] += 6;
        result(1);
        return resume(34, 0x1b1ce);
    case 0x1b1cc:
        result(0);
        return resume(8, 0x1b1ce);
    case 0x1b1ce:
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(28);
    default: abort();
    }
}

/* $02365C. Mark the house as attacked. For an already alerted AI
 * house this is a no-op. The human warning has its own cooldown. */
static uint32_t alert_house(void) {
    switch (m68k_cur_block) {
    case 0x2365c:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[7] + 20));
        slot_word(CPU.d[3]);
        return call(100, 0x2291e, 0x2366e);
    case 0x2366e:
        CPU.a[2] = CPU.a[0];
        cmp16(CPU.d[3], m68k_read16(PLAYER_HOUSE));
        return resume(30, CPU.z ? 0x23688 : 0x23678);
    case 0x23678:
        move_word(0, m68k_read16(CPU.a[2] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & 4);
        return resume(30, CPU.z ? 0x23688 : 0x23682);
    case 0x23682:
        result(0);
        return resume(18, 0x23718);
    case 0x23688: {
        uint32_t flags = CPU.a[2] + OBJECT_FLAGS;
        m68k_write8(flags + 1, m68k_read8(flags + 1) | 4);
        move_word(0, m68k_read16(flags));
        CPU.z = !(CPU.d[0] & 2);
        return resume(50, CPU.z ? 0x236b0 : 0x23698);
    }
    case 0x23698:
        flags_logic16(m68k_read16(CPU.a[2] + 0x2c));
        return resume(22, CPU.z ? 0x2369e : 0x23716);
    case 0x2369e:
        slot_word(48);
        return call(40, 0xa8de, 0x236a8);
    case 0x236a8:
        m68k_write16(CPU.a[2] + 0x2c, 8);
        flags_logic16(8);
        return resume(26, 0x23716);
    case 0x236b0:
        slot_word(0);
        push_word(CPU.d[3]);
        CPU.d[0] = 0;
        push_long(0);
        return call(72, 0x4321c, 0x236c0);
    case 0x236c0:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        CPU.a[3] = UNIT_TYPES;
        return resume(50, 0x23712);
    case 0x236cc:
        word(0, lsl16(sx8(m68k_read8(CPU.a[2] + OBJECT_TYPE)), 2));
        CPU.a[1] = m68k_read32(CPU.a[3] + sx16(CPU.d[0]));
        cmp16(m68k_read16(CPU.a[1] + PROJECTILE), 0xffff);
        return resume(78, CPU.z ? 0x23706 : 0x236e0);
    case 0x236e0:
        cmp8(m68k_read8(CPU.a[2] + ACTION), 3);
        return resume(30, CPU.z ? 0x236e8 : 0x236f0);
    case 0x236e8:
        /* Two reads of the same field at distinct block boundaries. */
        cmp8(m68k_read8(CPU.a[2] + ACTION), 8);
        return resume(30, CPU.z ? 0x236f8 : 0x236f0);
    case 0x236f0:
        cmp8(m68k_read8(CPU.a[2] + ACTION), 4);
        return resume(30, CPU.z ? 0x236f8 : 0x23706);
    case 0x236f8:
        slot_word(11);
        push_long(CPU.a[2]);
        return call(54, 0x436a0, 0x23704);
    case 0x23704:
        CPU.a[7] += 4;
        return resume(16, 0x23706);
    case 0x23706:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x43246, 0x23710);
    case 0x23710:
        CPU.a[2] = CPU.a[0];
        return resume(4, 0x23712);
    case 0x23712:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x23716 : 0x236cc);
    case 0x23716:
        result(1);
        return resume(8, 0x23718);
    case 0x23718:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

native_fn alerts_lookup(uint32_t pc) {
    if (pc >= 0x43672 && pc <= 0x43698) return unit_team;
    if (pc >= 0x1b160 && pc <= 0x1b1ce) return remove_wall;
    if (pc >= 0x2365c && pc <= 0x23718) return alert_house;
    return NULL;
}
