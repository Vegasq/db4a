/* Title and mission options. D3 holds the input character, D4 the
 * selected row, D5/A5 the last effect and track, D6 the last row,
 * D7/A3 the two preview indices. A4 adds the two mission-only rows. */
#include "unit_internal.h"
#include "menus.h"
#include "skirmish.h"

enum { MUSIC = 0xffdc50, EFFECTS = 0xffdc51, VIEW = 0xffbf7c,
       SONGS = 0x87f3c, SOUNDS = 0x87fd4, REFRESH = 0x21492 };

static uint32_t draw_name(bool song, unsigned cycles, uint32_t back) {
    slot_word(1);
    push_word(song ? 0x8120 : 0x8300);
    CPU.a[1] = song ? SONGS : SOUNDS;
    word(0, lsl16(song ? CPU.d[7] : CPU.a[3], 3));
    push_long(m68k_read32(CPU.a[1] + sx16(CPU.d[0])));
    return call(cycles, 0x22190, back);
}

static uint32_t setup(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x20da2:
        save_regs(3, 7, 2, 5);
        CPU.a[7] -= 12;
        CPU.a[4] = sx16(m68k_read16(CPU.a[7] + 52));
        /* Esc during setup belongs to Options. Queue Back until the
         * first input poll, even while the screen is still fading in. */
        menus_open(CPU.a[4] ? MENU_MISSION : MENU_OPTIONS);
        CPU.d[6] = CPU.d[7] = CPU.a[3] = 0;
        CPU.d[5] = CPU.a[5] = UINT32_MAX;
        m68k_write16(CPU.a[7] + 6, 0);
        m68k_write16(CPU.a[7] + 4, 0);
        flags_logic16(0);
        return call(196, 0x4330, 0x20dc6);
    case 0x20dc6:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x4792, 0x20dd0);
    case 0x20dd0:
        m68k_write32(CPU.a[7] + 8, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return call(44, 0x4342, 0x20dda);
    case 0x20dda: return call(28, 0x20060, 0x20de0);
    case 0x20de0:
        slot_word(30);
        push_word(20);
        return call(54, 0xc7e82, 0x20dee);
    case 0x20dee:
        CPU.a[7] += 2;
        slot_word(1);
        return call(56, 0x43a2, 0x20dfa);
    case 0x20dfa: return call(28, 0x21b90, 0x20e00);
    case 0x20e00:
        slot_word(14);
        return call(40, 0xc7d0e, 0x20e0a);
    case 0x20e0a: return draw_name(true, 120, 0x20e26);
    case 0x20e26:
        CPU.a[7] += 6;
        return draw_name(false, 136, 0x20e44);
    case 0x20eb0:
        CPU.a[7] += 6;
        move_word(0, CPU.a[4]);
        if (skirmish.active && menus_enabled()) return resume(30, 0x20ede);
        return resume(30, CPU.z ? 0x20ede : 0x20eb6);
    case 0x20eb6: case 0x20ec8:
        if (pc == 0x20ec8) CPU.a[7] += 6;
        slot_word(1);
        push_word(pc == 0x20eb6 ? 0x84e0 : 0x86c0);
        save(pc == 0x20eb6 ? 0x20d67 : 0x20d77);
        return pc == 0x20eb6 ? call(78, 0x22190, 0x20ec8) : call(94, 0x22190, 0x20edc);
    case 0x20edc:
        CPU.a[7] += 6;
        return resume(16, 0x20ede);
    case 0x20ede: return call(28, 0x21d06, 0x20ee4);
    case 0x20ee4:
        slot_long(0x8820c);
        return call(48, 0x4320, 0x20ef0);
    case 0x20ef0:
        CPU.d[0] = sx16(m68k_read16(0xffdc52));
        slot_long(CPU.d[0]);
        return call(60, 0x2ddc4, 0x20f00);
    case 0x20f00: return call(28, 0x2ddd6, 0x20f06);
    case 0x20f06:
        slot_word(6);
        return call(40, 0xa7d8, 0x20f10);
    case 0x20f10:
        slot_word(255);
        return call(40, 0x439a, 0x20f1a);
    default: abort();
    }
}

static uint32_t labels(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x20e44: case 0x20e68: case 0x20e8c:
    case 0x21012: case 0x210a2: case 0x2113a: {
        bool first = pc < 0x21000;
        if (first) CPU.a[7] += 6;
        unsigned i = first ? (pc - 0x20e44)/36 : pc == 0x21012 ? 0 : pc == 0x210a2 ? 1 : 2;
        slot_word(1);
        push_word(0x8000 + i*96);
        flags_logic8(m68k_read8(i == 0 ? MUSIC : i == 1 ? EFFECTS : VIEW));
        return resume(first ? 68 : 52, pc + (first ? 18 : 16) + (CPU.z ? 6 : 0));
    }
    case 0x20e56: case 0x20e7a: case 0x20e9e:
        CPU.a[1] = 0x20d4f + 8*((pc - 0x20e56)/36);
        return resume(26, pc + 10);
    case 0x20e5c: case 0x20e80: case 0x20ea4:
        CPU.a[1] = 0x20d53 + 8*((pc - 0x20e5c)/36);
        return resume(16, pc + 4);
    case 0x21022: case 0x210b2: case 0x2114a:
        CPU.a[1] = pc == 0x21022 ? 0x20d8a : pc == 0x210b2 ? 0x20d92 : 0x20d9a;
        return resume(26, pc + 10);
    case 0x21028: case 0x210b8: case 0x21150:
        CPU.a[1] = pc == 0x21028 ? 0x20d8e : pc == 0x210b8 ? 0x20d96 : 0x20d9e;
        return resume(16, pc + 4);
    case 0x20e60: case 0x20e84: case 0x20ea8:
    case 0x2102c: case 0x210bc: case 0x21154:
        push_long(CPU.a[1]);
        return call(42, 0x22190, pc + 8);
    case 0x21034: case 0x210c4:
        CPU.a[7] += 6;
        return resume(26, REFRESH);
    default: abort();
    }
}

static uint32_t input(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x20f1a: return call(28, 0x4d46, 0x20f20);
    case 0x20f20:
        CPU.d[0] = menus_input(CPU.a[4] ? MENU_MISSION : MENU_OPTIONS, CPU.d[0]);
        word(3, CPU.d[0]);
        slot_word(CPU.a[4]);
        push_word(CPU.d[3]);
        return call(50, 0x21c16, 0x20f2c);
    case 0x20f2c:
        CPU.a[7] += 2;
        word(4, CPU.d[0]);
        cmp16(CPU.d[4], -1);
        return resume(42, CPU.z ? 0x20f58 : 0x20f36);
    case 0x20f36:
        cmp16(CPU.d[4], CPU.d[6]);
        return resume(14, CPU.z ? 0x20f58 : 0x20f3a);
    case 0x20f3a: case 0x20fc4: case 0x2106c:
    case 0x213e0: case 0x2141e: case 0x21464:
        cmp16(CPU.d[5], -1);
        return resume(22, pc + (CPU.z ? 16 : 6));
    case 0x20f40: case 0x20fca: case 0x21072: case 0x21164: case 0x211f8:
    case 0x2124c: case 0x2126c: case 0x21326: case 0x2137a: case 0x213e6:
    case 0x21424: case 0x2146a:
        CPU.d[5] = sx16(CPU.d[5]);
        slot_long(CPU.d[5]);
        return call(44, 0x2ddc4, pc + 10);
    case 0x20f4a: case 0x20fd4: case 0x2107c: case 0x2116e: case 0x21202:
    case 0x21256: case 0x21330: case 0x21384: case 0x213f0: case 0x2142e: case 0x21474:
        CPU.d[0] = pc == 0x20f4a ? 25 : 40;
        slot_long(CPU.d[0]);
        return call(48, 0x2ddae, pc + 10);
    case 0x20f54:
        CPU.d[5] = 25;
        move_word(6, CPU.d[4]);
        return resume(12, 0x20f58);
    case 0x20f58:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? REFRESH : 0x20f5e);
    case 0x20f5e:
        cmp16(CPU.d[4], -1);
        return resume(22, CPU.z ? REFRESH : 0x20f66);
    case 0x20f66:
        result(sx16(CPU.d[4]));
        return resume(18, CPU.n ? REFRESH : 0x20f6e);
    case 0x20f6e:
        cmp32(CPU.d[0], 7);
        return resume(32, cond_gt() ? REFRESH : 0x20f78);
    case 0x20f78:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x20f82 + CPU.d[0]));
        return resume(40, 0x20f82 + sx16(CPU.d[0]));
    case 0x2115c: case 0x211f0: case 0x21244: case 0x2131e: case 0x21372:
        CPU.a[7] += 6;
        cmp16(CPU.d[5], -1);
        return resume(38, pc + (CPU.z ? 18 : 8));
    case 0x21178: case 0x2120c: case 0x21260: case 0x2133a: case 0x2138e:
        CPU.d[5] = 40;
        flags_logic32(40);
        return resume(18, REFRESH);

    /* For the first three rows, left, right and all three action
     * buttons toggle the setting. On preview rows left and right
     * step through a table and the action buttons play the selection. */
    case 0x20f92: case 0x2103a: case 0x210ca: case 0x2117e: case 0x212ac:
        word(0, CPU.d[3]);
        cmp16(CPU.d[0], 'C');
        return resume(26, pc + (cond_gt() ? (pc < 0x2117e ? 30 : 36) : 8));
    case 0x20f9a: case 0x21042: case 0x210d2:
        return resume(10, pc + (CPU.z ? 42 : 2));
    case 0x20f9c: case 0x21044: case 0x210d4:
        cmp16(CPU.d[0], 'A');
        return resume(22, pc + (CPU.z ? 40 : 6));
    case 0x20fa2: case 0x2104a: case 0x210da: case 0x20fb6: case 0x2105e: case 0x210ee:
    case 0x21192: case 0x211a8: case 0x212c0: case 0x212d6:
        return resume(10, cond_le() ? REFRESH : pc + 4);
    case 0x20fa6: case 0x2104e: case 0x210de: case 0x21196: case 0x212c4:
        cmp16(CPU.d[0], 'B');
        return resume(22, CPU.z ? pc + 8 : REFRESH);
    case 0x20fae: case 0x21056: case 0x210e6:
        return resume(10, pc + 22);
    case 0x20fb0: case 0x21058: case 0x210e8: case 0x211a2: case 0x212d0:
        cmp16(CPU.d[0], 'L');
        return resume(22, pc + (CPU.z ? 20 : 6));
    case 0x20fba: case 0x21062: case 0x210f2: case 0x211ac: case 0x212da:
        cmp16(CPU.d[0], 'R');
        return resume(22, pc + (CPU.z ? (pc < 0x2117e ? 10 : 102) : 6));
    case 0x21186: case 0x212b4:
        return resume(10, pc + (CPU.z ? 224 : 4));
    case 0x2118a: case 0x212b8:
        cmp16(CPU.d[0], 'A');
        return resume(22, pc + (CPU.z ? 220 : 8));
    case 0x2119e: case 0x212cc: return resume(10, pc + 200);
    case 0x213c8: case 0x21408: case 0x2144e:
        word(0, CPU.d[3]);
        cmp16(CPU.d[0], 'A');
        return resume(26, pc + (CPU.z ? (pc == 0x213c8 ? 24 : 22) : 8));
    case 0x213d0: case 0x21410: case 0x21456:
        cmp16(CPU.d[0], 'B');
        return resume(22, pc + (CPU.z ? (pc == 0x213d0 ? 16 : 14) : 6));
    case 0x213d6: case 0x21416: case 0x2145c:
        cmp16(CPU.d[0], 'C');
        return resume(22, pc + (CPU.z ? (pc == 0x213d6 ? 10 : 8) : 6));
    case 0x20fc0: case 0x21068: case 0x210f8: case 0x211b2: case 0x212e0:
    case 0x212a8: case 0x213c4: case 0x213dc: case 0x2141c: case 0x21462:
        return resume(10, REFRESH);
    default: abort();
    }
}

static uint32_t toggle(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x20fde: case 0x21086:
        CPU.d[5] = 40;
        flags_logic8(m68k_read8(pc == 0x20fde ? MUSIC : EFFECTS));
        if (pc == 0x20fde) return resume(34, CPU.z ? 0x2100a : 0x20fe8);
        return resume(34, CPU.z ? 0x2109a : 0x21090);
    case 0x20fe8:
        m68k_write8(MUSIC, 0);
        word(0, CPU.a[5]);
        cmp16(CPU.d[0], -1);
        return resume(46, CPU.z ? 0x21012 : 0x20ff8);
    case 0x20ff8: case 0x21282: case 0x2139c: case 0x214ce:
        CPU.d[0] = sx16(CPU.a[5]);
        slot_long(CPU.d[0]);
        return call(48, 0x2ddc4, pc + 12);
    case 0x21004:
        CPU.a[5] = UINT32_MAX;
        return resume(18, 0x21012);
    case 0x2100a: case 0x2109a:
        m68k_write8(pc == 0x2100a ? MUSIC : EFFECTS, 1);
        flags_logic8(1);
        return resume(20, pc + 8);
    case 0x21090: case 0x21104:
        m68k_write8(pc == 0x21090 ? EFFECTS : VIEW, 0);
        flags_logic8(0);
        return resume(30, pc == 0x21090 ? 0x210a2 : 0x21134);
    case 0x210fc:
        flags_logic8(m68k_read8(VIEW));
        return resume(26, CPU.z ? 0x2110e : 0x21104);
    case 0x2110e:
        m68k_write8(VIEW, 1);
        flags_logic8(1);
        return call(48, 0x50ca, 0x2111c);
    case 0x2111c:
        flags_logic32(CPU.d[0]);
        return resume(14, CPU.z ? 0x21134 : 0x21120);
    case 0x21120:
        m68k_write8(VIEW, 2);
        slot_word(m68k_read16(PLAYER_HOUSE));
        return call(68, 0x1a7fa, 0x21134);
    case 0x21134: return call(28, 0x54e4, 0x2113a);
    default: abort();
    }
}

static uint32_t preview(void) {
    uint32_t pc = m68k_cur_block;
    bool song = pc < 0x212ac;
    switch (pc) {
    case 0x211b6: case 0x212e4:
        if (song) flags_logic16(CPU.d[7]);
        else move_word(0, CPU.a[3]);
        return resume(14, pc + (CPU.z ? 8 : 4));
    case 0x211ba: case 0x212e8:
        if (song) word(7, sub16(CPU.d[7], 1));
        else --CPU.a[3];
        return resume(song ? 18 : 26, pc + 26);
    case 0x211be: case 0x212ec:
        word(0, lsl16(song ? CPU.d[7] : CPU.a[3], 3));
        CPU.a[2] = (song ? SONGS : SOUNDS) + 8 + sx16(CPU.d[0]);
        return resume(56, pc + 18);
    case 0x211cc: case 0x212fa:
        CPU.a[2] += 8;
        if (song) word(7, add16(CPU.d[7], 1));
        else ++CPU.a[3];
        return resume(song ? 24 : 32, pc + 4);
    case 0x211d0: case 0x212fe:
        flags_logic32(m68k_read32(CPU.a[2]));
        return resume(22, CPU.z ? pc + 4 : pc - 4);
    case 0x211d4: case 0x21228: case 0x21302: case 0x21356:
        return draw_name(song, 120, pc + 28);
    case 0x21212: case 0x21340:
        CPU.a[1] = (song ? SONGS : SOUNDS) + 8;
        word(0, lsl16(song ? CPU.d[7] : CPU.a[3], 3));
        flags_logic32(m68k_read32(CPU.a[1] + sx16(CPU.d[0])));
        return resume(66, pc + (CPU.z ? 20 : 16));
    case 0x21222: case 0x21350:
        if (song) word(7, add16(CPU.d[7], 1));
        else ++CPU.a[3];
        return resume(song ? 18 : 26, pc + 6);
    case 0x21226:
        CPU.d[7] = 0;
        flags_logic32(0);
        return resume(8, 0x21228);
    case 0x21354:
        CPU.a[3] = 0;
        return resume(8, 0x21356);
    case 0x21266:
        cmp16(CPU.d[5], -1);
        return resume(22, CPU.z ? 0x21278 : 0x2126c);
    case 0x21276:
        CPU.d[5] = UINT32_MAX;
        flags_logic32(-1);
        return resume(8, 0x21278);
    case 0x21278:
        flags_logic8(m68k_read8(MUSIC));
        return resume(26, CPU.z ? REFRESH : 0x21282);
    case 0x2128e:
        word(0, lsl16(CPU.d[7], 3));
        CPU.a[5] = m68k_read32(SONGS + 4 + sx16(CPU.d[0]));
        CPU.d[0] = sx16(CPU.a[5]);
        slot_long(CPU.d[0]);
        return call(104, 0x2ddba, 0x212a8);
    case 0x21394:
        word(0, CPU.a[5]);
        cmp16(CPU.d[0], -1);
        return resume(26, CPU.z ? 0x213ac : 0x2139c);
    case 0x213a8:
        CPU.a[5] = UINT32_MAX;
        return resume(8, 0x213ac);
    case 0x213ac:
        CPU.a[1] = SOUNDS + 4;
        word(5, lsl16(CPU.a[3], 3));
        CPU.d[5] = sx16(m68k_read32(CPU.a[1] + sx16(CPU.d[5])));
        slot_long(CPU.d[5]);
        return call(100, 0x2ddae, 0x213c4);
    default: abort();
    }
}

static uint32_t finish(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0x213fa:
        CPU.d[5] = 40;
        m68k_write16(sp + 4, 3);
        CPU.d[3] = 'S';
        flags_logic32('S');
        return resume(42, REFRESH);
    case 0x21438: case 0x2147e:
        CPU.d[5] = 40;
        flags_logic32(40);
        return call(36, 0x21a58, pc + 8);
    case 0x21440: case 0x21486:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? REFRESH : pc + 4);
    case 0x21444: case 0x2148a:
        m68k_write16(sp + 4, pc == 0x21444 ? 1 : 2);
        CPU.d[3] = 'S';
        flags_logic32('S');
        return resume(pc == 0x21444 ? 34 : 24, REFRESH);
    case 0x21492: return call(28, 0x21d06, 0x21498);
    case 0x21498:
        CPU.z = !(m68k_read8(sp + 7) & 8);
        return resume(26, CPU.z ? 0x214ba : 0x214a0);
    case 0x214a0:
        slot_word(13);
        push_word(8);
        push_word(1);
        return call(68, 0x2208a, 0x214b2);
    case 0x214b2:
        CPU.a[7] += 4;
        m68k_write16(CPU.a[7] + 6, 0);
        flags_logic16(0);
        return resume(32, 0x214ba);
    case 0x214ba:
        m68k_write16(sp + 6, add16(m68k_read16(sp + 6), 1));
        cmp16(CPU.d[3], 'S');
        return resume(38, CPU.z ? 0x214c6 : 0x20f1a);
    case 0x214c6:
        menus_close();
        word(0, CPU.a[5]);
        cmp16(CPU.d[0], -1);
        return resume(26, CPU.z ? 0x214da : 0x214ce);
    case 0x214da: return call(28, 0x4330, 0x214e0);
    case 0x214e0: return call(28, 0x4342, 0x214e6);
    case 0x214e6:
        slot_word(240);
        return call(40, 0x439a, 0x214f0);
    case 0x214f0:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, 0x214fc);
    case 0x214fc:
        CPU.a[7] += 2;
        m68k_write8(0xffbf7f, 1);
        slot_long(m68k_read32(CPU.a[7] + 8));
        return call(88, 0x4792, 0x21510);
    case 0x21510:
        flags_logic16(m68k_read16(sp + 4));
        return resume(22, CPU.z ? 0x21516 : 0x21594);
    case 0x21516:
        move_word(0, CPU.a[4]);
        return resume(14, CPU.z ? 0x21594 : 0x2151a);
    case 0x2151a: return call(28, 0xa41e, 0x21520);
    case 0x21520:
        flags_logic32(m68k_read32(0xffc260));
        return resume(30, CPU.z ? 0x21534 : 0x21528);
    case 0x21528:
        slot_long(m68k_read32(0xffc260));
        return call(56, 0x1220c, 0x21534);
    case 0x21534:
        flags_logic8(m68k_read8(VIEW));
        return resume(26, CPU.z ? 0x2154a : 0x2153c);
    case 0x2153c: return call(28, 0x54c8, 0x21542);
    case 0x21542:
        m68k_write8(VIEW, 1);
        flags_logic8(1);
        return resume(20, 0x2154a);
    case 0x2154a: return call(28, 0x21bfc, 0x21550);
    case 0x21550:
        m68k_write8(0xffbf7f, 0);
        slot_word(4);
        return call(60, 0xc7d0e, 0x21562);
    case 0x21562:
        slot_long(CPU.a[0]);
        return call(40, 0x4320, 0x2156a);
    case 0x2156a: return call(28, 0x4764, 0x21570);
    case 0x21570:
        flags_logic8(m68k_read8(MUSIC));
        return resume(26, CPU.z ? 0x21594 : 0x21578);
    case 0x21578:
        slot_word(4);
        push_word(0);
        return call(54, 0x437e, 0x21586);
    case 0x21586:
        CPU.a[7] += 2;
        CPU.d[0] = add32(sx16(CPU.d[0]), 8);
        slot_word(CPU.d[0]);
        return call(72, 0xa806, 0x21594);
    case 0x21594:
        CPU.d[0] = 0;
        m68k_write8(0xffbf2a, 0);
        m68k_write8(0xffbf2b, 0);
        m68k_write8(0xffbf7f, 0);
        move_word(0, m68k_read16(sp + 4));
        CPU.a[7] += 12;
        restore_regs(3, 7, 2, 5);
        return return_to_caller(184);
    default: abort();
    }
}

native_fn options_lookup(uint32_t pc) {
    if (pc < 0x20da2 || pc > 0x21594) return NULL;
    if ((pc >= 0x20e44 && pc <= 0x20ea8) || (pc >= 0x21012 && pc <= 0x21034) ||
        (pc >= 0x210a2 && pc <= 0x210c4) || (pc >= 0x2113a && pc <= 0x21154)) return labels;
    if (pc < 0x20f1a) return setup;
    if ((pc >= 0x20fde && pc <= 0x2100a) || (pc >= 0x21086 && pc <= 0x2109a) ||
        (pc >= 0x210fc && pc <= 0x21134) || pc == 0x21282 || pc == 0x2139c || pc == 0x214ce)
        return toggle;
    if ((pc >= 0x211b6 && pc <= 0x211d4) || (pc >= 0x21212 && pc <= 0x21228) ||
        (pc >= 0x21266 && pc <= 0x2128e && pc != 0x2126c) || (pc >= 0x212e4 && pc <= 0x21302) ||
        (pc >= 0x21340 && pc <= 0x21356) || (pc >= 0x21394 && pc <= 0x213ac)) return preview;
    if (pc == 0x213fa || (pc >= 0x21438 && pc <= 0x21444) || pc >= 0x2147e) return finish;
    return input;
}
