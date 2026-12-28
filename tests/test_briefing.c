#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum { SAT = 0xffa62c, TEXT = 0xffc900, TOP = 0xffffe0, HANDLER = 0xffe002 };

static void setup(unsigned house) {
    prepare();
    vdp_reset();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, 0);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write8(0xffe2b2, 255);
    m68k_write16(PLAYER_HOUSE, house);
    CPU.a[6] = TOP;
}

static void vram_span(unsigned offset, unsigned n) {
    assert(offset + n <= VRAM_SIZE);
    assert(fwrite(VDP.vram + offset, 1, n, stdout) == n);
}

/* Isolated, checked loader runs for the asset importer. The stack must
 * remain above both territory buffers. Flush each queued facial transfer
 * separately so that all five frames can be checked in VRAM. */
void campaign_snapshots(void) {
    for (unsigned house = 0; house < 3; ++house) {
        setup(house);
        run_frame_stack(0x2596c, TOP);
        vram_span(0xd000, 0xfc0);
        vram_span(0xf000, 0xfc0);
        vram_span(0xa820, 0x900);
        for (unsigned i = 0; i < 41*8; ++i)
            assert(putchar(m68k_read8(SAT+i)) != EOF);
        CPU.a[7] = TOP;
        uint32_t pc = 0x26004;
        for (unsigned i = 0; pc != 0x2603a; ++i) {
            assert(i < 1000000);
            pc = unit_test_step(pc);
        }
        for (unsigned k = 0; k < 2; ++k) {
            for (unsigned f = 0; f < 5; ++f) {
                m68k_write16(TOP + 6, k);
                m68k_write16(TOP + 8, f);
                run_frame_stack(0x25a94, TOP);
                run_frame_stack(0xfe4, TOP);
                vram_span(k ? 0xb360 : 0xb120, k ? 0x460 : 0x240);
            }
        }
        for (unsigned mission = 0; mission < 9; ++mission) {
            setup(house);
            m68k_write16(TOP + 4, mission);
            m68k_write16(0xfff3b2, 0x3ff);
            run_frame_stack(0x2494e, TOP);
            run_frame_stack(0xfe4, TOP);
            vram_span(0x20, 2*0x39c0);
        }
    }
}

static void artwork(void) {
    for (unsigned house = 0; house < 3; ++house) {
        setup(house);
        m68k_write16(TOP + 10, house);
        m68k_write32(0xfff3b6, 0x00070008);
        run_frame_stack(0x2596c, TOP);
        assert(m68k_read16(0xffb3b4) == 1 && !CPU.imask);
        if (house) {
            assert(m68k_read16(0xffa76c) == 136);
            assert(m68k_read16(0xffa772) == 158);
        }
    }
    setup(0);
    for (unsigned k = 0; k < 3; ++k) {
        m68k_write16(TOP + 6, k);
        m68k_write16(TOP + 8, 2);
        run_frame_stack(0x25a94, TOP);
    }
    assert(m68k_read16(0xffe2ac) == 20);
    assert(m68k_read32(0xffe02c) == 0xff1480 && m68k_read32(0xffe030) == 0xb1200120);
    assert(m68k_read32(0xffe036) == 0xff2400 && m68k_read32(0xffe03a) == 0xb3600230);
}

static void lines(void) {
    setup(2);
    m68k_write32(TEXT, 0x410a0d42);
    m68k_write32(TOP + 4, TEXT);
    m68k_write32(TOP + 8, 0x00020002);
    run_frame_stack(0x25afe, TOP);
    unsigned p = 0xe284;
    assert(VDP.vram[p] == 0xc4 && VDP.vram[p+1] == 0xa1);
    assert(VDP.vram[p+3] == 0x6a && VDP.vram[p+129] == 0xa2);
    assert(!CPU.imask && CPU.a[0] == TOP);
}

static void prompt(bool lower) {
    setup(0);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    m68k_write16(TOP + 4, lower);
    m68k_write32(SAT + 72, 0x01230345);
    m68k_write16(SAT + 78, 0x0199);
    uint32_t pc = 0x25bb4;
    unsigned polls = 0, steps = 0;
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 200000);
        if (pc == 0x25caa) {
            ++polls;
            pad_set(PAD_UP, polls == 2 || (polls == 5 && !lower));
            pad_set(PAD_DOWN, polls == 3 || polls == 4);
            pad_set(PAD_C, polls == 6);
        }
        if (pc == 0x25cf4) ++steps;
        uint32_t next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    pad_set(PAD_C, 0);
    assert((uint16_t)CPU.d[0] == lower && CPU.a[7] == TOP + 4);
    assert(polls == 6 && steps == (lower ? 12 : 24));
    assert(m68k_read32(SAT + 72) == 0x01230345 && m68k_read16(SAT + 78) == 0x199);
}

static void slide(void) {
    setup(1);
    VDP.cram[48] = 0xeee;
    VDP.cram[49] = 0x04a;
    m68k_write16(SAT + 78, 320);
    m68k_write16(SAT + 78 + 8*31, 320);
    run_frame_stack(0x25dae, TOP);
    assert(!VDP.cram[48] && !VDP.cram[49]);
    assert(m68k_read16(SAT + 78) == 224 && m68k_read16(SAT + 78 + 8*31) == 296);
    assert(m68k_read16(0xffe006) == 24);
}

static void briefing_entry(void) {
    for (unsigned house = 0; house < 3; ++house) {
        setup(house);
        m68k_write32(TEXT, 0x412e423f);
        m68k_write8(TEXT + 4, 0);
        m68k_write16(0xffe41e, 0xab00);
        m68k_write16(TOP + 4, house == 2 ? 8 : house);
        m68k_write32(TOP + 6, TEXT);
        m68k_write16(TOP + 10, 1);
        for (unsigned repeat = 0; repeat < 2; ++repeat) {
            CPU.a[7] = TOP;
            m68k_write32(TOP, BACK);
            uint32_t pc = repeat ? 0x260e8 : 0x25eca;
            unsigned messages = 0, printed = 0, polls = 0;
            for (int i = 0; pc != BACK; ++i) {
                assert(i < 500000);
                if (pc == 0x1f9d6) {
                    ++messages;
                    uint32_t sp = CPU.a[7];
                    assert(m68k_read16(sp + 4) == house && m68k_read32(sp + 6) == 0xff3e80);
                    assert(m68k_read32(sp + 10) == TEXT && m68k_read8(0xffe41e) == 0xf0);
                    assert(m68k_read32(HANDLER) == 0x24724 && m68k_read16(0xffb3b4) == 1);
                }
                if (pc == 0x1fa3a) {
                    ++polls;
                    vblank(pc);
                    pad_set(PAD_B, repeat && (polls % 2 == 1));
                }
                if (pc == 0x25afe) {
                    uint32_t line = m68k_read32(CPU.a[7] + 4);
                    assert(m68k_read8(line) == 'A' + printed);
                    ++printed;
                }
                uint32_t next = unit_test_step(pc);
                if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
                pc = next;
            }
            pad_set(PAD_B, 0);
            assert(messages == 1 && printed == 2 && CPU.a[7] == TOP + 4);
            assert(repeat ? polls < 10 : polls > 60);
            assert(m68k_read16(0xffe41e) == 0xab00 && m68k_read16(0xffe010) == 1);
        }
        run_frame_stack(0x264c6, TOP);
        assert(!m68k_read32(HANDLER) && VDP.reg[5] == 0x78 && m68k_read16(0xffe010) == 1);
    }
}

static void wrapping(void) {
    setup(1);
    static const char input[] = "Four five six!Yo?Z.\rHi\nX.";
    static const char want[] = "Four five\rsix!\0Yo?\0Z.\0\r\0Hi\nX.\0";
    for (unsigned i = 0; i < sizeof input; ++i) m68k_write8(TEXT + i, input[i]);
    m68k_write32(TOP + 4, TEXT);
    m68k_write32(TOP + 8, 0xff0000);
    m68k_write16(TOP + 12, 10);
    assert((uint16_t)run_frame_stack(0x1fbb6, TOP) == 5);
    for (unsigned i = 0; i < sizeof want - 1; ++i)
        assert(m68k_read8(0xff0000 + i) == want[i]);

    /* The live entry starts in state 1. Enter state 0 through the
     * first signed displacement, with both values of the last-page flag. */
    for (int last = 0; last < 2; ++last) {
        CPU.a[4] = 0;
        CPU.d[5] = last;
        CPU.d[6] = 'C';
        uint32_t pc = 0x1fa56;
        for (int i = 0; i < 3; ++i) pc = unit_test_step(pc);
        assert(pc == 0x1fa80);
        pc = unit_test_step(pc);
        pc = unit_test_step(pc);
        pc = unit_test_step(pc);
        assert(CPU.a[4] == (last ? 5u : 1u));
        assert(pc == (last ? 0x1fb9a : 0x1fa96));
    }
    CPU.d[5] = CPU.d[6] = 1;
    assert(unit_test_step(0x1fa9a) == 0x1fa9e);
    assert(unit_test_step(0x1fa9e) == 0x1fb9a && CPU.a[4] == 5);
}

/* Follow the cartridge text pointers, including the optional advice
 * page in the fourth slot. VBlank also services the moving map pieces. */
static void campaign(unsigned entry, unsigned house, bool second) {
    setup(house);
    unsigned stage = entry == 0x1f3e6 ? 1 : 0;
    uint32_t messages = m68k_read32(0x87f30 + 4*house);
    m68k_write16(TOP + 4, house);
    m68k_write16(TOP + 6, stage);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned pages = 0, prompts = 0, taps = 0, presses = 0, post = 0;
    for (uint32_t pc = entry, i = 0; pc != BACK; ++i) {
        assert(i < 1300000);
        if (pc == 0x1f9d6) {
            unsigned slot = pages ? 3 : entry == 0x1f512 ? 1 : entry == 0x1f5a0 ? 2 : 0;
            uint32_t address = entry == 0x1f342 ? 0x87d74 + 4*house : messages + slot*4;
            assert(m68k_read32(CPU.a[7] + 10) == m68k_read32(address));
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
            pad_set(PAD_DOWN, second && prompts == 1 && presses == 1);
            pad_set(PAD_A, presses > 1);
        }
        if (pc == 0x25da6) pad_set(PAD_A, 0);
        if (pc == 0x1f560 || pc == 0x1f5e8) {
            pad_set(PAD_B, 0);
            pad_set(PAD_C, ++post == 2);
        }
        uint32_t next = unit_test_step(pc);
        if ((next == pc && (pc == 0xfda || pc == 0xfee)) ||
            (pc == 0x24a40 && next == 0x24a22)) vblank(next);
        pc = next;
    }
    assert(CPU.a[7] == TOP + 4 && !m68k_read32(HANDLER));
    assert(pages == 1u + (entry == 0x1f3e6 && second));
    if (entry == 0x1f342) assert((uint16_t)CPU.d[0] == !second);
    if (entry == 0x1f3e6) assert(prompts == pages);
    if (entry == 0x1f512 || entry == 0x1f5a0) assert(post == 2);
    pad_set(PAD_C, 0);
}

static void campaign_paths(void) {
    setup(1);
    run(0x1f340);
    for (unsigned house = 0; house < 3; ++house) {
        campaign(0x1f342, house, house == 1);
        campaign(0x1f3e6, house, house == 2);
    }
    campaign(0x1f512, 1, false);
    campaign(0x1f5a0, 2, false);
}

void briefing_tests(void) {
    artwork();
    lines();
    prompt(false);
    prompt(true);
    slide();
    wrapping();
    briefing_entry();
    campaign_paths();
}
