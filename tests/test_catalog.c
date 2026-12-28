#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum { GRID = 0xffbf8e, SHAPE = 0xffbfaa, PREVIEW = 0xffbfba, MODE = 0xffc614,
       ACTIVE = 0xffc578, SELECTION = 0xffbfa1, LABEL = 0xffc5b0, TOP = 0xffffe0 };

static void setup(void) {
    prepare();
    vdp_reset();
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write16(0xffe01e, 0xd000);
    m68k_write8(0xa01b21, 0);
    init_sprites();
    m68k_write32(ACTIVE, building);
    m68k_write8(building + OBJECT_TYPE, 8);
}

static void sprites(void) {
    setup();
    run_with_frames(0x20060);
    for (int i = 0; i < 4096; i += 2)
        assert(VDP.vram[0xd000+i] == 0x24 && VDP.vram[0xd001+i] == 0x20);
    run(0x808a);
    run(0x7e1e);
    run(0x7e30);
    CPU.a[0] = 0x883a;
    CPU.a[1] = sx16(0xf5b0);
    CPU.d[0] = 0x8834;
    CPU.d[1] = 64;
    run(0x1000);
    uint32_t shape = CPU.a[0];
    m68k_write16(SHAPE, shape);
    words(0x7e30, -1, 0);
    assert(m68k_read8(shape + 7) & 128);
    words(0x7e30, 6, 0);
    assert(m68k_read32(shape + 8) == 0x8864 && !(m68k_read8(shape + 7) & 128));
    CPU.a[0] = 0x883a;
    CPU.a[1] = sx16(0xf5b0);
    CPU.d[0] = 0x8834;
    CPU.d[1] = 192;
    run(0x1000);
    unsigned extra = CPU.a[0];
    m68k_write16(0xffc768, 0x2462);
    m68k_write16(SP + 4, 0);
    run_with_frames(0x7e8e);
    uint32_t preview = sx16(m68k_read16(PREVIEW));
    assert(!(m68k_read8(extra + 7) & 128));
    assert(m68k_read16(preview + 6) & 0x2000);
    assert(VDP.vram[0x8020] == 0x77 && VDP.vram[0x8021] == 0xbb);
    run(0x808a);
    assert(m68k_read8(preview + 7) & 128);
    run(0x7e1e);
    assert(!(m68k_read8(preview + 7) & 128));
    run(0x7f8c);
    run(0x7f8c);
    run(0x85ea);
    run_with_frames(0x7f4a);
    run_with_frames(0x8896);
    m68k_write32(GRID - 4, 0x00020001);
    m68k_write32(0xffbfc8, 0x00020001);
    m68k_write8(GRID + 5, -3);
    m68k_write8(0xffbfcc + 5, -3);
    assert((int16_t)run(0x7f6e) == -3);
    assert(run(0x88ba) == 253);
}

static void expect_label(const char *s) {
    assert(CPU.a[0] == LABEL);
    for (unsigned i = 0; s[i]; ++i) assert(m68k_read8(LABEL+i) == (unsigned char)s[i]);
}

static void detail(void) {
    setup();
    m68k_write8(SELECTION, 9);
    words(0x276e8, 9, 0);
    expect_label("    Tank         300");
    words(0x276e8, 4, 1);
    expect_label("* Upgrade * ");
    m68k_write8(SELECTION, 4);
    words(0x276e8, 4, 1);
    assert(m68k_read8(LABEL+19) != ' ');
    words(0x276e8, -1, 0);
    expect_label("                                    ");
    words(0x276e8, -2, 0);
    expect_label("Dmg:        ");
    words(0x276e8, -4, 0);
    expect_label("Dmg:        ");
    /* No original name exceeds the display width and upgrades use
     * nonnegative prices. Check the signed guards at each boundary. */
    CPU.d[0] = 13;
    assert(unit_test_step(0x277fc) == 0x27804);
    assert(unit_test_step(0x27804) == 0x27806 && CPU.d[6] == 12);
    CPU.d[6] = 13;
    assert(unit_test_step(0x27806) == 0x27814);
    assert(unit_test_step(0x27814) == 0x27816 && !CPU.d[0]);
    CPU.d[3] = -11;
    assert(unit_test_step(0x277da) == 0x277dc);
    assert(unit_test_step(0x277dc) == 0x277e2 && (int16_t)CPU.d[3] == -5);
}

static void panel(bool yard) {
    setup();
    m68k_write8(MODE, yard);
    unsigned limit = yard ? 19 : 27;
    m68k_write8(0xffc618, limit);
    m68k_write32(0xffc61c, CTX);
    for (unsigned i = 0; i <= limit; ++i) m68k_write8(CTX + i, 255);
    m68k_write8(CTX + 12, 12);
    m68k_write8(CTX + limit, 8);
    m68k_write8(0xffbf85, 8);
    m68k_write32(TOP + 4, 0xff6000);
    run_frame_stack(0x809c, TOP);
    assert(m68k_read32(0xffe002) == 0x4500);
    assert(m68k_read8(CTX + limit) == limit && m68k_read8(0xffbfa0) == 8);
    assert(m68k_read8(GRID + 3) == 12 && m68k_read8(GRID + 4) == limit);
    assert(m68k_read8(GRID + 5) == 128 && m68k_read8(SELECTION) == 255);
    assert(m68k_read32(0xff6040) == m68k_read32(0xa69d0));
    m68k_write16(TOP + 4, 1);
    run_frame_stack(0x7e8e, TOP);
    assert(m68k_read16(sx16(m68k_read16(PREVIEW)) + 6) & 0x4000);
    for (int k = -5; k < 2; ++k) {
        CPU.d[0] = k;
        CPU.d[1] = 1;
        m68k_write8(SELECTION, k);
        run_frame_stack(0x8302, TOP);
    }
    /* The negative selector guard precedes the literal 11 check,
     * so only a direct entry can reach the conversion to type 8. */
    CPU.d[0] = 11;
    assert(unit_test_step(0x832c) == 0x8332);
    assert(unit_test_step(0x8332) == 0x8334 && CPU.d[0] == 8);
}

static void navigate(void) {
    panel(true);
    /* Case 14 reaches the common handler through a NOP, 15 directly. */
    for (unsigned i = 0; i < 16; ++i) {
        CPU.a[7] = TOP;
        m68k_write8(0xffe41a, i);
        uint32_t pc = unit_test_step(0x8462);
        assert(pc == 0x847e + 2*i);
        if (i == 14) assert(m68k_read16(pc) == 0x4e71);
        if (i < 15) pc = unit_test_step(pc);
        assert(pc == (i < 12 && (i&3) == 1 ? 0x84b6u :
                      i < 12 && (i&3) == 2 ? 0x84beu :
                      i == 4 ? 0x84a4u : i == 8 ? 0x84aau : 0x849cu));
    }
    static const struct { unsigned input, cell; } moves[] = {
        {0,0}, {4,0}, {1,0}, {8,1}, {8,2}, {8,2}, {2,2}, {4,1}, {2,4}, {1,1}, {4,0}
    };
    for (unsigned i = 0; i < sizeof moves / sizeof *moves; ++i) {
        m68k_write8(0xffe41a, moves[i].input);
        run_frame_stack(0x8462, TOP);
        unsigned cell = moves[i].cell;
        assert(m68k_read16(GRID-4) == cell%3 && m68k_read16(GRID-2) == cell/3);
        assert(m68k_read32(0xffbf80) == m68k_read32(0x4a14a + 8*cell));
        unsigned color = m68k_read8(0x85dc + (((i+1) >> 3) & 3));
        for (unsigned j = 0; j < 384; ++j)
            assert(m68k_read8(0xff0000+j) == (m68k_read8(0x49fbc+j) ? 17*color : 0));
    }
}

/* B and C are ignored. Move right to the disabled repair command,
 * try it, then move left and accept the return command. */
static void modal(void) {
    setup();
    run(0x9c2a);
    run(0x9bda);
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    m68k_write16(0xffe01e, 0x6000);
    m68k_write32(0xffe022, 0xe000c000);
    m68k_write8(MODE, 1);
    m68k_write8(0xffbf85, 8);
    m68k_write16(0xffc574, -1);
    m68k_write8(0xffe2b2, 255);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned polls = 0, denied = 0;
    static const int keys[] = {PAD_B, PAD_C, PAD_RIGHT, PAD_A, PAD_LEFT, PAD_A};
    for (unsigned pc = 0x287d8, i = 0; pc != BACK; ++i) {
        assert(i < 1000000);
        if (pc == 0x28872) {
            assert(polls < sizeof keys / sizeof *keys);
            for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, bit == keys[polls]);
            ++polls;
        }
        if (pc == 0x288d8) ++denied;
        uint32_t next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    pad_set(PAD_A, 0);
    assert(denied == 1 && polls == 6 && (int16_t)CPU.d[0] == -1);
    assert(CPU.a[7] == TOP+4 && !m68k_read32(0xffe002));
    assert(!m68k_read8(0xffbf7f) && !m68k_read8(0xffbf2b));
}

static void restrictions(void) {
    setup();
    CPU.a[7] = TOP;
    CPU.d[3] = -5;
    assert(unit_test_step(0x288aa) == 0x288b0);
    assert(unit_test_step(0x288b0) == 0x288d8);
    m68k_write8(building + OBJECT_TYPE, 5);
    for (unsigned choice = 0; choice < 3; ++choice) {
        CPU.d[3] = choice;
        assert(unit_test_step(0x288b8) == 0x288c6);
        unsigned pc = unit_test_step(0x288c6);
        if (pc == 0x288ca) pc = unit_test_step(pc);
        if (pc == 0x288d0) pc = unit_test_step(pc);
        assert(pc == (choice == 2 ? 0x28906u : 0x288d8u));
    }
    CPU.a[3] = self;
    m68k_write32(0xffc260, self);
    assert(unit_test_step(0x2899a) == 0x289a2);
    assert(unit_test_step(0x289a2) == 0x1220c && m68k_read32(TOP) == self);
    CPU.a[7] = TOP;
    CPU.d[3] = 14;
    assert(unit_test_step(0x289c6) == 0x289d0);
    assert(unit_test_step(0x289d0) == 0x9cdc);
}

enum { STOCK = 0xffc2a0, OFFERS = 0xffc2d8, PORT_GRID = 0xffbfcc, PORT_CURSOR = 0xffbfc0 };

static void port_setup(void) {
    setup();
    m68k_write8(building + OBJECT_TYPE, 11);
    for (unsigned i = 0; i < 28; ++i) m68k_write16(STOCK + 2*i, -1);
    m68k_write16(STOCK + 2, 3);
    m68k_write16(STOCK + 18, 2);
    m68k_write16(STOCK + 20, 0);
}

static void market(void) {
    port_setup();
    run(0x8f10);
    assert(m68k_read32(PORT_GRID) == 0x1c1f2001);
    assert(m68k_read32(PORT_GRID+4) == 0x090affff);
    assert(m68k_read16(0xffbf88) == 18000);
    assert(m68k_read32(OFFERS+12) == 0x90002);
    unsigned price = m68k_read16(OFFERS+16);
    assert(price >= 180 && price <= 480);
    m68k_write16(OFFERS+16, 399);
    m68k_write8(0xffbfb4, 1);
    m68k_write8(0xffbfb5, 1);
    run(0x8f10);
    assert(m68k_read32(PORT_GRID) == 0x1c1d1e01);
    assert(m68k_read16(OFFERS+16) == 399);
    words(0x2793c, 9, 0);
    expect_label("    Tank         399");
    words(0x2793c, 10, 0);
    expect_label("Out Of Stock");
    for (int id = 28; id <= 32; ++id) {
        words(0x2793c, id, 0);
        expect_label(id == 29 || id == 31 ? "Dmg:" : "            ");
    }
    /* The leading command test diverts IDs above 27 before the
     * second range check. Exercise the dormant total label directly. */
    CPU.a[6] = SP;
    CPU.d[3] = 28;
    assert(unit_test_step(0x27a00) == 0x27a2c);
    assert(unit_test_step(0x27a2c) == 0x27a3a && CPU.a[3] == SP - 60);
    CPU.d[0] = 13;
    assert(unit_test_step(0x27a54) == 0x27a5c);
    assert(unit_test_step(0x27a5c) == 0x27a5e && CPU.d[6] == 12);
    CPU.d[6] = 13;
    assert(unit_test_step(0x27a5e) == 0x27a6c);
    assert(unit_test_step(0x27a6c) == 0x27a6e && !CPU.d[0]);
}

static void port_panel(void) {
    port_setup();
    m68k_write32(TOP + 4, 0xff6000);
    run_frame_stack(0x8dd4, TOP);
    assert(m68k_read32(0xffe002) == 0x4500);
    assert(m68k_read32(0xff6040) == m68k_read32(0xa6c50));
    m68k_write16(TOP + 4, 9);
    run_frame_stack(0x9054, TOP);
    assert(CPU.a[0] == m68k_read32(0x8f1c8 + 4*9));
    assert(m68k_read32(LABEL + 4) == 0x54616e6b);
    for (unsigned i = 0; i < 16; ++i) {
        m68k_write8(0xffe41a, i);
        unsigned pc = unit_test_step(0x916c);
        assert(pc == 0x9188 + 2*i);
        if (i == 14) assert(m68k_read16(pc) == 0x4e71);
        if (i < 15) pc = unit_test_step(pc);
        assert(pc == (i < 12 && (i&3) == 1 ? 0x91c0u :
                      i < 12 && (i&3) == 2 ? 0x91c8u :
                      i == 4 ? 0x91aeu : i == 8 ? 0x91b4u : 0x91a6u));
    }
    static const struct { unsigned input, cell; } moves[] = {
        {0,0}, {4,0}, {1,0}, {8,1}, {8,2}, {8,2}, {2,5}, {4,4}, {2,4}, {1,1}, {4,0}
    };
    for (unsigned i = 0; i < sizeof moves / sizeof *moves; ++i) {
        m68k_write8(0xffe41a, moves[i].input);
        run_frame_stack(0x916c, TOP);
        unsigned cell = moves[i].cell;
        assert(m68k_read16(PORT_GRID-4) == cell%3 && m68k_read16(PORT_GRID-2) == cell/3);
        assert(m68k_read32(PORT_CURSOR) == m68k_read32(0x4a56e + 8*cell));
    }
    for (unsigned i = 0; i < 12; ++i) {
        m68k_write16(0xffc00e, i&1);
        m68k_write16(0xffc014, i&1 ? 0 : 179);
        run_frame_stack(0x88d6, TOP);
        unsigned frame = m68k_read16(0xffc014);
        assert(frame == 0 || frame == 179);
        assert(m68k_read16(0xffc00a) == m68k_read16(0x8b0a+4*frame));
    }
}

static void port_order(bool purchase) {
    port_setup();
    run(0xb064);
    run(0x20608);
    m68k_write16(0xffbea2, 64);
    m68k_write32(0xffd4b4, building);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write16(HOUSE_BASE + 8, 90);
    m68k_write16(HOUSE_BASE + 0x30, -1);
    m68k_write32(HOUSE_BASE + HOUSE_CREDITS, 1000);
    m68k_write16(STOCK + 18, 1);
    m68k_write16(0xffbf88, 300);
    m68k_write16(OFFERS + 4, 120);
    m68k_write16(OFFERS + 16, 321);
    run(0x9c2a);
    run(0x9bda);
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    m68k_write16(0xffe01e, 0x6000);
    m68k_write32(0xffe022, 0xe000c000);
    m68k_write16(0xffc574, -1);
    m68k_write8(0xffe2b2, 255);
    CPU.a[2] = building;
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    static const int buy[] = {PAD_B, PAD_C, PAD_RIGHT, PAD_A, PAD_LEFT, PAD_DOWN,
                              PAD_A, PAD_RIGHT, PAD_A};
    static const int leave[] = {PAD_A};
    unsigned polls = 0, denied = 0;
    for (unsigned pc = 0x28a14, i = 0; pc != BACK; ++i) {
        assert(i < 1000000);
        if (pc == 0x28aae) {
            assert(polls < (purchase ? sizeof buy / sizeof *buy : 1));
            int key = (purchase ? buy : leave)[polls++];
            for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, bit == key);
        }
        if (pc == 0x28b6c || pc == 0x28c4e) ++denied;
        unsigned next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    pad_set(PAD_A, 0);
    assert(CPU.a[7] == TOP + 4 && CPU.a[2] == building);
    assert(polls == (purchase ? 9u : 1u) && denied == (purchase ? 2u : 0u));
    assert(m68k_read32(HOUSE_BASE + HOUSE_CREDITS) == (purchase ? 679u : 1000u));
    assert(m68k_read16(STOCK+2) == 3 && m68k_read16(STOCK+18) == !purchase);
    assert(m68k_read16(0xffc348) == purchase);
    assert(!m68k_read8(0xffbf7f) && !m68k_read8(0xffbf2b));
}

static void port_guards(void) {
    port_setup();
    CPU.a[2] = building;
    CPU.a[7] = TOP;
    static const unsigned commands[] = {0x28c98, 0x28b0a, 0x28b5a, 0x28b6c, 0x28b6c};
    for (unsigned k = 0; k <= 4; ++k) {
        CPU.d[0] = 28+k;
        assert(unit_test_step(0x28adc) == 0x28aec);
        assert(unit_test_step(0x28aec) == 0x28af6);
        assert(unit_test_step(0x28af6) == commands[k]);
    }
    unsigned pc = 0x28b0a;
    for (unsigned i = 0; pc != 0x28c98; ++i) {
        assert(i < 10000);
        pc = unit_test_step(pc);
    }
    assert(m68k_read8(building + OBJECT_FLAGS) & 32);
    pc = 0x28b5a;
    while (pc != 0x28c98) pc = unit_test_step(pc);
    assert(!(m68k_read8(building + OBJECT_FLAGS) & 32));
    m68k_write16(building+OBJECT_FLAGS2, 256);
    assert(unit_test_step(0x28b7a) == 0x28b8e);
    assert(unit_test_step(0x28b8e) == 0xa7d8);
    CPU.a[7] += 4;
    assert(unit_test_step(0x28b98) == 0x28c90);
    m68k_write32(0xffc260, self);
    assert(unit_test_step(0x28d26) == 0x28d2e);
    assert(unit_test_step(0x28d2e) == 0x1220c && m68k_read32(TOP) == self);

    CPU.a[3] = OFFERS;
    m68k_write16(OFFERS+4, 41);
    assert(unit_test_step(0x28baa) == 0x28c4e);
    m68k_write32(HOUSE_BASE+HOUSE_CREDITS, 41);
    assert(unit_test_step(0x28baa) == 0x28bbe);
    assert(unit_test_step(0x28bbe) == 0x28c4e);
    m68k_write8(OFFERS+3, 2);
    m68k_write32(0xffc058, 1);
    assert(unit_test_step(0x28bd6) == 0x28bec);
    assert(unit_test_step(0x28bec) == 0x28bf8 && m68k_read32(0xffc058) == 41);
    assert(unit_test_step(0x28bf8) == 0x11f34 && !m68k_read32(0xffc058));
    CPU.a[7] += 4;
    assert(unit_test_step(0x28c14) == 0x28c3e && !m68k_read32(HOUSE_BASE+HOUSE_CREDITS));
}

void catalog_tests(void) {
    market();
    port_panel();
    port_order(false);
    port_order(true);
    port_guards();
    modal();
    restrictions();
    navigate();
    panel(false);
    panel(true);
    detail();
    sprites();
}
