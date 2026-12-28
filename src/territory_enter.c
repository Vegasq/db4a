/* $26108. Drop the other territories, centre the selected one,
 * rebuild its pixels in work RAM and let the zoom handler take over. */
#include "unit_internal.h"

enum { SAT = 0xffa62c, MAP = 0xff0000, SELECTED = 0xfff3ba, HANDLER = 0xffe002,
       CTRL = 0xc00004, DATA = 0xc00000, ZOOM = 0xff7380 };

static uint32_t isolate(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26108:
        CPU.a[0] = sx16(CPU.a[7]);
        push_word(m68k_read16(0xffe010));
        push_word(m68k_read16(0xffe41e));
        m68k_write8(0xffe41e, 0);
        save_regs(0, 7, 0, 6);
        CPU.a[6] = CPU.a[0];
        m68k_write8(0xffe41e, 0);
        m68k_write16(0xfff3b2, -1);
        m68k_write16(0xffb3b4, 0);
        CPU.a[0] = 0xffa500;
        move_word(0, 35);
        return resume(268, 0x2613a);
    case 0x2613a: case 0x26372: case 0x26432:
        m68k_write32(CPU.a[0], 0);
        CPU.a[0] += 4;
        flags_logic32(0);
        return resume(24, dbra_word(0) ? pc : pc + 6);
    case 0x26140: return call(18, 0x245ee, 0x26144);
    case 0x26144:
        CPU.d[0] = 2;
        CPU.d[1] = 0xc0000140;
        flags_logic16(CPU.d[1]);
        CPU.a[0] = SAT;
        return call(72, 0x38e, 0x2615a);
    case 0x2615a: case 0x26176: case 0x2619e: case 0x261f0: case 0x26418:
        return call(24, 0xfe4, pc + 4);
    case 0x2615e:
        CPU.a[0] = 0xa2d76;
        cmp16(m68k_read16(CPU.a[6] + 4), 8);
        return resume(50, CPU.z ? 0x2616c : 0x26172);
    case 0x2616c:
        CPU.a[0] = 0xa2df6;
        return resume(20, 0x26172);
    case 0x26172: return call(24, 0xa8a, 0x26176);
    case 0x2617a:
        move_word(1, 4);
        return call(26, 0x249f0, 0x26182);
    case 0x26182:
        move_word(7, 50);
        return resume(8, 0x26186);
    case 0x26186: case 0x2618e: case 0x261c6: case 0x261ca:
    case 0x26278: case 0x2627c: case 0x2641c: case 0x26438:
        return call(24, 0xfd4, pc + 4);
    case 0x2618a: return resume(10, dbra_word(7) ? 0x26186 : 0x2618e);
    case 0x26192:
        move_word(0, m68k_read16(SELECTED));
        return call(30, 0x244c8, 0x2619a);
    case 0x2619a:
        flags_logic8(CPU.d[0]);
        return resume(14, CPU.z ? 0x2619e : 0x2618e);
    case 0x261a2:
        m68k_write8(CPU.a[0] + 24, m68k_read8(CPU.a[0] + 24) | 4);
        CPU.a[0] = MAP;
        word(7, 0x39b);
        for (int i = 0; i <= 6; ++i) CPU.d[i] = 0;
        CPU.a[2] = 0;
        flags_logic32(0);
        return call(108, 0xfd4, 0x261c6);
    case 0x261ce:
        for (int i = 0; i < 7; ++i) m68k_write32(CPU.a[0] + 4*i, CPU.d[i]);
        m68k_write32(CPU.a[0] + 28, CPU.a[2]);
        CPU.a[0] += 32;
        return resume(102, dbra_word(7) ? 0x261ce : 0x261da);
    case 0x261da: case 0x26402:
        CPU.d[0] = 2;
        CPU.d[1] = pc == 0x261da ? 0x2039c0 : 0x201ce0;
        flags_logic16(CPU.d[1]);
        CPU.a[0] = MAP;
        return call(72, 0x38e, pc + 22);
    default: abort();
    }
}

static uint32_t set_port(uint32_t address, uint32_t mode, uint32_t back) {
    m68k_write16(CTRL, 0x8f02);
    CPU.d[0] = address;
    CPU.d[1] = mode;
    flags_logic32(mode);
    return call(0, 0xf78, back);
}

static uint32_t center(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x261f4:
        CPU.cycles += 76;
        set_sr(0x2700);
        return set_port(0xe000, 0x40000000, 0x26210);
    case 0x26210: case 0x26238:
        move_word(7, pc == 0x26210 ? 2047 : 1855);
        return resume(8, pc + 4);
    case 0x26214: case 0x2623c:
        CPU.cycles += 30;
        m68k_write16(DATA, 0);
        flags_logic16(0);
        return dbra_word(7) ? pc : pc + 12;
    case 0x26220:
        CPU.cycles += 68;
        return set_port(0xc180, 0x40000000, 0x26238);
    case 0x26248:
        CPU.cycles += 158;
        set_sr(0x2000);
        word(0, m68k_read16(SELECTED)*4);
        CPU.a[0] = m68k_read32(0x962d4 + sx16(CPU.d[0]));
        word(2, m68k_read16(CPU.a[0]) - 48);
        word(3, add16(-m68k_read16(CPU.a[0] + 2), 72));
        CPU.a[0] += 4;
        m68k_write16(0xfff3be, CPU.d[2]);
        m68k_write16(0xfff3c0, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return call(0, 0xfd4, 0x26278);
    case 0x26280:
        CPU.cycles += 72;
        set_sr(0x2700);
        return set_port(0, 0x40000010, 0x26298);
    case 0x26298:
        CPU.cycles += 84;
        m68k_write16(DATA, CPU.d[3]);
        return set_port(0xa800, 0x40000000, 0x262b6);
    case 0x262b6: {
        CPU.cycles += 222;
        m68k_write16(DATA, CPU.d[2]);
        set_sr(0x2700);
        uint32_t owners = m68k_read32(0x95f64 + sx16(m68k_read16(PLAYER_HOUSE)*4));
        CPU.d[0] = m68k_read16(CPU.a[6] + 4)*20u;
        CPU.a[3] = owners + sx16(CPU.d[0]);
        uint16_t piece = m68k_read16(SELECTED);
        CPU.a[3] += sx16(add16(piece, piece));
        move_word(0, m68k_read16(CPU.a[3]));
        return CPU.z ? 0x26328 : 0x262ea;
    }
    case 0x262ea:
        CPU.cycles += 138;
        word(0, m68k_read16(0x95cf0 + sx16(CPU.d[0]*2)));
        CPU.a[3] = 0xa2d76 + sx16(CPU.d[0]);
        word(0, add16(CPU.d[0], 2));
        return set_port((CPU.d[0] & 0xffff0000) | 2, 0xc0000000, 0x26316);
    case 0x26316:
        CPU.cycles += 84;
        for (int i = 0; i < 3; ++i) {
            uint32_t pair = m68k_read32(CPU.a[3]);
            CPU.a[3] += 4;
            m68k_write32(DATA, pair);
            flags_logic32(pair);
        }
        return 0x26328;
    case 0x26328:
        CPU.cycles += 32;
        set_sr(0x2000);
        word(5, 0xe48c);
        word(4, 0x8001);
        move_word(7, 13);
        return 0x26338;
    default: abort();
    }
}

static uint32_t magnify(void) {
    switch (m68k_cur_block) {
    case 0x26364:
        CPU.cycles += 36;
        set_sr(0x2000);
        CPU.a[0] = ZOOM;
        move_word(0, 0x63f);
        return 0x26372;
    case 0x26378: {
        uint16_t twice = m68k_read16(SELECTED)*2;
        word(7, add16(twice, twice));
        CPU.a[5] = 0x962d4;
        CPU.d[3] = m68k_read32(m68k_read32(CPU.a[5] + sx16(CPU.d[7])));
        word(0, 24);
        move_word(1, 48);
        CPU.a[3] = 0x95cf8;
        CPU.a[0] = ZOOM;
        CPU.a[1] = 0x962d4;
        CPU.a[2] = 0x986de;
        return call(184, 0x24a72, 0x263b0);
    }
    case 0x263b0:
        CPU.a[5] = m68k_read32(0x96150 + sx16(CPU.d[7]));
        word(1, 48 - CPU.d[3] + m68k_read16(CPU.a[5] + 2));
        CPU.d[3] = swap32(CPU.d[3]);
        word(0, add16(24 - CPU.d[3], m68k_read16(CPU.a[5])));
        CPU.a[3] = 0x95cf8;
        CPU.a[0] = ZOOM;
        CPU.a[1] = 0x96150;
        CPU.a[2] = 0x9631c;
        return call(184, 0x24a72, 0x263ea);
    case 0x263ea:
        CPU.a[1] = MAP;
        CPU.d[2] = 0x10000;
        word(3, 10);
        move_word(4, 14);
        return call(66, 0x24aee, 0x26402);
    case 0x26420:
        m68k_write16(0xffb3b4, 1);
        CPU.a[0] = SAT;
        move_word(0, 159);
        return resume(48, 0x26432);
    case 0x2643c:
        CPU.cycles += 68;
        set_sr(0x2700);
        m68k_write32(HANDLER, 0);
        set_sr(0x2000);
        set_sr(0x2700);
        set_sr(0x2000);
        return call(0, 0x24916, 0x26454);
    case 0x26454:
        CPU.cycles += 88;
        m68k_write16(0xffb3b4, 1);
        set_sr(0x2700);
        m68k_write32(HANDLER, 0x24812);
        set_sr(0x2000);
        return call(0, 0x2ddca, 0x26472);
    case 0x26472:
        push_long(1);
        push_long(2);
        push_long(7);
        return call(90, 0x1736, 0x26488);
    case 0x26488:
        CPU.a[7] += 12;
        return call(34, 0x256aa, 0x26490);
    case 0x26490:
        push_long(7);
        return call(46, 0x167a, 0x2649a);
    case 0x2649a:
        CPU.cycles += 102;
        CPU.a[7] += 4;
        for (int i = 0; i < 2; ++i) {
            set_sr(0x2700);
            m68k_write32(HANDLER, 0);
            set_sr(0x2000);
        }
        return call(0, 0x24484, 0x264b8);
    default: abort();
    }
}

native_fn territory_enter_lookup(uint32_t pc) {
    if (pc < 0x26108 || pc >= 0x264b8) return NULL;
    if (pc <= 0x261f0 || pc == 0x26278 || pc == 0x2627c || pc == 0x26372 ||
        pc == 0x26402 || pc == 0x26418 || pc == 0x2641c || pc == 0x26432 || pc == 0x26438)
        return isolate;
    if (pc <= 0x26328) return center;
    if (pc < 0x26364) return territory_draw_lookup(pc);
    return magnify;
}
