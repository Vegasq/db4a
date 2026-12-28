#include "unit_fixture.h"
#include "vdp.h"
#include "input.h"

enum { TOP = 0xffffe0, DIRECTORY = 0x52c2c, LEVEL = 0xffc04c, STAGE = 0xffc050 };

static void setup(unsigned house, unsigned mission) {
    prepare();
    hal_reset_ram();
    vdp_reset();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, 0);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write16(0xffe022, 0xc000);
    m68k_write16(0xffe024, 0xe000);
    m68k_write8(0xffe2b2, 255);
    m68k_write16(0xffc224, 123);
    m68k_write16(0xffc228, 208);
    m68k_write16(0xffc230, 126);
    m68k_write16(0xffc22c, 127);
    m68k_write16(0xffc234, 33);
    m68k_write16(0xffc024, 1);
    m68k_write16(0xffc178, -1);
    m68k_write16(PLAYER_HOUSE, house);
    m68k_write16(STAGE, mission-1);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    uint32_t pc = 0x16ba4;
    for (unsigned i = 0; pc != 0x264f4; ++i) {
        assert(i < 50000);
        pc = unit_test_step(pc);
    }
}

static void scenario(unsigned house, unsigned mission, bool reload) {
    if (reload) {
        /* Re-enter at the mission request check, keeping the completed
         * world's state and the outcome routine's next level number. */
        CPU.a[7] = TOP;
        assert(m68k_read16(0xffc14c) == 1 && m68k_read16(LEVEL) == mission);
    } else setup(house, mission);
    /* Read the briefing, request advice, then accept the mission. Both
     * pages must use this house's actual four-pointer record. */
    uint32_t pc = reload ? 0x125ca : 0x264f4;
    uint32_t stop = reload ? 0x126a0 : BACK;
    uint32_t messages = m68k_read32(0x87f30 + 4*house) + 16*(mission-1);
    unsigned pages = 0, prompts = 0;
    unsigned taps = 0, presses = 0, loaded = 0;
    for (unsigned i = 0; pc != stop; ++i) {
        assert(i < 2200000);
        if (pc == 0x1f9d6) {
            assert(pages < 2 && m68k_read16(CPU.a[7]+4) == house);
            assert(m68k_read32(CPU.a[7]+10) == m68k_read32(messages + (pages ? 12 : 0)));
            ++pages;
            taps = 0;
        }
        if (pc == 0x1fa3a) {
            vblank(pc);
            pad_set(PAD_B, ++taps & 1);
        }
        if (pc == 0x25bb4) {
            ++prompts;
            presses = 0;
            pad_set(PAD_B, 0);
        }
        if (pc == 0x25caa) {
            ++presses;
            pad_set(PAD_DOWN, prompts == 1 && presses == 1);
            pad_set(PAD_A, presses > 1);
        }
        if (pc == 0x25da6) pad_set(PAD_A, 0);
        if (pc == 0x26566) {
            assert(CPU.d[0] == 1 && m68k_read16(0xffc148) == 1);
            ++loaded;
        }
        uint32_t next = unit_test_step(pc);
        if ((next == pc && (pc == 0xfda || pc == 0xfee)) ||
            (pc == 0x24a40 && next == 0x24a22)) vblank(next);
        pc = next;
    }
    assert(pages == 2 && prompts == 2);
    assert(loaded == 1 && !m68k_read16(0xffc148));
    assert(CPU.a[7] == (reload ? TOP : TOP + 4));
    if (reload) assert(!m68k_read16(0xffc14c));
    assert(m68k_read16(0xffc264) == 4);
    /* These are ROM map IDs. Some late scenarios share terrain. */
    static const unsigned maps[3][9] = {
        {19,20,21,22,23,24,25,27,17}, {1,2,3,4,5,6,7,8,27}, {10,11,12,13,14,15,16,17,8}
    };
    assert(m68k_read32(0xffc064) == maps[house][mission-1]);
    unsigned stream = m68k_read32(DIRECTORY + 8*(9 + house*9 + mission) + 4);
    for (unsigned i = 0; i < 14; ++i) {
        uint8_t c = m68k_read8(stream + 4 + i);
        assert(m68k_read8(0xffc088 + i) == c);
        if (!c) break;
    }
    assert(m68k_read16(LEVEL) == mission && m68k_read16(PLAYER_HOUSE) == house);
    unsigned player = m68k_read32(0xffc278);
    assert(player == m68k_read32(HOUSE_TABLE) + 70*house);
    assert(m68k_read16(player + 4) & 2);
    assert(m68k_read32(0xffc054) == m68k_read32(player + HOUSE_CREDITS));
    assert(m68k_read16(0xffdcbc) && m68k_read16(0xffd318));
}

/* None of the 27 streams omit the player's unit limit or contain an
 * F list. Check those reader branches independently in work RAM. */
static void uncommon(void) {
    prepare();
    CPU.a[7] = SP;
    m68k_write16(HOUSE_BASE + 4, 3);
    for (int i = 1; i < 4; ++i) m68k_write16(HOUSE_BASE + 70*i + 8, 10);
    uint32_t pc = 0x1629a;
    for (unsigned i = 0; pc != 0x162dc; ++i) {
        assert(i < 500);
        pc = unit_test_step(pc);
    }
    assert(m68k_read16(HOUSE_BASE + 8) == 47);
    m68k_write32(SP + 4, CTX);
    m68k_write16(CTX, 3);
    m68k_write16(SP + 8, 'F');
    run(0x16500);
    assert(m68k_read32(0xffc720) == CTX && CPU.a[0] == CTX + 8);
    m68k_write16(SP + 8, '?');
    run(0x16500);
    assert(CPU.a[0] == CTX);
    m68k_write16(SP + 8, 2);
    m68k_write16(SP + 10, '?');
    run(0x165ac);
    assert(CPU.a[0] == CTX + 6);
    CPU.a[7] = SP;
    CPU.a[3] = self;
    CPU.d[0] = 0;
    assert(unit_test_step(0x16840) == 0x16844);
    assert(unit_test_step(0x16844) == 0x47f2 && m68k_read32(SP) == self);
}

static void until(uint32_t pc, uint32_t stop) {
    for (unsigned i = 0; pc != stop; ++i) {
        assert(i < 5000);
        pc = unit_test_step(pc);
    }
}

static void restore_state(void) {
    prepare();
    CPU.a[7] = SP;
    CPU.d[3] = 41;
    CPU.d[4] = 4 * 41;
    occupy(41, 16, 2);
    until(0x265a8, 0x265ce);
    assert(m68k_read8(MAP_CELLS + 4*41 + 2) == 16);
    m68k_write16(self + OBJECT_FLAGS, 0);
    until(0x265a8, 0x265ce);
    assert(!m68k_read8(MAP_CELLS + 4*41 + 2));
    m68k_write16(0xffc178, 0);
    until(0x267da, 0x26800);
    assert(m68k_read32(0xffc174) == building);

    for (unsigned timer = 0; timer < 4; ++timer) {
        prepare();
        CPU.a[7] = SP;
        CPU.a[2] = building;
        m68k_write8(building + OBJECT_TYPE, 11);
        m68k_write8(building + LINKED_UNIT, 1);
        m68k_write16(building + 86, timer);
        m68k_write16(self + OBJECT_FLAGS, timer ? 5 : 1);
        until(0x2669c, 0x26704);
        assert(m68k_read8(building + LINKED_UNIT) == (timer ? 1 : 255));
        assert(m68k_read16(building + 86) == timer);
        if (timer) assert(m68k_read16(building + BUILDING_STATE) == 2);
    }
}

static void ending(void) {
    setup(1, 10);
    unsigned polls = 0, lines = 0;
    for (uint32_t pc = 0x264f4, i = 0; pc != 0x200; ++i) {
        assert(i < 1800000);
        if (pc == 0x12730) assert(m68k_read16(CPU.a[7] + 4) == 1);
        if (pc == 0x11888) ++lines;
        if (pc == 0x11846) pad_set(PAD_START, ++polls >= 3);
        uint32_t next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    pad_set(PAD_START, 0);
    assert(polls >= 3 && lines > 40);
    setup(0, 1);
    m68k_write32(CTX, 0xff024142);
    m68k_write8(CTX + 4, 0);
    CPU.d[0] = 3;
    CPU.a[0] = CTX;
    run_frame_stack(0x11888, TOP);
    unsigned pos = 0xc000 + 3*128 + 19*2;
    assert(VDP.vram[pos] == 0x44 && VDP.vram[pos+1] == 0xc1 && VDP.vram[pos+3] == 0xc2);
}

void scenario_tests(void) {
    ending();
    restore_state();
    uncommon();
    prepare();
    assert(!words(0x16098, 1, -1));
    for (unsigned house = 0; house < 3; ++house)
        for (unsigned mission = 1; mission <= 9; ++mission) scenario(house, mission, false);
}

/* Start from the freshly loaded world. Force only the counters used by
 * the outcome check and its deadline. Keep each file's masks, quota,
 * score, units, structures, messages and the original screen calls. */
static void outcome(unsigned house, unsigned mission, bool win) {
    scenario(house, mission, false);
    /* Consume the elapsed briefing time before the 180-tick exit. */
    run_frame_stack(0x4664, TOP);
    m68k_write16(0xffdbee, win);
    m68k_write16(0xffdbec, !win);
    m68k_write32(0xffc058, win ? 100000 : 65535);
    m68k_write32(0xffdc28, 0);
    m68k_write32(0xffc598, 1);
    unsigned pc = 0x22aae;
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned frames = 0, picture = 0, post = 0, taps = 0;
    unsigned first = 0, second = 0, credits = 0, pages = 0;
    for (unsigned i = 0; pc != BACK && pc != 0x200; ++i) {
        if (i == 3500000) fprintf(stderr, "timeout at %06X\n", pc);
        assert(i < 3500000);
        if (pc == 0x22af0) assert((uint16_t)CPU.d[0] == win);
        if (pc == 0x26a38) ++frames;
        if (pc == 0x128aa || pc == 0x12992) assert(pc == (win ? 0x128aa : 0x12992));
        if (pc == 0x1292e || pc == 0x12a16) pad_set(PAD_C, ++picture == 2);
        if (pc == 0x12968 || pc == 0x12a50) pad_set(PAD_C, 0);
        if (pc == 0x1f9d6) {
            uint32_t messages = m68k_read32(0x87f30 + 4*house) + 16*(mission-1);
            assert(m68k_read32(CPU.a[7]+10) == m68k_read32(messages + (win ? 4 : 8)));
            ++pages;
        }
        if (pc == 0x1fa3a) {
            vblank(pc);
            pad_set(PAD_B, ++taps & 1);
        }
        if (pc == 0x1f560 || pc == 0x1f5e8) {
            pad_set(PAD_B, 0);
            pad_set(PAD_C, ++post == 2);
        }
        if (pc == 0x271de) {
            pad_set(PAD_C, 0);
            assert(m68k_read16(CPU.a[7]+4) == mission);
            assert(m68k_read16(CPU.a[7]+24) == win);
        }
        if (pc == 0x272ca) pad_set(PAD_A, ++first == 2);
        if (pc == 0x272f2) pad_set(PAD_A, ++second == 2);
        if (pc == 0x12730) pad_set(PAD_A, 0);
        if (pc == 0x11846) pad_set(PAD_START, ++credits >= 3);
        unsigned next = unit_test_step(pc);
        if ((next == pc && (pc == 0xfda || pc == 0xfee)) ||
            (pc == 0x24a40 && next == 0x24a22)) vblank(next);
        pc = next;
    }
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, 0);
    assert(frames == 180 && picture == 2 && pages == 1 && post == 2);
    assert(first == 2 && second == (win && mission < 9 ? 2u : 0u));
    assert(m68k_read16(STAGE) == mission - 1 + win);
    if (win && mission == 9) assert(pc == 0x200 && credits >= 3);
    else {
        assert(pc == BACK && CPU.a[7] == TOP + 4 && !credits);
        assert(m68k_read16(LEVEL) == mission + win && m68k_read16(0xffc14c) == 1);
        scenario(house, mission + win, true);
    }
}

void campaign_tests(void) {
    for (unsigned house = 0; house < 3; ++house) {
        for (unsigned mission = 1; mission <= 9; ++mission) {
            printf("House %u mission %u\n", house, mission);
            fflush(stdout);
            outcome(house, mission, false);
            outcome(house, mission, true);
        }
    }
}
