/* Team records and multi-block EMC team callbacks. */
#include "unit_internal.h"

/* Team IDs are zero-based. The byte on a member is one-based so that
 * zero denotes an unassigned unit. Join and leave return spare capacity. */
static uint32_t membership(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x2e080:
        move_word(1, m68k_read16(sp + 4));
        return resume(22, CPU.n ? 0x2e0a4 : 0x2e086);
    case 0x2e086:
        cmp16(CPU.d[1], 16);
        return resume(22, cond_ge() ? 0x2e0a4 : 0x2e08c);
    case 0x2e08c: {
        uint32_t id = sx16(CPU.d[1]);
        CPU.d[0] = id * 20;
        CPU.d[1] = add32(id * 64, CPU.d[0]);
        CPU.a[0] = m68k_read32(TEAM_TABLE) + CPU.d[1];
        return return_to_caller(116);
    }
    case 0x2e0a4:
        CPU.a[0] = 0;
        return return_to_caller(24);
    case 0x2e3dc:
        CPU.a[0] = m68k_read32(sp + 4);
        CPU.a[1] = m68k_read32(sp + 8);
        result(CPU.a[0]);
        return resume(46, CPU.z ? 0x2e3ec : 0x2e3e8);
    case 0x2e3e8:
        result(CPU.a[1]);
        return resume(14, CPU.z ? 0x2e3ec : 0x2e3f0);
    case 0x2e3ec:
        result(0);
        return return_to_caller(24);
    case 0x2e3f0: {
        uint32_t team = CPU.a[0];
        m68k_write8(CPU.a[1] + TEAM_NUMBER, m68k_read16(team) + 1);
        uint16_t size = m68k_read16(team + TEAM_COUNT) + 1;
        m68k_write16(team + TEAM_COUNT, size);
        word(0, sub16(m68k_read16(team + TEAM_MAX), size));
        return return_to_caller(84);
    }
    case 0x2e406:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(sp + 4);
        result(CPU.a[2]);
        return resume(44, CPU.z ? 0x2e43c : 0x2e410);
    case 0x2e410:
        flags_logic8(m68k_read8(CPU.a[2] + TEAM_NUMBER));
        return resume(22, CPU.z ? 0x2e43c : 0x2e416);
    case 0x2e416:
        word(0, sub16(sx8(m68k_read8(CPU.a[2] + TEAM_NUMBER)), 1));
        push_word(CPU.d[0]);
        return call(62, 0x2e080, 0x2e426);
    case 0x2e426: {
        CPU.a[7] += 2;
        uint32_t team = CPU.a[0];
        uint16_t size = m68k_read16(team + TEAM_COUNT) - 1;
        m68k_write16(team + TEAM_COUNT, size);
        m68k_write8(CPU.a[2] + TEAM_NUMBER, 0);
        word(0, sub16(m68k_read16(team + TEAM_MAX), size));
        return resume(82, 0x2e43e);
    }
    case 0x2e43c:
        result(0);
        return resume(8, 0x2e43e);
    case 0x2e43e:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

/* TEAM[3]. Prefer the nearest free unit (A3, D3). Until one is found
 * consider members of teams whose count is at or below +06 (A4, D4).
 * A distance of zero doubles as the original "no best distance" value.
 * The saved team and type-table pointers are locals in the A6 frame. */
static uint32_t recruit(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t frame = CPU.a[6];
    switch (pc) {
    case 0x2e544:
        save(frame);
        CPU.a[6] = CPU.a[7];
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 12;
        CPU.a[3] = CPU.a[4] = CPU.d[3] = CPU.d[4] = 0;
        CPU.a[0] = m68k_read32(CURRENT_TEAM);
        m68k_write32(CPU.a[6] - 36, CPU.a[0]);
        word(0, m68k_read16(CPU.a[0] + TEAM_COUNT));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0] + TEAM_MAX));
        return resume(206, cond_lt() ? 0x2e570 : 0x2e56c);
    case 0x2e56c:
        return resume(10, 0x2e670);
    case 0x2e570:
        CPU.a[1] = m68k_read32(frame - 36);
        word(6, m68k_read16(CPU.a[1] + TEAM_MOVEMENT));
        CPU.d[7] = m68k_read32(CPU.a[1] + TEAM_POSITION);
        slot_word(m68k_read16(PLAYER_HOUSE));
        CPU.a[1] = m68k_read32(frame - 36);
        push_word(m68k_read16(CPU.a[1] + TEAM_HOUSE));
        return call(126, 0x23720, 0x2e590);
    case 0x2e590:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        return call(52, 0x2069e, 0x2e59a);
    case 0x2e59a:
        CPU.a[2] = CPU.a[0];
        m68k_write32(frame - 40, UNIT_TYPES);
        flags_logic32(UNIT_TYPES);
        return resume(38, 0x2e64a);
    case 0x2e5a8:
        CPU.a[0] = m68k_read32(frame - 36);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0] + TEAM_HOUSE));
        return resume(54, CPU.z ? 0x2e5ba : 0x2e642);
    case 0x2e5ba:
        word(0, lsl16(sx8(m68k_read8(CPU.a[2] + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(m68k_read32(frame - 40) + sx16(CPU.d[0]));
        cmp16(CPU.d[6], m68k_read16(CPU.a[0] + MOVEMENT_CLASS));
        return resume(86, CPU.z ? 0x2e5d0 : 0x2e642);
    case 0x2e5d0:
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 0x200);
        return resume(38, CPU.z ? 0x2e5dc : 0x2e642);
    case 0x2e5dc:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? 0x2e642 : 0x2e5e4);
    case 0x2e5e4:
        flags_logic8(m68k_read8(CPU.a[2] + TEAM_NUMBER));
        return resume(22, CPU.z ? 0x2e5ea : 0x2e608);
    case 0x2e5ea: case 0x2e626:
        slot_long(m68k_read32(CPU.a[2] + POSITION));
        push_long(CPU.d[7]);
        return call(66, 0x115ce, pc + 12);
    case 0x2e5f6: case 0x2e632:
        CPU.a[7] += 4;
        word(5, CPU.d[0]);
        cmp16(CPU.d[5], CPU.d[pc == 0x2e5f6 ? 3 : 4]);
        return resume(34, pc + (cond_lt() ? 12 : 8));
    case 0x2e5fe: case 0x2e63a:
        flags_logic16(CPU.d[pc == 0x2e5fe ? 3 : 4]);
        return resume(14, CPU.z ? pc + 4 : 0x2e642);
    case 0x2e602: case 0x2e63e: {
        unsigned best = pc == 0x2e602 ? 3 : 4;
        move_word(best, CPU.d[5]);
        CPU.a[best] = CPU.a[2];
        return resume(best == 3 ? 18 : 8, 0x2e642);
    }
    case 0x2e608:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x2e60c : 0x2e642);
    case 0x2e60c:
        word(0, sub16(sx8(m68k_read8(CPU.a[2] + TEAM_NUMBER)), 1));
        slot_word(CPU.d[0]);
        return call(60, 0x2e080, 0x2e61c);
    case 0x2e61c:
        word(0, m68k_read16(CPU.a[0] + TEAM_COUNT));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0] + TEAM_MIN));
        return resume(34, cond_gt() ? 0x2e642 : 0x2e626);
    case 0x2e642:
        return call(28, 0x206ae, 0x2e648);
    case 0x2e648:
        CPU.a[2] = CPU.a[0];
        return resume(4, 0x2e64a);
    case 0x2e64a:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x2e650 : 0x2e5a8);
    case 0x2e650:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x2e654 : 0x2e656);
    case 0x2e654:
        CPU.a[3] = CPU.a[4];
        return resume(4, 0x2e656);
    case 0x2e656:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x2e670 : 0x2e65a);
    case 0x2e65a:
        slot_long(CPU.a[3]);
        return call(40, 0x2e406, 0x2e662);
    case 0x2e662:
        slot_long(CPU.a[3]);
        push_long(m68k_read32(frame - 36));
        return call(66, 0x2e3dc, 0x2e66e);
    case 0x2e66e:
        return resume(10, 0x2e672);
    case 0x2e670:
        result(0);
        return resume(8, 0x2e672);
    case 0x2e672:
        CPU.a[7] = frame - 32;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        CPU.a[6] = restore();
        return return_to_caller(104);
    default: abort();
    }
}

/* TEAM[4]. First pass averages integer X and Y for members of this
 * team. The second averages their rounded distances from that centre.
 * If an active team is within ten tiles of its target, set state 2. */
static uint32_t team_centre(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2e67c:
        save(CPU.a[2]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.d[0] = CPU.d[3] = CPU.d[4] = CPU.d[5] = CPU.d[6] = 0;
        slot_word(0xffff);
        CPU.a[0] = m68k_read32(CURRENT_TEAM);
        push_word(m68k_read16(CPU.a[0] + TEAM_HOUSE));
        push_long(0);
        return call(184, 0x4321c, 0x2e6a2);
    case 0x2e6a2: case 0x2e734:
        CPU.a[7] += 6;
        return resume(26, pc == 0x2e6a2 ? 0x2e6de : 0x2e766);
    case 0x2e6a6: case 0x2e738: {
        unsigned reg = pc == 0x2e6a6 ? 1 : 0;
        CPU.a[reg] = m68k_read32(CURRENT_TEAM);
        word(0, sub16(sx8(m68k_read8(CPU.a[2] + TEAM_NUMBER)), 1));
        cmp16(CPU.d[0], m68k_read16(CPU.a[reg]));
        if (reg == 1) return resume(62, CPU.z ? 0x2e6b8 : 0x2e6d4);
        return resume(62, CPU.z ? 0x2e74a : 0x2e75c);
    }
    case 0x2e6b8: {
        uint32_t position = m68k_read32(CPU.a[2] + POSITION);
        word(3, CPU.d[3] + 1);
        word(4, CPU.d[4] + ((position >> 8) & 255));
        CPU.d[0] = position >> 24;
        word(5, add16(CPU.d[5], CPU.d[0]));
        return resume(112, 0x2e6d4);
    }
    case 0x2e6d4: case 0x2e75c:
        result(0);
        slot_long(0);
        return call(48, 0x43246, pc + 10);
    case 0x2e6de: case 0x2e766:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        if (pc == 0x2e6de) return resume(18, CPU.z ? 0x2e6e4 : 0x2e6a6);
        return resume(18, CPU.z ? 0x2e76c : 0x2e738);
    case 0x2e6e4:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x2e7b6 : 0x2e6ea);
    case 0x2e6ea: case 0x2e76c:
        word(1, CPU.d[pc == 0x2e6ea ? 4 : 6]);
        move_word(0, CPU.d[3]);
        return call(36, 0x49bd8, pc + 10);
    case 0x2e6f4:
        word(4, CPU.d[1]);
        word(1, CPU.d[5]);
        move_word(0, CPU.d[3]);
        return call(40, 0x49bd8, 0x2e700);
    case 0x2e700:
        word(5, CPU.d[1]);
        CPU.d[2] = (uint16_t)CPU.d[4];
        CPU.d[0] = lsl32((CPU.d[5] << 16) | CPU.d[2], 8);
        CPU.a[1] = m68k_read32(CURRENT_TEAM);
        m68k_write32(CPU.a[1] + TEAM_POSITION, CPU.d[0]);
        slot_word(0xffff);
        CPU.a[1] = m68k_read32(CURRENT_TEAM);
        push_word(m68k_read16(CPU.a[1] + TEAM_HOUSE));
        result(0);
        push_long(0);
        return call(196, 0x4321c, 0x2e734);
    case 0x2e74a:
        slot_long(m68k_read32(CPU.a[0] + TEAM_POSITION));
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(78, 0x115c2, 0x2e758);
    case 0x2e758:
        CPU.a[7] += 4;
        word(6, add16(CPU.d[6], CPU.d[0]));
        return resume(20, 0x2e75c);
    case 0x2e776:
        word(6, CPU.d[1]);
        CPU.a[0] = m68k_read32(CURRENT_TEAM);
        flags_logic16(m68k_read16(CPU.a[0] + TEAM_TARGET));
        return resume(46, CPU.z ? 0x2e7b6 : 0x2e784);
    case 0x2e784:
        flags_logic16(m68k_read16(CPU.a[0] + TEAM_STATE));
        return resume(22, CPU.z ? 0x2e7b6 : 0x2e78a);
    case 0x2e78a:
        slot_word(m68k_read16(CPU.a[0] + TEAM_TARGET));
        return call(44, 0x2e1f6, 0x2e794);
    case 0x2e794:
        slot_word(CPU.d[0]);
        word(5, add16(CPU.d[5] << 6, CPU.d[4]));
        push_word(CPU.d[5]);
        return call(64, 0x114ec, 0x2e7a2);
    case 0x2e7a2:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], 10);
        return resume(38, cond_gt() ? 0x2e7b6 : 0x2e7aa);
    case 0x2e7aa:
        CPU.a[0] = m68k_read32(CURRENT_TEAM);
        m68k_write16(CPU.a[0] + TEAM_STATE, 2);
        flags_logic16(2);
        return resume(36, 0x2e7b6);
    case 0x2e7b6:
        move_word(0, CPU.d[6]);
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(88);
    default: abort();
    }
}

/* TEAM[5]. A member ahead of the centre gets two tiles of slack.
 * The cartridge draws two random offsets, taking X from the first
 * and Y from the second. D3 counts the members sent to regroup. */
static uint32_t regroup(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2e7c0:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 40);
        CPU.d[3] = 0;
        CPU.a[3] = m68k_read32(CURRENT_TEAM);
        word(4, unit_argument(CPU.a[2]));
        slot_word(0xffff);
        push_word(m68k_read16(CPU.a[3] + TEAM_HOUSE));
        push_long(0);
        return call(242, 0x4321c, 0x2e7ee);
    case 0x2e7ee:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        CPU.a[4] = CPU.d[0] = lsl32((uint16_t)CPU.d[4], 4);
        return resume(62, 0x2e8f6);
    case 0x2e7fe:
        word(0, sub16(sx8(m68k_read8(CPU.a[2] + TEAM_NUMBER)), 1));
        cmp16(CPU.d[0], m68k_read16(CPU.a[3]));
        return resume(42, CPU.z ? 0x2e80c : 0x2e8ea);
    case 0x2e80c:
        slot_word(m68k_read16(CPU.a[2] + MOVE_TARGET));
        return call(44, 0x2e256, 0x2e816);
    case 0x2e816:
        CPU.d[7] = CPU.d[0];
        slot_long(m68k_read32(CPU.a[3] + TEAM_POSITION));
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(82, 0x115c2, 0x2e826);
    case 0x2e826:
        CPU.a[7] += 4;
        word(6, CPU.d[0]);
        flags_logic16(m68k_read16(CPU.a[2] + MOVE_TARGET));
        return resume(42, CPU.z ? 0x2e852 : 0x2e830);
    case 0x2e830:
        slot_long(CPU.d[7]);
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(66, 0x115c2, 0x2e83c);
    case 0x2e83c:
        CPU.a[7] += 4;
        word(5, CPU.d[0]);
        slot_long(CPU.d[7]);
        push_long(m68k_read32(CPU.a[3] + TEAM_POSITION));
        return call(86, 0x115c2, 0x2e84c);
    case 0x2e84c:
        CPU.a[7] += 4;
        move_word(7, CPU.d[0]);
        return resume(30, 0x2e856);
    case 0x2e852:
        CPU.d[5] = CPU.d[7] = 64;
        flags_logic32(64);
        return resume(12, 0x2e856);
    case 0x2e856: case 0x2e86a:
        cmp16(CPU.d[5], CPU.d[7]);
        if (pc == 0x2e856) return resume(14, cond_cc() ? 0x2e86a : 0x2e85a);
        return resume(14, cond_cs() ? 0x2e8dc : 0x2e86e);
    case 0x2e85a:
        CPU.d[0] = add32((uint16_t)CPU.d[4], 2);
        CPU.d[6] &= 0xffff;
        cmp32(CPU.d[6], CPU.d[0]);
        return resume(56, cond_gt() ? 0x2e872 : 0x2e86a);
    case 0x2e86e:
        cmp16(CPU.d[6], CPU.d[4]);
        return resume(14, cond_ls() ? 0x2e8dc : 0x2e872);
    case 0x2e872: case 0x2e8dc:
        slot_word(pc == 0x2e872 ? 1 : 3);
        push_long(CPU.a[2]);
        return call(54, 0x436a0, pc + 12);
    case 0x2e87e: case 0x2e894:
        CPU.a[7] += pc == 0x2e87e ? 4 : 8;
        if (pc == 0x2e87e) slot_word(3);
        else push_long(CPU.d[0]);
        push_word(1);
        push_word(CPU.a[4]);
        push_long(m68k_read32(CPU.a[3] + TEAM_POSITION));
        return call(pc == 0x2e87e ? 106 : 108, 0x11688, pc == 0x2e87e ? 0x2e894 : 0x2e8a8);
    case 0x2e8a8:
        CPU.a[7] += 8;
        CPU.d[2] = (restore() >> 8) & 255;
        CPU.d[0] = add16((CPU.d[0] >> 24) * 64, CPU.d[2]);
        push_word(CPU.d[0]);
        return call(158, 0x2e17c, 0x2e8ca);
    case 0x2e8ca:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_long(CPU.a[2]);
        return call(66, 0x47d18, 0x2e8d6);
    case 0x2e8d6: case 0x2e8e8:
        CPU.a[7] += 4;
        if (pc == 0x2e8d6) word(3, add16(CPU.d[3], 1));
        return resume(pc == 0x2e8d6 ? 34 : 16, 0x2e8ea);
    case 0x2e8ea:
        result(0);
        slot_long(0);
        return call(48, 0x43246, 0x2e8f4);
    case 0x2e8f4:
        CPU.a[2] = CPU.a[0];
        return resume(4, 0x2e8f6);
    case 0x2e8f6:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x2e8fc : 0x2e7fe);
    case 0x2e8fc:
        move_word(0, CPU.d[3]);
        CPU.a[7] += 4;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(112);
    default: abort();
    }
}

/* TEAM[6]. Search with a private cursor so the nested candidate scans
 * cannot overwrite our place. Only recompute +18 on a changed target. */
static uint32_t choose_target(void) {
    uint32_t frame = CPU.a[6];
    switch (m68k_cur_block) {
    case 0x2e906:
        save(frame);
        CPU.a[6] = CPU.a[7];
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 12;
        CPU.a[2] = m68k_read32(CURRENT_TEAM);
        slot_word(0xffff);
        push_word(m68k_read16(CPU.a[2] + TEAM_HOUSE));
        save(CPU.a[6] - 18);
        return call(158, 0x4321c, 0x2e928);
    case 0x2e928:
        CPU.a[7] += 6;
        return resume(26, 0x2e9b0);
    case 0x2e92e:
        word(0, sub16(sx8(m68k_read8(CPU.a[3] + TEAM_NUMBER)), 1));
        cmp16(CPU.d[0], m68k_read16(CPU.a[2]));
        return resume(42, CPU.z ? 0x2e93a : 0x2e9a4);
    case 0x2e93a:
        cmp16(m68k_read16(CPU.a[2] + TEAM_ORDER), 3);
        return resume(30, CPU.z ? 0x2e942 : 0x2e946);
    case 0x2e942: case 0x2e946:
        result(m68k_cur_block == 0x2e942 ? 4 : 0);
        return resume(CPU.z ? 8 : 18, 0x2e948);
    case 0x2e948:
        slot_word(CPU.d[0]);
        push_long(CPU.a[3]);
        return call(50, 0x48f00, 0x2e952);
    case 0x2e952:
        CPU.a[7] += 4;
        move_word(3, CPU.d[0]);
        return resume(30, CPU.z ? 0x2e9a4 : 0x2e958);
    case 0x2e958:
        CPU.d[3] &= 0xffff;
        CPU.d[0] = sx16(m68k_read16(CPU.a[2] + TEAM_TARGET));
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(44, CPU.z ? 0x2e9a0 : 0x2e968);
    case 0x2e968:
        m68k_write16(CPU.a[2] + TEAM_TARGET, CPU.d[3]);
        slot_word(CPU.d[3]);
        return call(48, 0x2e1f6, 0x2e974);
    case 0x2e974:
        slot_word(CPU.d[0]);
        CPU.d[0] = position_tile(m68k_read32(CPU.a[3] + POSITION));
        push_word(CPU.d[0]);
        return call(170, 0x1b03a, 0x2e99c);
    case 0x2e99c:
        m68k_write16(CPU.a[2] + TEAM_STATE, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(12, 0x2e9a0);
    case 0x2e9a0:
        move_word(0, CPU.d[3]);
        return resume(14, 0x2e9ba);
    case 0x2e9a4:
        CPU.a[1] = frame - 18;
        slot_long(CPU.a[1]);
        return call(56, 0x43246, 0x2e9b0);
    case 0x2e9b0:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x2e9b8 : 0x2e92e);
    case 0x2e9b8:
        result(0);
        return resume(8, 0x2e9ba);
    case 0x2e9ba:
        CPU.a[7] = frame - 12;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[6] = restore();
        return return_to_caller(64);
    default: abort();
    }
}

/* TEAM[7]. Approach from a random bearing within weapon range.
 * Use the target tile itself when the offset tile is occupied. */
static uint32_t attack_order(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2e9c4:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CURRENT_TEAM);
        flags_logic16(m68k_read16(CPU.a[2] + TEAM_TARGET));
        return resume(126, CPU.z ? 0x2e9d6 : 0x2e9da);
    case 0x2e9d6:
        return resume(10, 0x2eb5c);
    case 0x2e9da:
        slot_word(m68k_read16(CPU.a[2] + TEAM_TARGET));
        return call(44, 0x2e256, 0x2e9e4);
    case 0x2e9e4:
        CPU.d[3] = CPU.d[0];
        slot_word(0xffff);
        push_word(m68k_read16(CPU.a[2] + TEAM_HOUSE));
        result(0);
        push_long(0);
        return call(84, 0x4321c, 0x2e9f8);
    case 0x2e9f8:
        CPU.a[7] += 6;
        CPU.a[3] = CPU.a[0];
        CPU.a[4] = UNIT_TYPES;
        CPU.d[2] = (CPU.d[3] >> 8) & 255;
        CPU.d[6] = add32((CPU.d[3] >> 24) * 64, CPU.d[2]);
        return resume(154, 0x2eb56);
    case 0x2ea20:
        word(2, sub16(sx8(m68k_read8(CPU.a[3] + TEAM_NUMBER)), 1));
        cmp16(CPU.d[2], m68k_read16(CPU.a[2]));
        return resume(42, CPU.z ? 0x2ea2e : 0x2eb4a);
    case 0x2ea2e:
        flags_logic16(m68k_read16(CPU.a[2] + TEAM_TARGET));
        return resume(22, CPU.z ? 0x2eb3c : 0x2ea36);
    case 0x2ea36:
        word(2, lsl16(sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE)), 2));
        CPU.a[1] = m68k_read32(CPU.a[4] + sx16(CPU.d[2]));
        word(4, lsl16(m68k_read16(CPU.a[1] + RANGE), 8));
        flags_logic8(m68k_read8(CPU.a[3] + ACTION));
        return resume(96, CPU.z ? 0x2ea4e : 0x2ea82);
    case 0x2ea4e:
        CPU.a[0] = CPU.d[0] = CPU.a[2];
        CPU.d[2] = sx16(m68k_read16(CPU.a[2] + TEAM_TARGET));
        cmp32(m68k_read16(CPU.a[3] + ATTACK_TARGET), CPU.d[2]);
        return resume(68, CPU.z ? 0x2ea66 : 0x2ea82);
    case 0x2ea66:
        flags_logic16(m68k_read16(CPU.a[3] + MOVE_TARGET));
        return resume(22, CPU.z ? 0x2ea6e : 0x2eb4a);
    case 0x2ea6e:
        slot_long(CPU.d[3]);
        push_long(m68k_read32(CPU.a[3] + POSITION));
        return call(66, 0x115ce, 0x2ea7a);
    case 0x2ea7a:
        CPU.a[7] += 4;
        cmp16(CPU.d[4], CPU.d[0]);
        return resume(30, cond_le() ? 0x2eb4a : 0x2ea82);
    case 0x2ea82:
        flags_logic8(m68k_read8(CPU.a[3] + ACTION));
        return resume(22, CPU.z ? 0x2ea96 : 0x2ea88);
    case 0x2ea88: case 0x2eb3c:
        slot_word(pc == 0x2ea88 ? 0 : 3);
        push_long(CPU.a[3]);
        return call(54, 0x436a0, pc + 12);
    case 0x2ea94: case 0x2eb48:
        CPU.a[7] += 4;
        return resume(16, pc + 2);
    case 0x2ea96:
        slot_word(127);
        push_word(0);
        return call(54, 0x437e, 0x2eaa4);
    case 0x2eaa4:
        CPU.a[7] += 2;
        CPU.d[0] = sx16(CPU.d[0]);
        push_long(CPU.d[0]);
        push_long(m68k_read32(CPU.a[3] + POSITION));
        push_long(CPU.d[3]);
        return call(102, 0x115f4, 0x2eab6);
    case 0x2eab6:
        CPU.a[7] += 8;
        word(2, CPU.d[0]);
        CPU.d[2] += restore();
        word(2, sub16(CPU.d[2], 64));
        move_word(5, CPU.d[2]);
        return resume(62, CPU.n ? 0x2eac4 : 0x2eac8);
    case 0x2eac4:
        word(5, add16(CPU.d[5], 256));
        return resume(12, 0x2eac8);
    case 0x2eac8: case 0x2ead4:
        if (pc == 0x2eac8) slot_word(CPU.d[4]);
        else {
            CPU.a[7] += 6;
            push_long(CPU.d[0]);
            push_word(CPU.d[4]);
        }
        push_word(CPU.d[5]);
        push_long(CPU.d[3]);
        return call(pc == 0x2eac8 ? 60 : 92, 0x1162e, pc == 0x2eac8 ? 0x2ead4 : 0x2eae4);
    case 0x2eae4:
        CPU.a[7] += 8;
        CPU.d[4] = (CPU.d[0] >> 24) * 64;
        CPU.d[0] = (restore() >> 8) & 255;
        CPU.d[4] = add16(CPU.d[4], CPU.d[0]);
        slot_word(CPU.d[4]);
        return call(160, 0x1a8d8, 0x2eb08);
    case 0x2eb08:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x2eb0c : 0x2eb14);
    case 0x2eb0c: case 0x2eb14:
        slot_word(3);
        push_word(CPU.d[pc == 0x2eb0c ? 4 : 6]);
        return resume(pc == 0x2eb0c ? 32 : 22, 0x2eb1a);
    case 0x2eb1a:
        return call(28, 0x2e17c, 0x2eb20);
    case 0x2eb20:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_long(CPU.a[3]);
        return call(66, 0x47d18, 0x2eb2c);
    case 0x2eb2c:
        CPU.a[7] += 4;
        slot_word(m68k_read16(CPU.a[2] + TEAM_TARGET));
        push_long(CPU.a[3]);
        return call(74, 0x47bcc, 0x2eb3a);
    case 0x2eb3a:
        return resume(10, 0x2eb48);
    case 0x2eb4a:
        result(0);
        slot_long(0);
        return call(48, 0x43246, 0x2eb54);
    case 0x2eb54:
        CPU.a[3] = CPU.a[0];
        return resume(4, 0x2eb56);
    case 0x2eb56:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x2eb5c : 0x2ea20);
    case 0x2eb5c:
        result(0);
        CPU.a[7] += 8;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

/* TEAM[8] changes the order and restarts the team's EMC context.
 * TEAM[9] restores the default, re-reading it after the reset. */
static uint32_t team_order(void) {
    switch (m68k_cur_block) {
    case 0x2ebb2:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(CURRENT_TEAM);
        word(0, m68k_read16(CPU.a[2] + TEAM_DEFAULT));
        cmp16(CPU.d[0], m68k_read16(CPU.a[2] + TEAM_ORDER));
        return resume(68, CPU.z ? 0x2ebee : 0x2ebc4);
    case 0x2ebc4: {
        uint16_t order = m68k_read16(CPU.a[2] + TEAM_DEFAULT);
        m68k_write16(CPU.a[2] + TEAM_ORDER, order);
        flags_logic16(order);
        save(0xffc1e0);
        save(CPU.a[2] + 0x1e);
        return call(100, 0x16e78, 0x2ebda);
    }
    case 0x2ebda:
        CPU.a[7] += 8;
        word(0, m68k_read16(CPU.a[2] + TEAM_DEFAULT));
        push_word(CPU.d[0]);
        save(CPU.a[2] + 0x1e);
        return call(90, 0x16e9c, 0x2ebec);
    case 0x2ebec:
        CPU.a[7] += 6;
        return resume(16, 0x2ebee);
    case 0x2ebee:
        result(0);
        CPU.a[2] = restore();
        return return_to_caller(36);
    case 0x2eb66:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[0] = m68k_read32(CPU.a[7] + 12);
        CPU.a[2] = m68k_read32(CURRENT_TEAM);
        word(3, unit_argument(CPU.a[0]));
        cmp16(CPU.d[3], m68k_read16(CPU.a[2] + TEAM_ORDER));
        return resume(120, CPU.z ? 0x2ebaa : 0x2eb86);
    case 0x2eb86:
        m68k_write16(CPU.a[2] + TEAM_ORDER, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        save(0xffc1e0);
        save(CPU.a[2] + 0x1e);
        return call(92, 0x16e78, 0x2eb9a);
    case 0x2eb9a:
        CPU.a[7] += 8;
        push_word(CPU.d[3]);
        save(CPU.a[2] + 0x1e);
        return call(78, 0x16e9c, 0x2eba8);
    case 0x2eba8:
        CPU.a[7] += 6;
        return resume(16, 0x2ebaa);
    case 0x2ebaa:
        result(0);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* $01B03A. Beyond ten tiles, try an offset 31..94 angle units either
 * side of the bearing toward the team. The requested distance caps at
 * twenty. The vector routine wraps its products to words. The game
 * calls it twice and takes one axis from each result. */
static void offset_vector(void) {
    CPU.d[2] = CPU.d[4] & 63;
    uint32_t position = ((CPU.d[4] & 0xfc0) << 18) + (CPU.d[2] << 8);
    CPU.d[0] = add32(position, 0x800080);
    push_long(CPU.d[0]);
}

static uint32_t approach_tile(void) {
    switch (m68k_cur_block) {
    case 0x1b03a:
        save(CPU.a[2]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        word(3, m68k_read16(CPU.a[7] + 28));
        word(4, m68k_read16(CPU.a[7] + 30));
        flags_logic16(CPU.d[3]);
        return resume(98, CPU.z ? 0x1b158 : 0x1b04c);
    case 0x1b04c:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x1b050 : 0x1b054);
    case 0x1b050:
        return resume(10, 0x1b158);
    case 0x1b054:
        push_word(CPU.d[4]);
        push_word(CPU.d[3]);
        return call(48, 0x114ec, 0x1b05e);
    case 0x1b05e:
        CPU.a[7] += 4;
        word(6, CPU.d[0]);
        push_word(CPU.d[3]);
        push_word(CPU.d[4]);
        return call(68, 0x1152a, 0x1b06c);
    case 0x1b06c:
        CPU.a[7] += 4;
        word(5, CPU.d[0]);
        cmp16(CPU.d[6], 10);
        return resume(42, cond_le() ? 0x1b158 : 0x1b078);
    case 0x1b078:
        CPU.a[2] = 0;
        return resume(8, 0x1b07a);
    case 0x1b07a:
        return call(28, 0x4396, 0x1b080);
    case 0x1b080:
        word(0, CPU.d[0] & 63);
        word(3, add16(CPU.d[0], 31));
        return call(60, 0x4396, 0x1b092);
    case 0x1b092:
        CPU.z = !(CPU.d[0] & 1);
        return resume(18, CPU.z ? 0x1b09a : 0x1b098);
    case 0x1b098:
        word(3, sub16(0, CPU.d[3]));
        return resume(4, 0x1b09a);
    case 0x1b09a:
        cmp16(CPU.d[6], 20);
        return resume(22, cond_ge() ? 0x1b0a6 : 0x1b0a0);
    case 0x1b0a0:
        result(sx16(CPU.d[6]));
        return resume(18, 0x1b0a8);
    case 0x1b0a6:
        result(20);
        return resume(8, 0x1b0a8);
    case 0x1b0a8:
        word(7, lsl16(CPU.d[0], 8));
        push_word(CPU.d[7]);
        CPU.d[3] = sx16(CPU.d[3]);
        push_word(sx16(CPU.d[5]) + CPU.d[3]);
        offset_vector();
        return call(232, 0x1162e, 0x1b0e4);
    case 0x1b0e4:
        CPU.a[7] += 8;
        push_long(CPU.d[0]);
        push_word(CPU.d[7]);
        CPU.d[5] = sx16(CPU.d[5]);
        CPU.d[3] = sx16(CPU.d[3]) + CPU.d[5];
        push_word(CPU.d[3]);
        offset_vector();
        return call(240, 0x1162e, 0x1b11e);
    case 0x1b11e:
        CPU.a[7] += 8;
        CPU.d[2] = (restore() >> 8) & 255;
        CPU.d[0] = add16((CPU.d[0] >> 24) * 64, CPU.d[2]);
        word(3, CPU.d[0]);
        push_word(CPU.d[3]);
        return call(162, 0x5798, 0x1b142);
    case 0x1b142:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x1b14c : 0x1b148);
    case 0x1b148:
        move_word(0, CPU.d[3]);
        return resume(14, 0x1b15a);
    case 0x1b14c:
        word(0, ++CPU.a[2]);
        cmp16(CPU.d[0], 4);
        return resume(42, cond_lt() ? 0x1b07a : 0x1b158);
    case 0x1b158:
        result(0);
        return resume(8, 0x1b15a);
    case 0x1b15a:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn team_lookup(uint32_t pc) {
    if (pc >= 0x1b03a && pc <= 0x1b15a) return approach_tile;
    if (pc >= 0x2e7c0 && pc <= 0x2e8fc) return regroup;
    if (pc >= 0x2e906 && pc <= 0x2e9ba) return choose_target;
    if (pc >= 0x2e9c4 && pc <= 0x2eb5c) return attack_order;
    if (pc >= 0x2eb66 && pc <= 0x2ebee) return team_order;
    if ((pc >= 0x2e080 && pc <= 0x2e0a4) || (pc >= 0x2e3dc && pc <= 0x2e43e))
        return membership;
    if (pc >= 0x2e544 && pc <= 0x2e672) return recruit;
    if (pc >= 0x2e67c && pc <= 0x2e7b6) return team_centre;
    return NULL;
}
