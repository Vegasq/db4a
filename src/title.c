/* The title caller requests the long intro on the first visit. On
 * later visits it goes straight to Start Game, Options and Tutorial.
 * A3 keeps that flag and A4/A5 the original plane addresses. */
#include "skirmish.h"
#include "unit_internal.h"
#include "menus.h"

enum { MUSIC = 0xffdc50, EFFECTS = 0xffdc51, RESUME = 0xffc024 };

static uint32_t arg(unsigned value, uint32_t target) {
    slot_word(value);
    return call(40, target, m68k_cur_block + 10);
}

static uint32_t cue(unsigned id, uint32_t target) {
    CPU.d[0] = id;
    slot_long(id);
    return call(48, target, m68k_cur_block + 10);
}

static uint32_t tint(unsigned color, unsigned index, unsigned line, uint32_t target,
                     unsigned cleanup) {
    CPU.a[7] += cleanup;
    slot_word(color);
    push_word(index);
    push_word(line);
    return call(cleanup ? 84 : 68, target, m68k_cur_block + (cleanup ? 20 : 18));
}

static uint32_t intro(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x17414:
        save_regs(3, 7, 2, 5);
        CPU.a[7] -= 12;
        CPU.a[3] = sx16(m68k_read16(CPU.a[7] + 52));
        CPU.d[4] = 0;
        flags_logic32(0);
        return call(148, 0x4330, 0x17428);
    case 0x17428: return cue(0, 0x4792);
    case 0x17432:
        m68k_write32(CPU.a[7] + 8, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return call(44, 0x4342, 0x1743c);
    case 0x1743c: return arg(3, 0x43c2);
    case 0x17446: return call(28, 0x2dce8, 0x1744c);
    case 0x1744c: return arg(0xc000, 0x4448);
    case 0x17456:
        CPU.a[4] = sx16(CPU.d[0]);
        slot_word(0xe000);
        return call(44, 0x4466, 0x17462);
    case 0x17462:
        CPU.a[5] = sx16(CPU.d[0]);
        slot_word(0xb800);
        return call(44, 0x4484, 0x1746e);
    case 0x1746e:
        m68k_write16(CPU.a[7] + 6, CPU.d[0]);
        slot_word(0xb000);
        return call(52, 0x44a2, 0x1747c);
    case 0x1747c:
        m68k_write16(CPU.a[7] + 4, CPU.d[0]);
        slot_word(1);
        return call(52, 0x43a2, 0x1748a);
    case 0x1748a:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, 0x17496);
    case 0x17496:
        CPU.a[7] += 2;
        slot_word(3);
        push_word(0);
        return call(70, 0x4430, 0x174a6);
    case 0x174a6:
        CPU.a[7] += 2;
        return call(44, 0x4304, 0x174ae);
    case 0x174ae: return arg(12, 0xc7d0e);
    case 0x174b8:
        CPU.a[2] = CPU.a[0];
        CPU.d[6] = 1;
        flags_logic8(m68k_read8(MUSIC));
        return resume(38, CPU.z ? 0x174ce : 0x174c4);
    case 0x174c4: return cue(0, 0x2dd1e);
    case 0x174ce:
        move_word(0, CPU.a[3]);
        return resume(14, CPU.z ? 0x17758 : 0x174d4);
    case 0x174d4: case 0x17794:
        slot_long(CPU.a[2]);
        return call(40, 0x4320, pc + 8);
    case 0x174dc: return arg(0xfd40, 0x17bd6);
    case 0x174e6: case 0x175aa: case 0x177c4:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, pc + 2);
    case 0x174e8: case 0x17522: case 0x17586: case 0x1758c:
    case 0x175e0: case 0x175e6: case 0x177c6: case 0x1786a: case 0x17870:
        return call(28, 0x43f2, pc + 6);
    case 0x174ee: case 0x17528: case 0x175bc: case 0x17750: case 0x177cc:
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], pc == 0x17528 ? 300 : pc == 0x17750 ? 180 : 200);
        return resume(30, !CPU.c ? pc + 8 : pc == 0x175bc ? 0x175ac :
                      pc == 0x17750 ? 0x17742 : pc - 6);
    case 0x174f6: return arg(0, 0x17ba0);
    case 0x17500: case 0x17776: return arg(13, 0xc7d0e);
    case 0x1750a: case 0x17530: case 0x177a6:
        slot_long(pc == 0x17530 ? 0xffc28c : 0xa6e10);
        push_word(48);
        push_word(16);
        return call(76, 0x4308, pc + 20);
    case 0x1751e:
        CPU.a[7] += 4;
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(24, 0x17522);
    case 0x17544:
        CPU.a[7] += 4;
        return call(44, 0x17d4e, 0x1754c);
    case 0x1754c: case 0x17780: return call(28, 0x19a4e, pc + 6);
    case 0x17552:
        slot_word(3);
        push_word(28);
        push_word(16);
        save(0x173f0);
        return call(92, 0x1ff62, 0x17568);
    case 0x17568: case 0x1784c:
        CPU.a[7] += 8;
        return resume(26, pc + 42);
    case 0x1756c: case 0x17850: return tint(0x666, 14, 3, 0x4208, 0);
    case 0x1757e: case 0x175d8: case 0x17862:
        CPU.a[7] += 4;
        return call(44, 0x43f2, pc + 8);
    case 0x17592: case 0x17876: return tint(0xeee, 13, 3, 0x4208, 0);
    case 0x175a4: case 0x175fe: case 0x17888:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? pc - 56 : pc + 6);
    case 0x175ac: case 0x17742: return call(28, 0x4716, pc + 6);
    case 0x175b2: case 0x17748:
        flags_logic32(CPU.d[0]);
        return resume(14, !CPU.z ? pc + 4 : pc == 0x175b2 ? 0x175bc : 0x17750);
    case 0x175b6: case 0x17626: case 0x1774c:
        CPU.d[6] = 0;
        flags_logic32(0);
        return resume(18, 0x17758);
    case 0x175c4: return resume(10, 0x175ec);
    case 0x175c6: return tint(0, 14, 3, 0x4208, 0);
    case 0x175ec: return tint(0, 13, 3, 0x4208, 0);
    case 0x17604: return call(28, 0x17d4e, 0x1760a);
    case 0x1760a: return call(28, 0x17d44, 0x17610);
    case 0x17610: return call(28, 0x17d16, 0x17616);
    case 0x17616:
        move_word(3, CPU.d[0]);
        return resume(14, CPU.z ? 0x17610 : 0x1761a);
    case 0x1761a: case 0x1775c: return call(28, 0x17c22, pc + 6);
    case 0x17620:
        cmp16(CPU.d[3], 2);
        return resume(22, CPU.z ? 0x17626 : 0x1762c);
    case 0x1762c:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x17758 : 0x17632);
    default: abort();
    }
}

static uint32_t sequences(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x17632: case 0x1767c: case 0x176c4: case 0x1770a: case 0x17726: {
        bool skip = pc != 0x17632 && pc != 0x17726;
        if (skip) CPU.d[6] = 0;
        slot_long(pc == 0x17632 ? 0xa6e90 : 0xffc28c);
        push_word(48);
        push_word(0);
        push_word(1);
        return call(skip ? 94 : 90, 0x44c0, pc + 24);
    }
    case 0x1764a:
        CPU.a[7] += 6;
        return call(44, 0x17d98, 0x17652);
    case 0x17652: case 0x1769a: case 0x176e0:
        flags_logic8(m68k_read8(MUSIC));
        return resume(26, CPU.z ? pc + 18 : pc + 8);
    case 0x1765a: case 0x176a2: case 0x176e8: return cue(10, 0x2dd1e);
    case 0x17664: return arg(1, 0x17dc4);
    case 0x176ac: return arg(0, 0x17dc4);
    case 0x176f2: return arg(2, 0x17dc4);
    case 0x1766e: case 0x176b6: case 0x176fc:
        flags_logic16(CPU.d[0]);
        return resume(14, !CPU.z ? pc + 4 : pc == 0x1766e ? 0x1769a : pc + 42);
    case 0x17672: case 0x176ba: case 0x17700: return cue(10, 0x2ddc4);
    case 0x17694: case 0x176dc: case 0x17722:
        CPU.a[7] += 6;
        return resume(26, 0x17758);
    case 0x1773e:
        CPU.a[7] += 6;
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(24, 0x17742);
    default: abort();
    }
}

static uint32_t present(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x17758:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x1775c : 0x1776c);
    case 0x17762: case 0x1778a: return arg(0xfd40, 0x17b68);
    case 0x1776c: return arg(0xfe00, 0x17ba0);
    case 0x17786:
        move_word(0, CPU.a[3]);
        return resume(14, CPU.z ? 0x1778a : 0x1779c);
    case 0x1779c: return arg(1, 0x43c2);
    case 0x177ba:
        CPU.a[7] += 4;
        move_word(0, CPU.a[3]);
        return resume(30, CPU.z ? 0x177d4 : 0x177c0);
    case 0x177c0:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x177d4 : 0x177c4);
    case 0x177d4: return arg(127, 0x439a);
    case 0x177de: return tint(0, 13, 3, 0x1fe14, 0);
    case 0x177f0: return tint(0, 14, 3, 0x1fe14, 4);
    case 0x17804: case 0x1781c: case 0x17834: {
        static const uint32_t names[] = {0x173f8, 0x17403, 0x1740b};
        unsigned row = (pc - 0x17804)/24;
        CPU.a[7] += row ? 8 : 4;
        slot_word(3);
        push_word(0);
        push_word(0xa50 + 128 * row);
        save(names[row]);
        return call(108, 0x1ff62, pc + 24);
    }
    case 0x1788e: return call(28, 0x17a1c, 0x17894);
    case 0x17894: return tint(0x666, 13, 2, 0x1fe14, 0);
    case 0x178a6: return tint(0x666, 15, 2, 0x1fe14, 4);
    case 0x178ba:
        menus_open(MENU_TITLE);
        CPU.a[7] += 4;
        CPU.d[5] = 1;
        CPU.d[3] = 0;
        move_word(7, 900);
        return resume(50, 0x17976);
    default: return intro();
    }
}

static uint32_t poll(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x178c8: return call(28, 0x4d46, 0x178ce);
    case 0x178ce:
        if (skirmish.active) {
            word(4, 'A');
            return resume(30, 0x178f8);
        }
        CPU.d[0] = menus_input(MENU_TITLE, CPU.d[0]);
        word(4, CPU.d[0]);
        cmp16(CPU.d[0], 'D');
        return resume(30, CPU.z ? 0x178e0 : 0x178d8);
    case 0x178d8:
        cmp16(CPU.d[0], 'U');
        return resume(22, CPU.z ? 0x178e0 : 0x178de);
    case 0x178de: return resume(10, 0x178e4);
    case 0x178e0:
        move_word(7, 900);
        return resume(8, 0x178e4);
    case 0x178e4:
        move_word(7, sub16(CPU.d[7], 1));
        return resume(22, cond_gt() ? 0x178ee : 0x178ea);
    case 0x178ea:
        CPU.d[4] = 'D';
        flags_logic32('D');
        return resume(18, 0x178f8);
    case 0x178ee:
        slot_word(CPU.d[4]);
        return call(36, 0x17a9a, 0x178f6);
    case 0x178f6:
        move_word(4, CPU.d[0]);
        return resume(4, 0x178f8);
    case 0x178f8:
        word(0, CPU.d[4]);
        cmp16(CPU.d[0], 'A');
        return resume(26, CPU.z ? 0x17914 : 0x17900);
    case 0x17900: case 0x17906: case 0x1790c: {
        unsigned index = (pc - 0x17900)/6;
        cmp16(CPU.d[0], 'B' + index);
        return resume(22, CPU.z ? 0x17918 + 4*index : pc + 6);
    }
    case 0x17912: return resume(10, 0x17924);
    case 0x17914: case 0x17918: case 0x1791c: case 0x17920:
        CPU.d[6] = (pc - 0x17914)/4;
        flags_logic32(CPU.d[6]);
        return resume(18, 0x17926);
    case 0x17924:
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(8, 0x17926);
    case 0x17926: return call(28, 0x17a88, 0x1792c);
    case 0x1792c: return call(28, 0x43f2, 0x17932);
    case 0x17932:
        cmp16(CPU.d[3], 2);
        return resume(22, cond_ls() ? 0x17974 : 0x17938);
    case 0x17938:
        CPU.d[3] = 0;
        flags_logic16(CPU.d[5]);
        return resume(22, CPU.z ? 0x1795a : 0x1793e);
    case 0x1793e: return tint(0xeee, 13, 2, 0x4208, 0);
    case 0x1795a: return tint(0x666, 13, 2, 0x4208, 0);
    case 0x17950: case 0x1796c:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x17974 : pc + 6);
    case 0x17956: case 0x17972:
        CPU.d[5] = pc == 0x17972;
        flags_logic32(CPU.d[5]);
        return resume(CPU.d[5] ? 8 : 18, 0x17974);
    case 0x17974:
        word(3, add16(CPU.d[3], 1));
        return resume(8, 0x17976);
    case 0x17976:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x178c8 : 0x1797c);
    default: abort();
    }
}

static uint32_t leave(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1797c:
        menus_close();
        flags_logic8(m68k_read8(EFFECTS));
        return resume(26, CPU.z ? 0x1798e : 0x17984);
    case 0x17984: return cue(12, 0x2dd1e);
    case 0x1798e: return call(28, 0x17a5a, 0x17994);
    case 0x17994: return arg(240, 0x439a);
    case 0x1799e:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x179a2 : 0x179a6);
    case 0x179a2:
        move_word(0, CPU.a[3]);
        return resume(14, CPU.z ? 0x179ac : 0x179a6);
    case 0x179a6: return call(28, 0x2ddca, 0x179ac);
    case 0x179ac: return cue(0, 0x2ddc4);
    case 0x179b6: return call(28, 0x4330, 0x179bc);
    case 0x179bc: return call(28, 0x4342, 0x179c2);
    case 0x179c2: return call(28, 0x4304, 0x179c8);
    case 0x179c8:
        slot_word(m68k_read16(CPU.a[7] + 4));
        return call(44, 0x44a2, 0x179d2);
    case 0x179d2:
        slot_word(CPU.a[4]);
        return call(36, 0x4448, 0x179da);
    case 0x179da:
        slot_word(CPU.a[5]);
        return call(36, 0x4466, 0x179e2);
    case 0x179e2:
        slot_word(m68k_read16(CPU.a[7] + 6));
        return call(44, 0x4484, 0x179ec);
    case 0x179ec:
        slot_long(m68k_read32(CPU.a[7] + 8));
        return call(52, 0x4792, 0x179f6);
    case 0x179f6: return call(28, 0x4352, 0x179fc);
    case 0x179fc:
        CPU.d[3] = 15;
        flags_logic32(15);
        return resume(8, 0x179fe);
    case 0x179fe: return call(28, 0x43f2, 0x17a04);
    case 0x17a04:
        word(3, sub16(CPU.d[3], 1));
        return resume(18, CPU.z ? 0x17a08 : 0x179fe);
    case 0x17a08: return call(28, 0x2dc98, 0x17a0e);
    case 0x17a0e:
        move_word(0, CPU.d[6]);
        CPU.a[7] += 12;
        restore_regs(3, 7, 2, 5);
        return return_to_caller(120);
    default: abort();
    }
}

/* Read tile IDs via the cartridge's own offset table. */
static void parameter(unsigned key, unsigned extra, uint32_t address) {
    CPU.d[0] = 2 * m68k_read16(CPU.a[1] + key);
    m68k_write16(address, m68k_read16(CPU.a[1] + CPU.d[0] + extra));
}

static uint32_t startup(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x931c:
        save_regs(3, 4, 1, 0);
        CPU.a[7] -= 8;
        return call(72, 0x43f6, 0x9328);
    case 0x9328: return call(28, 0x43f2, 0x932e);
    case 0x932e: return call(28, 0x442e, 0x9334);
    case 0x9334: {
        static const unsigned enabled[] = {
            0xffc154, 0xffc24c, 0xffc250, 0xffc19c, 0xffc26c, 0xffc270,
            0xffc180, 0xffc184, 0xffc568, 0xffc56a, 0xffc56e
        };
        static const unsigned empty[] = {0xffc170, 0xffc190, PLAYER_HOUSE, 0xffc350, 0xffc178, 0xffc17c};
        for (unsigned i = 0; i < sizeof enabled / sizeof *enabled; ++i)
            m68k_write16(enabled[i], 1);
        for (unsigned i = 0; i < sizeof empty / sizeof *empty; ++i)
            m68k_write16(empty[i], -1);
        m68k_write16(0xffc1f8, 10);
        m68k_write16(0xffc280, 11);
        m68k_write16(0xffc282, 4);
        m68k_write16(0xffc284, 8);
        m68k_write16(0xffc286, 3);
        m68k_write8(MUSIC, 1);
        m68k_write8(EFFECTS, 1);
        m68k_write8(0xffbf7c, 1);
        m68k_write16(0xffdbfc, 0);
        m68k_write16(0xffc56c, 2);
        m68k_write16(0xffc1ac, 2);
        CPU.a[1] = m68k_read32(0x4aa24);
        parameter(14, 30, 0xffc224);
        parameter(20, 0, 0xffc228);
        parameter(16, 4, 0xffc230);
        parameter(18, 0, 0xffc22c);
        parameter(12, 0, 0xffc234);
        CPU.x = false;
        m68k_write16(0xffc608, 1024);
        m68k_write32(0xffc60c, 0xff0400);
        slot_word(6);
        return call(886, 0xc7e9e, 0x9464);
    }
    case 0x9464:
        /* Returning from a match goes straight to the title choices. */
        CPU.d[4] = !skirmish.active;
        skirmish = (struct skirmish_config){0};
        m68k_write16(RESUME, 0);
        flags_logic16(0);
        return resume(38, 0x94ce);
    case 0x9470:
        CPU.d[4] = 0;
        word(0, CPU.d[3]);
        cmp16(CPU.d[0], 1);
        return resume(34, CPU.z ? 0x9488 : 0x947a);
    case 0x947a:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x94b2 : 0x9480);
    case 0x9480:
        cmp16(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x94ba : 0x9486);
    case 0x9486: case 0x94b8: return resume(10, 0x94ce);
    case 0x9488: return arg(0, 0x20da2);
    case 0x9492:
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 3);
        return resume(26, CPU.z ? 0x949a : 0x94aa);
    case 0x949a: return call(28, 0x215bc, 0x94a0);
    case 0x94a0:
        m68k_write16(RESUME, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(26, CPU.z ? 0x94aa : 0x94a8);
    case 0x94a8:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x94aa);
    case 0x94aa:
        cmp16(CPU.d[3], 3);
        return resume(22, CPU.z ? 0x94b0 : 0x94ce);
    case 0x94b0: return resume(10, 0x9488);
    case 0x94b2: case 0x94ba: return call(28, 0x30674, pc + 6);
    case 0x94c0:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x94c4 : 0x94ce);
    case 0x94c4: return cue(0, 0x4a00);
    case 0x94ce:
        flags_logic16(m68k_read16(RESUME));
        return resume(26, CPU.z ? 0x94d6 : 0x94e2);
    case 0x94d6:
        slot_word(CPU.d[4]);
        return call(36, 0x17414, 0x94de);
    case 0x94de:
        move_word(3, CPU.d[0]);
        return resume(14, CPU.z ? 0x94e2 : 0x9470);
    case 0x94e2:
        CPU.a[7] += 8;
        restore_regs(3, 4, 1, 0);
        return return_to_caller(60);
    default: abort();
    }
}

native_fn title_lookup(uint32_t pc) {
    if (pc >= 0x931c && pc <= 0x94e2) return startup;
    if (pc < 0x17414 || pc > 0x17a0e) return NULL;
    if (pc >= 0x1797c) return leave;
    if (pc >= 0x178c8) return poll;
    if (pc >= 0x17758) return present;
    if (pc >= 0x17632 && pc <= 0x1773e) return sequences;
    return intro;
}
