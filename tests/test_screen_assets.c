#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum { ENTRY = 0xc7c18, BASE = 0xffe01e, ACTIVE = 0xffe002 };

static void setup(void) {
    prepare();
    vdp_reset();
    m68k_write8(0xa01b21, 0);
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(BASE, 0x6000);
    m68k_write32(0xffe022, 0xe000c000);
}

static void dump_colors(void) {
    for (unsigned i = 0; i < CRAM_SIZE; ++i) {
        assert(putchar(VDP.cram[i] >> 8) != EOF);
        assert(putchar(VDP.cram[i] & 255) != EOF);
    }
}

/* Compare extraction against the actual guest loader, including its
 * scratch buffer reuse and overlapping writes to the window plane. */
void scene_snapshots(void) {
    for (unsigned id = 0; id < 15; ++id) {
        setup();
        m68k_write16(SP + 4, id);
        run_with_frames(0xc7d0e);
        assert(fwrite(VDP.vram, 1, VRAM_SIZE, stdout) == VRAM_SIZE);
        dump_colors();
    }
}

static void dump_vram(unsigned start, unsigned bytes) {
    assert(start + bytes <= VRAM_SIZE);
    assert(fwrite(VDP.vram + start, 1, bytes, stdout) == bytes);
}

/* Capture the initial upload and all three palette sweeps, including
 * the delay between steps. Start from the cartridge reset vector. */
void startup_snapshots(void) {
    prepare();
    vdp_reset();
    CPU.a[7] = m68k_read32(0);
    set_sr(0x2700);
    unsigned uploads = 0, frames = 0;
    bool queued = false;
    for (unsigned pc = m68k_read32(4), i = 0; pc != 0x17ee; ++i) {
        assert(i < 2000000);
        if (pc == 0x1894 || pc == 0x18c6) {
            if (!uploads) {
                dump_vram(0, 49*32);
                dump_vram(m68k_read16(0xffe022), 4096);
            }
            assert(!queued);
            queued = true;
        }
        unsigned next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) {
            vblank(pc);
            ++frames;
            if (queued) {
                dump_colors();
                ++uploads;
                queued = false;
            }
        }
        pc = next;
    }
    assert(!queued && uploads == 64 && frames == 200);
}

void mission_snapshots(void) {
    setup();
    run_with_frames(0xa41e);
    for (unsigned p = 0xa488; p < 0xa5a8; p += 8)
        dump_vram(m68k_read16(p), m68k_read16(p + 2) * 2);

    setup();
    init_sprites();
    run(0x9c2a);
    for (unsigned i = 64; i <= 106; ++i) {
        words(0x98dc, i, 0);
        words(0x9942, i, 0);
        run_with_frames(0xfe4);
        dump_vram(0xf280, 384);
        dump_vram(0xf4c0, 384);
        unsigned sprite = sx16(m68k_read16(0xffc732));
        assert(putchar((m68k_read16(sprite + 6) >> 13) & 3) != EOF);
    }
    /* Use the real two-stage cursor transfer for both halves. Smaller
     * sprites select only the first four patterns from a DMA slot. */
    for (int i = -1; i <= 30; ++i) {
        if (i >= 0 && m68k_read8(0x60e84 + 8*i) != 0) continue;
        if (i >= 0 && (!m68k_read32(0x60e84 + 8*i) || i == 7)) continue;
        setup();
        init_sprites();
        run(0x4ad2);
        m68k_write16(0xffbf62, 0xffff - 1);
        m68k_write16(0xffbf64, 0xffff - 1);
        words(0x4b34, i, i);
        CPU.a[5] = 0xc00004;
        CPU.a[6] = 0xc00000;
        run(0x6712);
        run(0x6712);
        dump_vram(0xf780, 512);
    }
    for (unsigned id = 1; id <= 27; ++id) {
        prepare();
        CPU.d[0] = id;
        run_frame_stack(0x1b1d4, 0xffffe0);
        for (unsigned j = 0; j < 4096; ++j)
            assert(putchar(m68k_read8(0xff6c98 + j)) != EOF);
    }
}

/* Stop before the separate text overlay and drain all queued transfers.
 * The two callers select the same pictures via distinct entry points. */
void card_snapshots(void) {
    enum { TOP = 0xffffe0, WINDOW = 0xd000 };
    for (unsigned mode = 0; mode < 3; ++mode) {
        bool starport = mode == 2;
        for (unsigned id = 0; id < (mode == 1 ? 19 : 33); ++id) {
            if (mode != 1 && (id == 6 || (id >= 18 && id < 28))) continue;
            setup();
            m68k_write16(BASE, WINDOW);
            m68k_write8(0xffc614, mode == 1);
            CPU.a[7] = TOP;
            CPU.d[0] = id;
            CPU.d[1] = 1;
            m68k_write16(TOP + 4, id);
            uint32_t pc = starport ? 0x9054 : 0x8302;
            for (int i = 0; pc != (starport ? 0x90e8u : 0x83deu); ++i) {
                assert(i < 100000);
                uint32_t next = unit_test_step(pc);
                if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
                pc = next;
            }
            run_frame_stack(0xfe4, TOP - 128);
            dump_vram(0x7000, 2920);
            for (unsigned row = 0; row < 7; ++row)
                dump_vram(WINDOW + 680 + row*128, 24);
            for (unsigned i = 0; i < 16; ++i) {
                assert(putchar(VDP.cram[i] >> 8) != EOF);
                assert(putchar(VDP.cram[i] & 255) != EOF);
            }
        }
    }
}

/* Capture the actual name tables. Keep the two planes apart even
 * when pattern zero is reused. The footprint captures start at (0,0). */
static void dump_cell(unsigned base, unsigned pos) {
    unsigned address = base + (pos & 63) * 8 + (pos >> 6) * 512;
    for (unsigned row = 0; row < 4; ++row) dump_vram(address + row*128, 8);
}

void battlefield_snapshots(void) {
    setup();
    m68k_write16(0xffe00a, 320);
    for (unsigned i = 0; i < 360; ++i) {
        m68k_write16(MAP_CELLS, i);
        assert(putchar((uint8_t)words(0x57e6, 0, 0)) != EOF);
        m68k_write16(MAP_CELLS, ((i % 128) << 9) | i);
        assert(putchar((uint8_t)words(0x57e6, 0, 0)) != EOF);
        words(0x5ede, 0, 0);
        dump_cell(0xc000, 0);
        dump_cell(0xe000, 0);
    }
    for (unsigned id = 2; id < 19; ++id) {
        if (id == 14) continue;
        setup();
        m68k_write16(0xffe00a, 320);
        run(0xb064);
        unsigned type = m68k_read32(0x6b94c + 4*id);
        unsigned layout = m68k_read16(type + FOOTPRINT);
        unsigned size = m68k_read16(FOOTPRINT_SIZES + 2*layout);
        m68k_write16(SP + 8, 0);
        m68k_write16(SP + 10, layout);
        m68k_write16(SP + 12, 0);
        words(0xae58, m68k_read16(type + 0x3e), 0);
        unsigned frames = 0;
        while (m68k_read16(0xffd2fa)) {
            assert(++frames < 10);
            unsigned head = sx16(m68k_read16(0xffd2fa));
            unsigned delay = m68k_read16(head + 8);
            assert(putchar(delay) != EOF);
            for (unsigned j = 0; j < size; ++j)
                dump_cell(0xc000, m68k_read16(FOOTPRINT_CELLS + 18*layout + 2*j));
            m68k_write16(0xfffffe, delay);
            /* No concurrent dynamic sprite uploads during this fixture. */
            m68k_write16(0xffd2fe, 500);
            m68k_write16(0xffd302, 500);
            run(0xb1c2);
        }
    }
    setup();
    for (unsigned i = 0; i < 3; ++i) {
        m68k_write16(0xfffffe, 10);
        run(0xb1c2);
        run_with_frames(0xfe4);
        dump_vram(0xdf20, 192);
        dump_vram(0x96c0, 3*288);
    }
}

/* Stop at the completion of each map before the numbers and text.
 * The final backdrop chunk reuses the existing LCW scratch buffer. */
void score_snapshots(void) {
    enum { TOP = 0xffffc0 };
    for (unsigned mission = 1; mission <= 3; ++mission) {
        setup();
        CPU.d[0] = mission;
        run_frame_stack(0x26c64, TOP);
        dump_vram(0, 7*4096);
        dump_vram(0xc000, 3584);
    }
    for (unsigned second = 0; second < 2; ++second) {
        setup();
        CPU.a[7] = TOP;
        uint32_t pc = second ? 0x26f06 : 0x26e36;
        for (unsigned i = 0; pc != (second ? 0x26f36u : 0x26e82u); ++i) {
            assert(i < 100000);
            uint32_t next = unit_test_step(pc);
            if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
            pc = next;
        }
        if (!second) dump_vram(0xa000, 4096);
        dump_vram(0xee00, 3584);
    }
}

static void scenes(void) {
    for (unsigned id = 0; id < 15; ++id) {
        setup();
        uint32_t entry = ENTRY + 16*id;
        uint32_t palette = m68k_read32(entry + 8);
        uint32_t saved_d4 = CPU.d[4], saved_a3 = CPU.a[3];
        m68k_write16(SP + 4, id);
        run_with_frames(0xc7d0e);
        assert(CPU.a[0] == (palette == UINT32_MAX ? 0xffffe334 : palette));
        assert(CPU.d[4] == saved_d4 && CPU.a[3] == saved_a3);
        assert(m68k_read16(0xffe2aa) == m68k_read16(0xffe2ac));
        if (m68k_read32(entry + 4)) {
            bool window = !m68k_read8(entry + 4);
            assert(VDP.reg[17] == (window ? 20 : 0));
            assert(VDP.reg[18] == (window ? 30 : 0));
        }
    }

    /* Every ROM map uses compressed spans. Supply a positive length
     * to the same loop to observe the raw source address and word count. */
    setup();
    CPU.a[7] = SP;
    CPU.d[3] = 126;
    CPU.d[4] = 0x1234ffe0;
    assert(unit_test_step(0xc7d54) == 0xc7d5c);
    assert(unit_test_step(0xc7d5c) == 0xc7d7e);
    assert(unit_test_step(0xc7d7e) == 0x38e);
    assert(CPU.a[0] == 0x1234ffe0 && CPU.d[1] == 0xffe0003f && CPU.d[4] == 0x1234005e);
}

static void panels(void) {
    for (unsigned win = 0; win <= 1; ++win) {
        setup();
        words(0xc7e58, 0xd000, 0);
        assert(m68k_read16(BASE) == 0xd000 && VDP.reg[3] == 0x34);
        words(win ? 0xc7e22 : 0xc7dec, 7, 0);
        assert(m68k_read32(0xffe030) == 0xd0000700);
        words(0x9d06, win, 0);
        assert(m68k_read32(0xffc752) == 0x8000f0);
        for (unsigned k = 0; k < 32; ++k)
            assert(m68k_read8(0xffe314 + k) == m68k_read8(0xa438 + k));
        run(0xc7e70);
        assert(m68k_read16(BASE) == 0x6000 && VDP.reg[3] == 24);
        run(0xc7e9e);
    }
}

static void screen(bool win) {
    setup();
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    m68k_write32(ACTIVE, 0x4500);
    uint32_t pc = win ? 0x128aa : 0x12992;
    unsigned polls = 0, changes = 0;
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 500000);
        if (pc == 0x4d46) {
            ++polls;
            pad_set(PAD_LEFT, polls < 46);
            pad_set(win ? PAD_START : PAD_C, polls == 46);
        }
        if (pc == 0xc7e22 || pc == 0xc7dec) {
            assert(pc == (win ? 0xc7e22 : 0xc7dec));
            assert(polls == 11*(changes + 1));
            ++changes;
            assert(m68k_read16(CPU.a[7] + 4) == (changes & 3));
        }
        uint32_t next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(CPU.a[7] == SP + 4 && changes == 4 && polls == 46);
    for (unsigned i = 3; i <= 6; ++i) assert(CPU.d[i] == 0xdead8880u + i);
    assert(m68k_read32(ACTIVE) == 0x4500 && m68k_read16(BASE) == 0x6000);
    assert(!VDP.reg[17] && !VDP.reg[18]);
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, 0);
}

void screen_assets_tests(void) {
    scenes();
    panels();
    screen(false);
    screen(true);
}
