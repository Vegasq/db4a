/* Reset vector, header verification and the cartridge's initial display.
 * Keep every hardware access on its own side of the original cycle boundary. */
#include "skirmish.h"
#include "unit_internal.h"
#ifdef DB4A_LINKED
#include "game_data.h"

static void startup_progress(uint32_t end) {
    if (end < startup_first || (end-startup_first) % startup_stride) return;
    unsigned i = (end-startup_first) / startup_stride;
    if (i >= startup_count) return;
    CPU.d[0] = (uint16_t)startup_sums[i];
    CPU.x = startup_sums[i] >> 16;
}
#endif

enum { CTRL = 0xc00004, REGION = 0xa10001, ZBUS = 0xa11100 };

static uint32_t reset_console(void) {
    switch (m68k_cur_block) {
    case 0x200:
        CPU.cycles += 30;
        flags_logic32(m68k_read32(0xa10008));
        return CPU.z ? 0x208 : 0x20e;
    case 0x208:
        CPU.cycles += 16;
        flags_logic16(m68k_read16(0xa1000c));
        return 0x20e;
    case 0x20e: return resume(10, CPU.z ? 0x210 : 0x28c);
    case 0x210:
        CPU.cycles += 126;
        /* Initial counters, ports and data all share a single ROM cursor. */
        CPU.a[5] = 0x28e;
        for (int i = 5; i <= 7; ++i) {
            CPU.d[i] = sx16(m68k_read16(CPU.a[5]));
            CPU.a[5] += 2;
        }
        for (int i = 0; i <= 4; ++i) {
            CPU.a[i] = m68k_read32(CPU.a[5]);
            CPU.a[5] += 4;
        }
        byte(0, m68k_read8(CPU.a[1] - 0x10ff) & 15);
        flags_logic8(CPU.d[0]);
        return CPU.z ? 0x22e : 0x226;
    case 0x226:
        CPU.cycles += 24;
        m68k_write32(CPU.a[1] + 0x2f00, 0x53454741);
        flags_logic32(0x53454741);
        return 0x22e;
    case 0x22e:
        CPU.cycles += 32;
        (void)m68k_read16(CPU.a[4]);
        CPU.d[0] = CPU.a[6] = CPU.usp = 0;
        CPU.d[1] = 23;
        flags_logic32(23);
        return 0x238;
    case 0x238:
        CPU.cycles += 30;
        byte(5, m68k_read8(CPU.a[5]++));
        m68k_write16(CPU.a[4], CPU.d[5]);
        word(5, add16(CPU.d[5], CPU.d[7]));
        return dbra_word(1) ? 0x238 : 0x242;
    case 0x242:
        CPU.cycles += 44;
        m68k_write32(CPU.a[4], m68k_read32(CPU.a[5]));
        CPU.a[5] += 4;
        m68k_write16(CPU.a[3], CPU.d[0]);
        m68k_write16(CPU.a[1], CPU.d[7]);
        m68k_write16(CPU.a[2], CPU.d[7]);
        flags_logic16(CPU.d[7]);
        return 0x24a;
    case 0x24a:
        CPU.cycles += 24;
        CPU.z = !(m68k_read8(CPU.a[1]) & (1u << (CPU.d[0] & 7)));
        return CPU.z ? 0x24e : 0x24a;
    case 0x24e:
        CPU.d[2] = 37;
        flags_logic32(37);
        return resume(8, 0x250);
    case 0x250: {
        CPU.cycles += 22;
        uint8_t v = m68k_read8(CPU.a[5]++);
        m68k_write8(CPU.a[0]++, v);
        flags_logic8(v);
        return dbra_word(2) ? 0x250 : 0x256;
    }
    case 0x256:
        CPU.cycles += 24;
        m68k_write16(CPU.a[2], CPU.d[0]);
        m68k_write16(CPU.a[1], CPU.d[0]);
        m68k_write16(CPU.a[2], CPU.d[7]);
        flags_logic16(CPU.d[7]);
        return 0x25c;
    case 0x25c:
        CPU.a[6] -= 4;
        m68k_write32(CPU.a[6], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(24, dbra_word(6) ? 0x25c : 0x262);
    case 0x262:
        CPU.cycles += 48;
        m68k_write32(CPU.a[4], m68k_read32(CPU.a[5]));
        CPU.a[5] += 4;
        m68k_write32(CPU.a[4], m68k_read32(CPU.a[5]));
        CPU.a[5] += 4;
        CPU.d[3] = 31;
        flags_logic32(31);
        return 0x268;
    case 0x268:
        CPU.cycles += 22;
        m68k_write32(CPU.a[3], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return dbra_word(3) ? 0x268 : 0x26e;
    case 0x26e:
        CPU.cycles += 28;
        m68k_write32(CPU.a[4], m68k_read32(CPU.a[5]));
        CPU.a[5] += 4;
        CPU.d[4] = 19;
        flags_logic32(19);
        return 0x272;
    case 0x272:
        CPU.cycles += 22;
        m68k_write32(CPU.a[3], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return dbra_word(4) ? 0x272 : 0x278;
    case 0x278:
        CPU.d[5] = 3;
        flags_logic32(3);
        return resume(8, 0x27a);
    case 0x27a: {
        CPU.cycles += 26;
        uint8_t value = m68k_read8(CPU.a[5]++);
        m68k_write8(CPU.a[3] + 17, value);
        flags_logic8(value);
        return dbra_word(5) ? 0x27a : 0x282;
    }
    case 0x282: {
        CPU.cycles += 148;
        m68k_write16(CPU.a[2], CPU.d[0]);
        uint32_t src = CPU.a[6];
        for (int i = 0; i < 8; ++i) CPU.d[i] = m68k_read32(src + i*4);
        for (int i = 0; i < 7; ++i) CPU.a[i] = m68k_read32(src + 32 + i*4);
        set_sr(0x2700);
        return 0x28c;
    }
    case 0x28c: return resume(10, 0x2fa);
    case 0x2fa:
        CPU.cycles += 48;
        flags_logic16(m68k_read16(CTRL));
        return 0x17a4;
    default: abort();
    }
}

/* The end in the header is inclusive. The postincrement steps just
 * past $FFFFF for the last comparison. Keep the bad-sum trap intact. */
static uint32_t checksum(void) {
    switch (m68k_cur_block) {
    case 0x2928:
        CPU.cycles += 66;
        mask_interrupts();
        CPU.d[0] = 0;
        CPU.a[0] = 0x200;
#ifdef DB4A_LINKED
        CPU.a[1] = game_data_end - 1;
        move_word(1, startup_sum);
#else
        CPU.a[1] = m68k_read32(0x1a4);
        move_word(1, m68k_read16(0x18e));
#endif
        return 0x293c;
    case 0x293c:
#ifdef DB4A_LINKED
        /* Data was checked at build time. Retain the original number of
         * 24-cycle steps for input timing, sound and interrupt boundaries.
         * Preserve D0 and X at frame boundaries for early saves. */
        if (CPU.a[0] + 2 > CPU.a[1]) word(0, startup_sum);
        else startup_progress(CPU.a[0] + 2);
#else
        word(0, add16(CPU.d[0], m68k_read16(CPU.a[0])));
#endif
        CPU.a[0] += 2;
        cmp32(CPU.a[0], CPU.a[1]);
        return resume(24, cond_lt() ? 0x293c : 0x2942);
    case 0x2942:
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(14, CPU.z ? 0x2948 : 0x294c);
    case 0x2948:
        CPU.cycles += 24;
        restore_sr();
        return restore();
    case 0x294c:
        CPU.cycles += 38;
        m68k_illegal(0x294c);
        return 0x294e;
    default: abort();
    }
}

/* The driver is seeded before VBlank is enabled. Each pair programs
 * the VDP and its RAM mirror, in that order. */
static void configure_video(void) {
    static const struct { uint16_t command, address, base; } tables[] = {
        {0x8238, 0xe022, 0xe000}, {0x8406, 0xe024, 0xc000},
        {0x8318, 0xe01e, 0x6000}, {0x8578, 0xe020, 0xf000},
        {0x8d3d, 0xe026, 0xf400}
    };
    m68k_write16(CPU.a[5], 0x8004);
    m68k_write16(CPU.a[5], 0x8700);
    m68k_write16(CPU.a[5], 0x8b08);
    m68k_write8(0xa1000d, 0x80);
    m68k_write16(CPU.a[5], 0x9001);
    m68k_write16(0xffe00a, 320);
    m68k_write16(CPU.a[5], 0x8c81);
    m68k_write16(CPU.a[5], 0x9100);
    m68k_write16(CPU.a[5], 0x9200);
    m68k_write16(CTRL, 0x8f02);
    m68k_write16(0xffe00e, 0x8f02);
    CPU.d[0] = 64;
    m68k_write8(0xa10009, 64);
    m68k_write8(0xa1000b, 64);
    for (unsigned i = 0; i < sizeof tables / sizeof *tables; ++i) {
        m68k_write16(CTRL, tables[i].command);
        m68k_write16(sx16(tables[i].address), tables[i].base);
    }
    m68k_write32(0xffe016, 0x349f285a);
    m68k_write16(0xffe010, 8);
    flags_logic16(8);
    for (int i = 0; i < 4; ++i) save(0x1792);
}

static uint32_t startup(void) {
    switch (m68k_cur_block) {
    case 0x17a4:
        CPU.cycles += 52;
        CPU.a[7] = 0xfffffffa;
        set_sr(0x2700);
        return call(0, 0xd54, 0x17b2);
    case 0xd54: return call(28, 0x2928, 0xd5a);
    case 0xd5a:
        CPU.a[5] = CTRL;
        CPU.a[6] = CTRL - 4;
        return call(42, 0x496, 0xd6a);
    case 0xd6a:
        CPU.cycles += 54;
        m68k_write16(CTRL, 0x8124);
        m68k_write16(0xffe00c, 0x8124);
        flags_logic16(0x8124);
        return call(0, 0x4e8, 0xd7c);
    case 0xd7c: return call(18, 0x536, 0xd80);
    case 0xd80: return call(18, 0x41c, 0xd84);
    case 0xd84:
        CPU.cycles += 556;
        configure_video();
        return call(0, 0x1624, 0xe3c);
    case 0xe3c:
        CPU.a[7] += 16;
        return return_to_caller(32);
    case 0x17b2:
        CPU.cycles += 140;
        m68k_write16(CTRL, 0x8164);
        m68k_write16(0xffe00c, 0x8164);
        m68k_write8(0xffe2b2, 255);
        m68k_write16(CPU.a[5], 0x9100);
        m68k_write16(CPU.a[5], 0x9200);
        m68k_write8(0xffe41e, 0xe0);
        flags_logic8(0xe0);
        CPU.a[0] = sx16(0xe6a8);
        CPU.a[1] = sx16(0xf3a8);
        return call(0, 0x131e, 0x17de);
    case 0x17de: return call(28, 0x282a, 0x17e4);
    case 0x17e4:
        CPU.cycles += 36;
        set_sr(0x2000);
        return call(0, 0x1864, 0x17ee);
    case 0x17ee: return resume(20, 0x41dc);
    case 0x41dc:
        CPU.cycles += 96;
        set_sr(0x2000);
        m68k_write16(0xffe010, 4);
        CPU.a[0] = CTRL;
        m68k_write16(CTRL, 0x9114);
        m68k_write16(CTRL, 0x921c);
        flags_logic16(0x921c);
        return call(0, 0x931c, 0x41fa);
    case 0x41fa:
        slot_long(0);
        push_word(0);
        return call(52, 0x124d8, 0x4204);
    case 0x4204:
        if (skirmish.active) {
            CPU.a[7] += 2; /* release the argument pushed at $41FA */
            m68k_write32(0xffe3b6, 0);
            m68k_write32(0xffe3ba, 0);
            return call(16, 0xfa2, 0x41dc);
        }
        return resume(16, 0x200);
    default: abort();
    }
}

static uint32_t logo(void) {
    switch (m68k_cur_block) {
    case 0x1864:
        for (int i = 5; i >= 2; --i) save(CPU.d[i]);
        m68k_write8(CPU.a[0] + 8, 255);
        CPU.a[0] = 0x18ce;
        CPU.a[1] -= sx16(CPU.a[1]);
        return call(104, 0xcd8, 0x1878);
    case 0x1878:
        move_word(0, 0x1000);
        CPU.a[0] = 0x1d2a;
        CPU.a[1] = sx16(m68k_read16(0xffe022));
        return call(64, 0xd20, 0x188a);
    case 0x188a:
        CPU.a[0] = 0x1da4;
        return call(44, 0xf56, 0x1894);
    case 0x1894:
        CPU.d[4] = 2;
        flags_logic32(2);
        return resume(8, 0x1896);
    case 0x1896:
        CPU.d[2] = 40;
        flags_logic32(40);
        return resume(8, 0x1898);
    case 0x1898:
        CPU.d[3] = 2;
        flags_logic32(2);
        return resume(8, 0x189a);
    case 0x189a: return call(24, 0xfd4, 0x189e);
    case 0x189e: return resume(10, dbra_word(3) ? 0x189a : 0x18a2);
    case 0x18a2:
        move_word(0, CPU.d[2]);
        return resume(14, CPU.n ? 0x18a6 : 0x18ac);
    case 0x18a6: return resume(10, dbra_word(4) ? 0x1896 : 0x18aa);
    case 0x18aa: return resume(10, 0x18c8);
    case 0x18ac:
        word(2, sub16(CPU.d[2], 2));
        CPU.a[0] = 0x18d6 + sx16(CPU.d[0]);
        CPU.a[1] = sx16(0xe2b8);
        result(10);
        return resume(50, 0x18b8);
    case 0x18b8: {
        uint16_t color = m68k_read16(CPU.a[0]);
        CPU.a[0] += 2;
        m68k_write16(CPU.a[1], color);
        CPU.a[1] += 2;
        flags_logic16(color);
        return resume(22, dbra_word(0) ? 0x18b8 : 0x18be);
    }
    case 0x18be:
        CPU.a[0] = sx16(0xe2b4);
        return call(40, 0xf56, 0x18c6);
    case 0x18c6: return resume(10, 0x1898);
    case 0x18c8:
        for (int i = 2; i <= 5; ++i) CPU.d[i] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

static uint32_t write_address(uint16_t offset) {
    return 0x40000000u | (uint32_t)(offset & 0x3fff) << 16 | (offset >> 14);
}

/* The region warning uses a separate, polled text path with a 64-cell
 * pitch. Its font is the data between $1ED6 and the palette at $2636. */
static uint32_t print_warning(void) {
    switch (m68k_cur_block) {
    case 0x1e36: {
        /* The exception monitor shares the region screen's font and writer. */
        static const uint16_t setup[] = {0x8144, 0x9011, 0x854c, 0x8d27, 0x8328, 0x8230, 0x8407};
        CPU.cycles += 182;
        for (unsigned i = 0; i < sizeof setup / sizeof *setup; ++i) m68k_write16(CTRL, setup[i]);
        word(0, 0);
        word(1, 65535);
        CPU.d[2] = 0;
        flags_logic32(0);
        return call(0, 0x263e, 0x1e7c);
    }
    case 0x1e7c:
        CPU.d[0] = CPU.d[1] = 0;
        CPU.d[2] = 4;
        flags_logic32(4);
        CPU.a[0] = 0x2636;
        return call(62, 0x27e2, 0x1e8c);
    case 0x1e8c:
        CPU.a[0] = 0x1ed6;
        word(0, 0);
        move_word(1, 0x3b0);
        return call(54, 0x2806, 0x1e9e);
    case 0x1e9e: return call(18, 0x1e24, 0x1ea0);
    case 0x1ea0: return call(18, 0x266a, 0x1ea4);
    case 0x1ea4:
        CPU.a[0] = 0x1eb0;
        return call(38, 0x27ca, 0x1eae);
    case 0x1eae: return return_to_caller(16);
    case 0x1e24:
        m68k_write8(0xff0000, 1);
        m68k_write8(0xff0001, 0);
        flags_logic8(0);
        return return_to_caller(56);
    case 0x266a:
        CPU.cycles += 56;
        m68k_write16(CTRL, 0x9119);
        m68k_write16(CTRL, 0x9200);
        flags_logic16(0x9200);
        return restore();
    case 0x27ca:
        save(CPU.a[2]);
        CPU.a[2] = CPU.a[0];
        return resume(24, 0x27d0);
    case 0x27d0:
        byte(0, m68k_read8(CPU.a[2]++));
        flags_logic8(CPU.d[0]);
        return resume(18, CPU.z ? 0x27dc : 0x27d6);
    case 0x27d6: return call(18, 0x267c, 0x27da);
    case 0x27da: return resume(10, 0x27d0);
    case 0x27dc:
        CPU.a[2] = restore();
        return return_to_caller(36);
    case 0x267c:
        for (int i = 4; i >= 2; --i) save(CPU.d[i]);
        word(1, m68k_read8(0xff0001));
        word(2, m68k_read8(0xff0000));
        cmp8(CPU.d[0], 32);
        return resume(98, cond_ge() ? 0x26ba : 0x2698);
    case 0x2698:
        cmp8(CPU.d[0], 10);
        return resume(22, CPU.z ? 0x26a0 : 0x26aa);
    case 0x26a0:
        byte(1, add8(CPU.d[1], 1));
        byte(2, 0);
        flags_logic8(0);
        return resume(26, 0x26ee);
    case 0x26aa:
        cmp8(CPU.d[0], 13);
        return resume(22, CPU.z ? 0x26b2 : 0x26ee);
    case 0x26b2:
        byte(2, 0);
        flags_logic8(0);
        return resume(18, 0x26ee);
    case 0x26ba:
        CPU.cycles += 188;
        word(4, (uint16_t)CPU.d[2] * 2);
        CPU.d[3] = write_address(0xa000 + (uint16_t)CPU.d[1]*128 + (uint16_t)CPU.d[4]);
        CPU.a[1] = CTRL - 4;
        m68k_write32(CTRL, CPU.d[3]);
        word(0, (uint8_t)(CPU.d[0] - 32));
        m68k_write16(CPU.a[1], CPU.d[0]);
        byte(2, add8(CPU.d[2], 1));
        return 0x26ee;
    case 0x26ee:
        m68k_write8(0xff0001, CPU.d[1]);
        m68k_write8(0xff0000, CPU.d[2]);
        flags_logic8(CPU.d[2]);
        for (int i = 2; i <= 4; ++i) CPU.d[i] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

/* Compact diagnostic formatter. The wrapper selects the region
 * warning's character writer. A1 advances through packed arguments. */
static uint32_t diagnostic_text(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2700:
        CPU.a[2] = 0x267c;
        return call(34, 0x270a, 0x2708);
    case 0x2708: return return_to_caller(16);
    case 0x270a:
        save_regs(2, 2, 4, 4);
        return resume(28, 0x270e);
    case 0x270e: case 0x2754:
        byte(0, m68k_read8(CPU.a[pc == 0x270e ? 0 : 4]++));
        flags_logic8(CPU.d[0]);
        if (pc == 0x270e) return resume(18, CPU.z ? 0x27c4 : 0x2714);
        return resume(18, CPU.z ? 0x270e : 0x2758);
    case 0x2714: case 0x274a:
        cmp8(CPU.d[0], '%');
        if (pc == 0x2714) return resume(22, CPU.z ? 0x2730 : 0x271c);
        return resume(22, CPU.z ? 0x2724 : 0x2750);
    case 0x271c:
        cmp8(CPU.d[0], 92);
        return resume(22, CPU.z ? 0x27a2 : 0x2724);
    case 0x2724: case 0x2758:
        save_regs(1, 0, 0, pc == 0x2724 ? 2 : 1);
        return call(pc == 0x2724 ? 56 : 48, CPU.a[2], pc + 6);
    case 0x272a: case 0x275e:
        restore_regs(1, 0, 0, pc == 0x272a ? 2 : 1);
        return pc == 0x272a ? resume(46, 0x270e) : resume(38, 0x2754);
    case 0x2730: case 0x27a2:
        byte(0, m68k_read8(CPU.a[0]++));
        cmp8(CPU.d[0], pc == 0x2730 ? 's' : 'n');
        if (pc == 0x2730) return resume(30, CPU.z ? 0x2752 : 0x273a);
        return resume(30, CPU.z ? 0x27ac : 0x27b4);
    case 0x273a: case 0x27b4:
        cmp8(CPU.d[0], 'c');
        if (pc == 0x273a) return resume(22, CPU.z ? 0x2764 : 0x2742);
        return resume(22, CPU.z ? 0x27bc : 0x2724);
    case 0x2742:
        cmp8(CPU.d[0], 'x');
        return resume(22, CPU.z ? 0x276a : 0x274a);
    case 0x2750: case 0x2798: return resume(10, 0x270e);
    case 0x279c:
        result(m68k_read32(CPU.a[1]));
        CPU.a[1] += 4;
        return resume(22, 0x270e);
    case 0x2752:
        CPU.a[4] = m68k_read32(CPU.a[1]);
        CPU.a[1] += 4;
        return resume(12, 0x2754);
    case 0x2764:
        move_word(0, m68k_read16(CPU.a[1]));
        CPU.a[1] += 2;
        return resume(18, CPU.z ? 0x270e : 0x2768);
    case 0x2768: return resume(10, 0x2724);
    case 0x276a:
        CPU.d[2] = m68k_read32(CPU.a[1]);
        CPU.a[1] += 4;
        CPU.d[1] = 7;
        flags_logic32(7);
        return resume(20, 0x276e);
    case 0x276e:
        CPU.d[2] = rol32(CPU.d[2], 4);
        byte(0, CPU.d[2] & 15);
        cmp8(CPU.d[0], 9);
        return resume(54, cond_gt() ? 0x2786 : 0x277e);
    case 0x277e: case 0x2786:
        byte(0, add8(CPU.d[0], pc == 0x277e ? '0' : 'A' - 10));
        return resume(pc == 0x277e ? 22 : 12, 0x278a);
    case 0x278a:
        save_regs(1, 2, 0, 1);
        return call(64, CPU.a[2], 0x2790);
    case 0x2790:
        restore_regs(1, 2, 0, 1);
        return resume(54, dbra_word(1) ? 0x276e : 0x2798);
    case 0x27ac: case 0x27bc:
        byte(0, pc == 0x27ac ? 10 : 13);
        flags_logic8(CPU.d[0]);
        return resume(18, 0x2724);
    case 0x27c4:
        restore_regs(2, 2, 4, 4);
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t warning_video(void) {
    switch (m68k_cur_block) {
    case 0x263e:
        CPU.cycles += 140;
        CPU.a[0] = CTRL - 4;
        m68k_write32(CTRL, write_address(CPU.d[0]));
        CPU.d[0] = (uint16_t)CPU.d[2] * 0x10001u;
        word(1, sub16((uint16_t)CPU.d[1] >> 1, 1));
        return 0x2662;
    case 0x2662:
        CPU.cycles += 22;
        m68k_write32(CPU.a[0], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return dbra_word(1) ? 0x2662 : 0x2668;
    case 0x2668: case 0x2804: case 0x2828:
        return return_to_caller(16);
    case 0x27e2:
        CPU.cycles += 94;
        word(1, CPU.d[1]*2);
        CPU.d[0] = 0xc0000000u | (CPU.d[0]*32 + CPU.d[1]) << 16;
        CPU.a[1] = CTRL;
        m68k_write32(CTRL, CPU.d[0]);
        word(2, sub16(CPU.d[2], 1));
        return 0x27fc;
    case 0x2806:
        CPU.cycles += 114;
        CPU.a[1] = CTRL - 4;
        CPU.d[0] = write_address(CPU.d[0]);
        m68k_write32(CTRL, CPU.d[0]);
        word(1, sub16(CPU.d[1], 1));
        return 0x2822;
    case 0x27fc: case 0x2822: {
        bool palette = m68k_cur_block == 0x27fc;
        CPU.cycles += palette ? 26 : 22;
        uint16_t data = m68k_read16(CPU.a[0]);
        CPU.a[0] += 2;
        m68k_write16(CPU.a[1] - (palette ? 4 : 0), data);
        flags_logic16(data);
        if (dbra_word(palette ? 2 : 1)) return m68k_cur_block;
        return palette ? 0x2804 : 0x2828;
    }
    default: abort();
    }
}

static uint32_t region_check(void) {
    switch (m68k_cur_block) {
    case 0x282a:
        CPU.cycles += 28;
        set_sr(0x2700);
        m68k_write16(ZBUS, 0x100);
        flags_logic16(0x100);
        return 0x2836;
    case 0x2836:
        CPU.cycles += 30;
        CPU.z = !(m68k_read8(ZBUS) & 1);
        return CPU.z ? 0x2840 : 0x2836;
    case 0x2840:
        CPU.cycles += 38;
        byte(0, m68k_read8(REGION) & 64);
        flags_logic8(CPU.d[0]);
        return CPU.z ? 0x2860 : 0x284e;
    case 0x284e:
        CPU.cycles += 56;
        m68k_write8(0xffe000, CPU.d[0]);
        m68k_write16(ZBUS, 0);
        set_sr(0x2000);
        return restore();
    case 0x2860: {
        static const uint16_t commands[] = {
            0x8144, 0x9011, 0x854c, 0x8d27, 0x8328, 0x8230, 0x8407
        };
        CPU.cycles += 188;
        for (unsigned i = 0; i < sizeof commands / sizeof *commands; ++i)
            m68k_write16(CTRL, commands[i]);
        word(0, 0);
        word(1, -1);
        CPU.d[2] = 0;
        flags_logic32(0);
        return call(0, 0x263e, 0x28a6);
    }
    case 0x28a6:
        CPU.d[0] = CPU.d[1] = 0;
        CPU.d[2] = 4;
        flags_logic32(4);
        CPU.a[0] = 0x2636;
        return call(64, 0x27e2, 0x28b4);
    case 0x28b4:
        CPU.a[0] = 0x1ed6;
        word(0, 0);
        move_word(1, 0x3b0);
        return call(56, 0x2806, 0x28c4);
    case 0x28c4: return call(24, 0x1e24, 0x28c8);
    case 0x28c8: return call(24, 0x266a, 0x28cc);
    case 0x28cc:
        CPU.a[0] = 0x28d8;
        return call(44, 0x27ca, 0x28d6);
    case 0x28d6: return resume(10, 0x28d6);
    default: abort();
    }
}

native_fn boot_lookup(uint32_t pc) {
    if (pc >= 0x200 && pc <= 0x2fa) return reset_console;
    if ((pc >= 0x17a4 && pc <= 0x17ee) || (pc >= 0xd54 && pc <= 0xe3c) ||
        (pc >= 0x41dc && pc <= 0x4204)) return startup;
    if (pc >= 0x1864 && pc <= 0x18c8) return logo;
    if (pc >= 0x2700 && pc <= 0x27c4) return diagnostic_text;
    if ((pc >= 0x1e24 && pc <= 0x1eae) || (pc >= 0x266a && pc <= 0x27dc)) return print_warning;
    if ((pc >= 0x263e && pc <= 0x2668) || (pc >= 0x27e2 && pc <= 0x2828))
        return warning_video;
    if (pc >= 0x282a && pc <= 0x28d6) return region_check;
    if (pc >= 0x2928 && pc <= 0x294c) return checksum;
    return NULL;
}
