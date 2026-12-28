#include "unit_fixture.h"
#include "vdp.h"

enum {
    OWN = 0xffdbee, ENEMY = 0xffdbec, STAGE = 0xffc050, CREDIT = 0xffc058,
    END_MASK = 0xffc060, WIN_MASK = 0xffc062, TICKS = 0xffc598, SCORE = 0xffc05e,
    LIMIT = 0xffc144, CHECK_AT = 0xffdc28, REQUEST = 0xffc14c, RUNNING = 0xffc19c
};

static void conditions(void) {
    prepare();
    m68k_write16(HOUSE_BASE + 32, 900);
    m68k_write32(LIMIT, 1200);
    for (int mask = 0; mask < 16; ++mask) {
        m68k_write16(END_MASK, mask);
        m68k_write16(WIN_MASK, mask);
        for (int state = 0; state < 128; ++state) {
            int own = state & 1, enemy = (state >> 1) & 1, stage = (state >> 2) & 1;
            uint32_t money = (unsigned[]){899,900,65535,65536}[(state >> 3) & 3];
            int32_t ticks = (int[]){1199,1200,1300,-1}[(state >> 5) & 3];
            m68k_write16(OWN, own);
            m68k_write16(ENEMY, enemy);
            m68k_write16(STAGE, stage);
            m68k_write32(CREDIT, money);
            m68k_write32(TICKS, ticks);
            m68k_write8(0xffbe9c, 0);
            bool quota = (mask & 4) && money != 65535 && money >= 900;
            bool end = !own || (stage && !enemy) || quota;
            bool win = ((mask & 3) && own && (!stage || !enemy)) || quota;
            if (mask & 8) win &= ticks < 1200;
            assert((uint16_t)run(0x229b4) == end);
            assert(m68k_read8(0xffbe9c) == end);
            assert((uint16_t)run(0x22a28) == win);
        }
    }
    prepare();
    m68k_write16(OWN, 2);
    m68k_write32(TICKS, 20);
    m68k_write32(CHECK_AT, 20);
    assert((uint16_t)run(0x22aae) == 1 && m68k_read32(CHECK_AT) == 20);
    m68k_write32(TICKS, 21);
    run(0x22aae);
    assert(m68k_read32(CHECK_AT) == 321);
}

static uint32_t return_from_screen(void) {
    uint32_t next = m68k_read32(CPU.a[7]);
    CPU.a[7] += 4;
    return next;
}

/* Inspect the arguments at the screen boundaries without waiting for
 * menu input. The frame and scenario tests drive the game separately. */
static void transition(bool win, unsigned stage, int score) {
    prepare();
    m68k_write16(OWN, win);
    m68k_write16(WIN_MASK, 1);
    m68k_write16(STAGE, stage);
    m68k_write16(SCORE, score);
    m68k_write32(TICKS, 651);
    m68k_write32(0xffc5a4, 50);
    m68k_write16(0xffc09a, 31);
    m68k_write16(0xffc09e, 12);
    m68k_write16(HOUSE_BASE + OBJECT_FLAGS, 5);
    uint32_t pc = 0x22aae;
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    unsigned visits = 0;
    for (unsigned i = 0; pc != BACK && pc != 0x200; ++i) {
        assert(i < 10000);
        switch (pc) {
        case 0x2694e: case 0x128aa: case 0x1f512:
            assert(win);
            pc = return_from_screen();
            break;
        case 0x26a96: case 0x12992: case 0x1f5a0:
            assert(!win);
            pc = return_from_screen();
            break;
        case 0x1f340: case 0x4a20: case 0x12730:
            pc = return_from_screen();
            break;
        case 0x271de: {
            ++visits;
            uint32_t arg = CPU.a[7]+4;
            assert(m68k_read16(arg) == stage+1);
            assert((int16_t)m68k_read16(arg+2) == (win ? score : score < 0 ? 0 : score/10));
            assert(m68k_read32(arg+4) == 601);
            assert(m68k_read16(arg+8) == 12 && m68k_read16(arg+18) == 31);
            assert(m68k_read16(arg+20) == win);
            pc = return_from_screen();
            break;
        }
        default: pc = unit_test_step(pc);
        }
    }
    assert(visits == 1 && m68k_read16(STAGE) == stage + win);
    if (win && stage == 8) assert(pc == 0x200);
    else {
        assert(pc == BACK && CPU.a[7] == SP + 4);
        assert(m68k_read16(REQUEST) == 1 && m68k_read32(CHECK_AT) == 951);
        assert(m68k_read16(HOUSE_BASE + OBJECT_FLAGS) == 1);
    }
}

/* Drive the real main loop through its four phases and a house switch.
 * Substitute only the house choice and scenario screen. Stop by clearing
 * the running word at the end of the last iteration. */
static void play(void) {
    prepare();
    vdp_reset();
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffc024, 1);
    m68k_write32(0xffc288, INFO);
    m68k_write16(RUNNING, 1);
    m68k_write32(CHECK_AT, 20000);
    init_sprites();
    run(0x9c2a);
    run(0x9bda);
    run(0xb064);
    run(0x20608);
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    uint32_t pc = 0x124d8;
    unsigned frame = 0, screens = 0, phase = 0;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 300000);
        if (pc == 0x264f4) {
            ++screens;
            m68k_write16(0xff4d10 + OBJECT_FLAGS, 1);
            m68k_write32(0xffc278, 0xff4d10);
            m68k_write32(0xff4d10 + HOUSE_CREDITS, 100);
            pc = return_from_screen();
            continue;
        }
        if (pc == 0x26b86) {
            assert(frame == 5);
            CPU.d[0] = 0;
            pc = return_from_screen();
            continue;
        }
        if (pc == 0x1253a) {
            ++frame;
            if (frame == 2) m68k_write16(0xffc268, 0);
            if (frame == 5) m68k_write16(REQUEST, 2);
            if (frame > 1) m68k_write16(0xffc574, 80);
        }
        if (pc == 0x12642) {
            assert((uint8_t)CPU.d[3] == phase);
            phase = (phase + 1) % 4;
        }
        if (pc == 0x126a0 && frame == 6) m68k_write16(RUNNING, 0);
        uint32_t next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(screens == 2 && frame == 6 && phase == 1);
    assert(CPU.a[7] == SP + 4 && CPU.d[3] == 0xdead8883);
    /* Only four phases are produced by the loop itself. */
    CPU.d[0] = 4;
    assert(unit_test_step(0x12652) == 0x12658);
    assert(unit_test_step(0x12658) == 0x1267a);
}

void mission_loop_tests(void) {
    conditions();
    transition(true, 3, 300);
    transition(false, 3, 357);
    transition(false, 3, -233);
    transition(true, 8, 1199);
    play();
}
