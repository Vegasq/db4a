/* The cartridge stores four message pointers per house and mission.
 * The mission index received by the briefing is one-based. The two
 * result messages use the zero-based index of the completed stage. */
#include "unit_internal.h"

static void scripts(unsigned house) {
    word(0, lsl16(house, 2));
    CPU.a[2] = m68k_read32(0x87f30 + sx16(CPU.d[0]));
}

static uint32_t house_theme(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1f362: case 0x1f402:
        word(0, pc == 0x1f362 ? CPU.d[4] : m68k_read16(CPU.a[7] + 16));
        cmp16(CPU.d[0], 1);
        if (pc == 0x1f362) return resume(26, CPU.z ? 0x1f372 : 0x1f36a);
        return resume(34, CPU.z ? 0x1f414 : 0x1f40c);
    case 0x1f36a: case 0x1f40c:
        cmp16(CPU.d[0], 2);
        return resume(22, pc + (CPU.z ? 14 : 6));
    case 0x1f370: case 0x1f412: return resume(10, pc + 14);
    case 0x1f372: case 0x1f414:
        push_word(25);
        return resume(24, pc + 16);
    case 0x1f378: case 0x1f41a:
        push_word(26);
        return resume(24, pc + 10);
    case 0x1f37e: case 0x1f420:
        push_word(24);
        return resume(14, pc + 4);
    case 0x1f382: case 0x1f424: return call(28, 0xa806, pc + 6);
    case 0x1f388: case 0x1f42a:
        CPU.a[7] += 2;
        return call(44, 0x2ddd6, pc + 8);
    default: abort();
    }
}

static uint32_t confirm_house(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1f340: return return_to_caller(16);
    case 0x1f342:
        save(CPU.d[4]);
        save(CPU.d[3]);
        move_word(4, m68k_read16(CPU.a[7] + 12));
        return call(68, 0x2ddca, 0x1f350);
    case 0x1f350: case 0x1f35c:
        CPU.d[3] = pc == 0x1f350 ? 7 : 15;
        flags_logic32(CPU.d[3]);
        return resume(8, pc + 2);
    case 0x1f352: case 0x1f35e:
        word(3, sub16(CPU.d[3], 1));
        return resume(18, CPU.z ? pc + 4 : pc);
    case 0x1f356: return call(28, 0x4330, 0x1f35c);
    case 0x1f390:
        m68k_write16(PLAYER_HOUSE, CPU.d[4]);
        push_word(0);
        CPU.a[1] = 0x87d74;
        word(4, lsl16(CPU.d[4], 2));
        push_long(m68k_read32(CPU.a[1] + sx16(CPU.d[4])));
        push_word(0);
        return call(134, 0x25eca, 0x1f3b0);
    case 0x1f3b0:
        CPU.a[7] += 8;
        push_word(0);
        return call(58, 0x25bb4, 0x1f3bc);
    case 0x1f3bc:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        push_word(38);
        return call(62, 0xa7d8, 0x1f3ca);
    case 0x1f3ca:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[3]);
        return resume(30, CPU.z ? 0x1f3d0 : 0x1f3d4);
    case 0x1f3d0: case 0x1f3d4:
        result(pc == 0x1f3d0);
        return resume(CPU.d[0] ? 18 : 8, 0x1f3d6);
    case 0x1f3d6:
        move_word(3, CPU.d[0]);
        return call(32, 0x264c6, 0x1f3de);
    case 0x1f3de:
        move_word(0, CPU.d[3]);
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        return return_to_caller(48);
    default: abort();
    }
}

static uint32_t mission_brief(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1f3e6:
        save_regs(3, 4, 2, 2);
        word(3, m68k_read16(CPU.a[7] + 18));
        flags_logic8(m68k_read8(0xffc194));
        return resume(74, CPU.z ? 0x1f3f6 : 0x1f432);
    case 0x1f3f6: case 0x1f4b2: return call(28, 0x2ddca, pc + 6);
    case 0x1f3fc: return call(28, 0x4330, 0x1f402);
    case 0x1f432:
        m68k_write8(0xffc194, 0);
        scripts(m68k_read16(CPU.a[7] + 16));
        push_word(1);
        CPU.a[1] = m68k_read32(CPU.a[2] + (uint16_t)CPU.d[3]*16u - 16);
        push_long(CPU.a[1]);
        CPU.d[0] = sub32((uint16_t)CPU.d[3], 1);
        push_word(CPU.d[0]);
        return call(224, 0x25eca, 0x1f468);
    case 0x1f468:
        CPU.a[7] += 8;
        push_word(0xf0);
        return call(58, 0x439a, 0x1f474);
    case 0x1f474:
        CPU.a[7] += 2;
        CPU.d[0] = lsl32((uint16_t)CPU.d[3], 4);
        CPU.a[2] += CPU.d[0] - 4;
        return resume(68, 0x1f480);
    case 0x1f480:
        push_word(1);
        return call(42, 0x25bb4, 0x1f48a);
    case 0x1f48a:
        CPU.a[7] += 2;
        word(4, CPU.d[0]);
        cmp16(CPU.d[4], 1);
        return resume(42, CPU.z ? 0x1f494 : 0x1f4ac);
    case 0x1f494:
        push_word(1);
        CPU.a[1] = m68k_read32(CPU.a[2]);
        push_long(CPU.a[1]);
        CPU.d[0] = sub32((uint16_t)CPU.d[3], 1);
        push_word(CPU.d[0]);
        return call(106, 0x260e8, 0x1f4aa);
    case 0x1f4aa:
        CPU.a[7] += 8;
        return resume(16, 0x1f4ac);
    case 0x1f4ac:
        cmp16(CPU.d[4], 1);
        return resume(22, CPU.z ? 0x1f480 : 0x1f4b2);
    case 0x1f4b8:
        push_word(38);
        return call(42, 0xa7d8, 0x1f4c2);
    case 0x1f4c2: case 0x1f4e6:
        if (pc == 0x1f4c2) CPU.a[7] += 2;
        CPU.d[4] = 0;
        flags_logic32(0);
        return pc == 0x1f4c2 ? resume(24, 0x1f4c6) : resume(8, 0x1f4e8);
    case 0x1f4c6: case 0x1f4e8: return call(28, 0x43f2, pc + 6);
    case 0x1f4cc: case 0x1f4ee:
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], pc == 0x1f4cc ? 60 : 100);
        return resume(30, CPU.c ? pc - 6 : pc + 8);
    case 0x1f4d4:
        push_word(29);
        return call(42, 0xa806, 0x1f4de);
    case 0x1f4de:
        CPU.a[7] += 2;
        return call(44, 0x2ddd6, 0x1f4e6);
    case 0x1f4f6: return call(28, 0x25dae, 0x1f4fc);
    case 0x1f4fc:
        CPU.d[0] = sub32((uint16_t)CPU.d[3], 1);
        push_word(CPU.d[0]);
        return call(66, 0x26108, 0x1f50a);
    case 0x1f50a:
        CPU.a[7] += 2;
        restore_regs(3, 4, 2, 2);
        return return_to_caller(68);
    default: abort();
    }
}

static uint32_t debrief(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    switch (pc) {
    case 0x1f512:
        fp = link_frame(12);
        m68k_write32(fp - 8, CPU.d[3]);
        m68k_write32(fp - 4, CPU.a[2]);
        scripts(m68k_read16(fp + 8));
        return call(140, 0x2ddca, 0x1f532);
    case 0x1f5a0:
        save_regs(3, 4, 2, 2);
        word(4, m68k_read16(CPU.a[7] + 18));
        scripts(m68k_read16(CPU.a[7] + 16));
        return call(140, 0x2ddca, 0x1f5be);
    case 0x1f532: case 0x1f5be: return call(28, 0x4330, pc + 6);
    case 0x1f538: case 0x1f5c4: return call(28, 0x2ddd6, pc + 6);
    case 0x1f53e: case 0x1f5ca: {
        bool win = pc == 0x1f53e;
        push_word(0);
        uint16_t stage = win ? m68k_read16(fp + 10) : CPU.d[4];
        CPU.d[0] = lsl32(stage, 4);
        CPU.a[1] = m68k_read32(CPU.a[2] + CPU.d[0] + (win ? 4 : 8));
        push_long(CPU.a[1]);
        if (win) CPU.d[0] = add32(m68k_read16(fp + 10), 1);
        push_word(win ? CPU.d[0] : CPU.d[4]);
        return win ? call(152, 0x25eca, 0x1f55e) : call(108, 0x25eca, 0x1f5e0);
    }
    case 0x1f55e: case 0x1f5e0:
        CPU.a[7] += 8;
        return resume(16, pc + 2);
    case 0x1f560: case 0x1f5e8: return call(28, 0x4d46, pc + 6);
    case 0x1f566:
        move_word(3, CPU.d[0]);
        return call(32, 0x43f2, 0x1f56e);
    case 0x1f5e2: return call(28, 0x43f2, 0x1f5e8);
    case 0x1f56e: case 0x1f5ee:
        if (pc == 0x1f5ee) word(3, CPU.d[0]);
        CPU.d[0] = (uint16_t)CPU.d[3];
        cmp32(CPU.d[0], 'A');
        if (pc == 0x1f56e) return resume(44, CPU.z ? 0x1f58c : 0x1f57a);
        return resume(48, CPU.z ? 0x1f60e : 0x1f5fc);
    case 0x1f57a: case 0x1f582: case 0x1f5fc: case 0x1f604:
        cmp32(CPU.d[0], pc == 0x1f57a || pc == 0x1f5fc ? 'B' : 'C');
        return resume(32, CPU.z ? (pc < 0x1f590 ? 0x1f58c : 0x1f60e) : pc + 8);
    case 0x1f58a: case 0x1f60c:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, pc + 2);
    case 0x1f58c:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x1f560 : 0x1f590);
    case 0x1f60e: case 0x1f612:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? (pc == 0x1f60e ? 0x1f5e2 : 0x1f5ca) : pc + 4);
    case 0x1f590: case 0x1f616: return call(28, 0x264c6, pc + 6);
    case 0x1f596:
        CPU.d[3] = m68k_read32(fp - 8);
        CPU.a[2] = m68k_read32(fp - 4);
        return leave_frame(56);
    case 0x1f61c:
        restore_regs(3, 4, 2, 2);
        return return_to_caller(52);
    default: abort();
    }
}

native_fn campaign_text_lookup(uint32_t pc) {
    if (pc < 0x1f340 || pc > 0x1f61c) return NULL;
    if ((pc >= 0x1f362 && pc < 0x1f390) || (pc >= 0x1f402 && pc < 0x1f432))
        return house_theme;
    if (pc < 0x1f3e6) return confirm_house;
    return pc < 0x1f512 ? mission_brief : debrief;
}
