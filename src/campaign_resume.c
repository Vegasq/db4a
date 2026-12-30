/* Campaign resume uses the ROM's null-terminated directory of
 * names, house selectors and scenario numbers. The editable field
 * holds ten characters and a trailing zero. */
#include "unit_internal.h"
#include "menus.h"

enum { DIRECTORY = 0x8811c, PLAYER = 0xffc278, MISSION = 0xffc04c,
       PREVIOUS = 0xffc050, FIELD = 47 };

static uint32_t lookup(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x218fe:
        save_regs(3, 5, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        CPU.d[0] = CPU.d[3] = CPU.d[4] = CPU.d[5] = 0;
        cmp32(CPU.a[2], 0);
        return resume(104, CPU.z ? 0x21a26 : 0x21914);
    case 0x21914:
        CPU.a[3] = DIRECTORY;
        return resume(30, 0x2193a);
    case 0x2191c:
        push_long(CPU.a[2]);
        word(0, lsl16(CPU.d[3], 3));
        CPU.a[0] = m68k_read32(CPU.a[3] + sx16(CPU.d[0]));
        push_long(CPU.a[0]);
        return call(92, 0x49af0, 0x2192e);
    case 0x2192e:
        CPU.a[7] += 8;
        flags_logic32(CPU.d[0]);
        return resume(30, CPU.z ? 0x21934 : 0x21938);
    case 0x21934:
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(18, 0x2193a);
    case 0x21938:
        word(3, add16(CPU.d[3], 1));
        return resume(8, 0x2193a);
    case 0x2193a:
        word(0, lsl16(CPU.d[3], 3));
        flags_logic32(m68k_read32(CPU.a[3] + sx16(CPU.d[0])));
        return resume(46, CPU.z ? 0x21948 : 0x21944);
    case 0x21944: case 0x21948:
        flags_logic16(CPU.d[4]);
        if (pc == 0x21944) return resume(14, CPU.z ? 0x2191c : 0x21948);
        return resume(14, CPU.z ? 0x21a26 : 0x2194e);
    case 0x2194e:
        CPU.a[0] = DIRECTORY + 4;
        word(1, lsl16(CPU.d[3], 3));
        result(m68k_read16(CPU.a[0] + sx16(CPU.d[1])));
        return resume(74, CPU.n ? 0x21a26 : 0x21964);
    case 0x21964:
        cmp32(CPU.d[0], 10);
        return resume(32, cond_gt() ? 0x21a26 : 0x2196e);
    case 0x2196e:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x21978 + CPU.d[0]));
        return resume(40, 0x21978 + sx16(CPU.d[0]));
    case 0x2198e:
        word(0, CPU.d[3] << 3);
        m68k_write16(PLAYER_HOUSE, m68k_read16(DIRECTORY + 4 + sx16(CPU.d[0])));
        CPU.a[0] = DIRECTORY + 6;
        word(3, CPU.d[3] << 3);
        m68k_write16(MISSION, m68k_read16(CPU.a[0] + sx16(CPU.d[3])));
        word(0, sub16(m68k_read16(MISSION), 1));
        m68k_write16(PREVIOUS, CPU.d[0]);
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(182, 0x21a26);
    case 0x219c2:
        m68k_write16(MISSION, 10);
        m68k_write16(PREVIOUS, 9);
        flags_logic32(m68k_read32(PLAYER));
        return resume(70, CPU.z ? 0x21a26 : 0x219da);
    case 0x219da:
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(18, 0x21a26);
    case 0x219de: case 0x21a08: {
        uint32_t address = pc == 0x219de ? 0xffc198 : 0xffc019;
        uint8_t old = m68k_read8(address);
        CPU.z = !(old & 1);
        m68k_write8(address, old ^ 1);
        return resume(34, 0x21a26);
    }
    case 0x219e8:
        flags_logic32(m68k_read32(PLAYER));
        return resume(30, CPU.z ? 0x21a26 : 0x219f0);
    case 0x219f0:
        CPU.a[0] = m68k_read32(PLAYER);
        result(25000);
        m68k_write32(CPU.a[0] + HOUSE_CREDITS, CPU.d[0]);
        m68k_write32(0xffc054, CPU.d[0]);
        return resume(78, 0x21a26);
    case 0x21a12:
        push_word(1);
        push_word(0x8000);
        save(0x218f2);
        return call(80, 0x22190, 0x21a24);
    case 0x21a24:
        CPU.a[7] += 8;
        return resume(16, 0x21a26);
    case 0x21a26:
        move_word(0, CPU.d[5]);
        restore_regs(3, 5, 2, 3);
        return return_to_caller(72);
    default: abort();
    }
}

static uint32_t start(void) {
    switch (m68k_cur_block) {
    case 0x215bc:
        link_frame(52);
        CPU.a[7] = CPU.a[6];
        save_regs(3, 7, 2, 5);
        CPU.a[7] -= 16;
        CPU.a[5] = CPU.a[3] = CPU.a[4] = 0;
        CPU.d[7] = CPU.d[3] = 0;
        CPU.a[2] = CPU.a[6] - FIELD;
        CPU.a[0] = 11;
        result(0);
        return resume(172, 0x215da);
    case 0x215da:
        m68k_write8(CPU.a[2]++, CPU.d[0]);
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], CPU.a[0]);
        return resume(30, CPU.c ? 0x215da : 0x215e2);
    case 0x215e2:
        CPU.d[6] = 0;
        flags_logic32(0);
        return call(36, 0x4330, 0x215ea);
    case 0x215ea:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x4792, 0x215f4);
    case 0x215f4:
        CPU.a[2] = CPU.d[0];
        return call(32, 0x4342, 0x215fc);
    case 0x215fc:
        slot_word(30);
        push_word(20);
        return call(54, 0xc7e82, 0x2160a);
    case 0x2160a:
        CPU.a[7] += 2;
        slot_word(1);
        return call(56, 0x43a2, 0x21616);
    case 0x21616: return call(28, 0x21d40, 0x2161c);
    case 0x2161c:
        slot_word(1);
        push_word(0x8000);
        save(0x215b6);
        return call(78, 0x22190, 0x2162e);
    case 0x2162e:
        CPU.a[7] += 6;
        return call(44, 0x21eb4, 0x21636);
    case 0x21636:
        slot_word(10);
        return call(40, 0xc7d0e, 0x21640);
    case 0x21640:
        slot_long(CPU.a[0]);
        return call(40, 0x4320, 0x21648);
    case 0x21648:
        menus_open(MENU_PASSWORD);
        slot_word(240);
        return call(40, 0x439a, 0x21652);
    case 0x21652:
        CPU.d[5] = CPU.d[3] = 0;
        flags_logic32(0);
        return resume(12, 0x21656);
    case 0x21656: return call(28, 0x4d46, 0x2165c);
    case 0x2165c:
        CPU.d[0] = menus_input(MENU_PASSWORD, CPU.d[0]);
        word(4, CPU.d[0]);
        CPU.d[0] = sub32(sx16(CPU.d[4]), 'A');
        return resume(46, CPU.n ? 0x21834 : 0x2166c);
    case 0x2166c:
        cmp32(CPU.d[0], 'U' - 'A');
        return resume(32, cond_gt() ? 0x21834 : 0x21676);
    case 0x21676:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x21680 + CPU.d[0]));
        return resume(40, 0x21680 + sx16(CPU.d[0]));
    default: abort();
    }
}

static uint32_t edit(void) {
    uint32_t pc = m68k_cur_block, field = CPU.a[6] - FIELD;
    switch (pc) {
    case 0x216aa: return call(28, 0x21f7e, 0x216b0);
    case 0x216b0:
        byte(3, CPU.d[0]);
        flags_logic8(CPU.d[3]);
        return resume(14, CPU.z ? 0x21836 : 0x216b6);
    case 0x216b6:
        cmp8(CPU.d[3], '!');
        return resume(22, CPU.z ? 0x216bc : 0x2170e);
    case 0x216bc:
        CPU.a[1] = field;
        slot_long(field);
        return call(56, 0x218fe, 0x216c8);
    case 0x216c8:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x216d4 : 0x216cc);
    case 0x216cc:
        CPU.d[7] = CPU.a[5] = 1;
        flags_logic32(1);
        return resume(22, 0x21836);
    case 0x216d4: case 0x21894:
        slot_word(1);
        push_word(0);
        return call(54, 0x437e, pc + 14);
    case 0x216e2: case 0x218a2:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? (pc == 0x216e2 ? 0x216f2 : 0x218b0) : pc + 6);
    case 0x216e8: case 0x218a8:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? (pc == 0x216e8 ? 0x21700 : 0x218b4) : pc + 6);
    case 0x216ee: case 0x216fc: case 0x2170a: case 0x217fe:
        return resume(10, 0x21836);
    case 0x216f2: case 0x21700: case 0x21732: case 0x2176a:
    case 0x21782: case 0x21790: case 0x2179c: case 0x217f4: case 0x2181a:
        if (pc == 0x21700) CPU.d[0] = 76;
        else if (pc == 0x2181a) CPU.d[0] = 25;
        else if (pc == 0x21732 || pc == 0x21782 || pc == 0x2179c) CPU.d[0] = 40;
        else CPU.d[0] = 26;
        slot_long(CPU.d[0]);
        return call(48, 0x2ddae, pc + 10);
    case 0x2170e:
        cmp16(CPU.d[6], 10);
        return resume(22, CPU.c ? 0x2171c : 0x21714);
    case 0x21714:
        cmp8(CPU.d[3], '<');
        return resume(22, CPU.z ? 0x2171c : 0x217f4);
    case 0x2171c:
        word(0, CPU.d[3] & 255);
        cmp16(CPU.d[0], '<');
        return resume(30, CPU.z ? 0x2172e : 0x21726);
    case 0x21726:
        cmp16(CPU.d[0], '>');
        return resume(22, CPU.z ? 0x21776 : 0x2172c);
    case 0x2172c: return resume(10, 0x2179c);
    case 0x2172e:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x2176a : 0x21732);
    case 0x2173c: case 0x21776:
        CPU.d[6] &= 65535;
        flags_logic8(m68k_read8(field + CPU.d[6]));
        if (pc == 0x2173c) return resume(36, CPU.z ? 0x21748 : 0x21766);
        return resume(36, CPU.z ? 0x21790 : 0x21782);
    case 0x21748: case 0x217d2:
        if (pc == 0x217d2) CPU.a[7] += 6;
        slot_word(1);
        CPU.d[0] = add32((uint16_t)CPU.d[6] * 32, 0x8000);
        push_word(CPU.d[0]);
        save(pc == 0x21748 ? 0x215b8 : 0x215ba);
        return pc == 0x21748 ? call(126, 0x22190, 0x21764) : call(142, 0x22190, 0x217f0);
    case 0x21764:
        CPU.a[7] += 6;
        return resume(16, 0x21766);
    case 0x21766: case 0x2178c:
        word(6, pc == 0x21766 ? sub16(CPU.d[6], 1) : add16(CPU.d[6], 1));
        return resume(18, 0x217c0);
    case 0x21774: case 0x2179a: return resume(10, 0x217c0);
    case 0x217a6:
        CPU.d[0] = (uint16_t)CPU.d[6];
        word(6, add16(CPU.d[6], 1));
        m68k_write8(field + CPU.d[0], CPU.d[3]);
        cmp16(CPU.d[6], 10);
        return resume(60, CPU.z ? 0x217ba : 0x217c0);
    case 0x217ba: return call(28, 0x21fe4, 0x217c0);
    case 0x217c0:
        slot_word(1);
        push_word(0x8000);
        save(field);
        return call(78, 0x22190, 0x217d2);
    case 0x217f0:
        CPU.a[7] += 6;
        return resume(26, 0x21836);
    default: abort();
    }
}

static uint32_t refresh(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x21800:
        cmp16(CPU.d[4], 'S');
        return resume(22, CPU.z ? 0x21806 : 0x21836);
    case 0x21806:
        CPU.d[7] = 1;
        flags_logic32(1);
        return resume(18, 0x21836);
    case 0x2180a:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x2180e : 0x21830);
    case 0x2180e:
        slot_word(CPU.d[4]);
        return call(36, 0x21db4, 0x21816);
    case 0x21816:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x21836 : 0x2181a);
    case 0x21824:
        cmp16(CPU.d[4], CPU.d[3]);
        return resume(14, CPU.z ? 0x21828 : 0x2182c);
    case 0x21828: case 0x2182c: case 0x21834:
        CPU.d[5] = pc == 0x21828 ? 8 : pc == 0x2182c ? 25 : 0;
        flags_logic32(CPU.d[5]);
        return resume(pc == 0x21834 ? 8 : 18, 0x21836);
    case 0x21830:
        word(5, sub16(CPU.d[5], 1));
        return resume(18, 0x21836);
    case 0x21836:
        move_word(3, CPU.d[4]);
        return call(32, 0x21eb4, 0x2183e);
    case 0x2183e:
        word(0, CPU.a[4]);
        cmp16(CPU.d[0], 6);
        return resume(26, cond_ls() ? 0x21884 : 0x21846);
    case 0x21846:
        CPU.a[4] = 0;
        move_word(0, CPU.a[3]);
        return resume(22, CPU.z ? 0x21868 : 0x2184c);
    case 0x2184c: case 0x21868:
        slot_word(pc == 0x2184c ? 0xeee : 0x666);
        push_word(1);
        push_word(3);
        return call(68, 0x4208, pc + 18);
    case 0x2185e: case 0x2187a:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x21884 : pc + 6);
    case 0x21864: case 0x21880:
        CPU.a[3] = pc == 0x21880;
        return resume(pc == 0x21864 ? 18 : 8, 0x21884);
    case 0x21884:
        ++CPU.a[4];
        flags_logic16(CPU.d[7]);
        return resume(30, CPU.z ? 0x21656 : 0x2188c);
    case 0x2188c:
        menus_close();
        word(0, CPU.a[5]);
        cmp16(CPU.d[0], 1);
        return resume(26, CPU.z ? 0x21894 : 0x218ce);
    case 0x218ae: return resume(10, 0x218be);
    case 0x218b0: case 0x218b4:
        result(pc == 0x218b0 ? 68 : 67);
        return resume(pc == 0x218b0 ? 18 : 8, 0x218b6);
    case 0x218b6:
        slot_long(CPU.d[0]);
        return call(40, 0x2ddae, 0x218be);
    case 0x218be:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x218c0);
    case 0x218c0: return call(28, 0x43f2, 0x218c6);
    case 0x218c6:
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 50);
        return resume(30, CPU.c ? 0x218c0 : 0x218ce);
    case 0x218ce: return call(28, 0x4330, 0x218d4);
    case 0x218d4:
        slot_long(CPU.a[2]);
        return call(40, 0x4792, 0x218dc);
    case 0x218dc:
        slot_word(240);
        return call(40, 0x439a, 0x218e6);
    case 0x218e6:
        move_word(0, CPU.a[5]);
        CPU.a[7] = CPU.a[6] - 36;
        restore_regs(3, 7, 2, 5);
        return leave_frame(116);
    default: abort();
    }
}

native_fn campaign_resume_lookup(uint32_t pc) {
    if (pc >= 0x218fe && pc <= 0x21a26) return lookup;
    if (pc >= 0x215bc && pc <= 0x21676) return start;
    if ((pc >= 0x216aa && pc <= 0x217fe) || pc == 0x2181a ||
        (pc >= 0x21894 && pc <= 0x218a8)) return edit;
    if (pc >= 0x21800 && pc <= 0x218e6) return refresh;
    return NULL;
}
