#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum { TOP = 0xffffc0, PLANE = 0xffe022, X = 0xffdbf0, Y = X+2, DY = X+8, DX = X+10, ROW = X+12 };

static void setup(void) {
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
    m68k_write16(0xffe01e, 0x6000);
    m68k_write32(PLANE, 0xe000c000);
    m68k_write8(0xffe2b2, 255);
}

static void list(void) {
    for (int game = 0; game < 2; ++game) {
        setup();
        run_frame_stack(0x21b90, TOP);
        unsigned last = game ? 7 : 5;
        for (unsigned row = 0; row <= last; ++row) {
            assert((uint16_t)words(0x21c16, 0, game) == row);
            assert(m68k_read16(Y) == 36 + 16*row + 16*(row >= 5));
            assert((int16_t)words(0x21c16, 'D', game) == -1);
            unsigned frames = 0;
            while (m68k_read16(DY)) {
                assert((int16_t)words(0x21c16, 'A', game) == -1);
                run_frame_stack(0x21d06, TOP);
                ++frames;
            }
            assert(frames == (row == last ? 0u : row == 4 ? 8u : 4u));
        }
        words(0x21c16, 'U', game);
        assert(m68k_read16(ROW) == last);
        words(0x21c16, 'U', game);
        assert((int16_t)m68k_read16(DY) == (game ? -16 : -32));
        while (m68k_read16(DY)) run_frame_stack(0x21d06, TOP);
        assert(m68k_read16(ROW) == last - 1);
    }
}

static void keyboard(void) {
    setup();
    run_frame_stack(0x21d40, TOP);
    const char *keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ<>!";
    for (unsigned i = 0; keys[i]; ++i) {
        run_frame_stack(0x21eb4, TOP);
        assert(run(0x21f7e) == (unsigned)keys[i]);
        assert(words(0x21db4, 'R', 0) == UINT32_MAX);
    }
    run_frame_stack(0x21eb4, TOP);
    assert(run(0x21f7e) == 'A');
    assert(!words(0x21db4, 'U', 0));
    for (const char *p = "DULUL"; *p; ++p) {
        assert(words(0x21db4, *p, 0) == UINT32_MAX);
        run_frame_stack(0x21eb4, TOP);
    }
    run(0x21fe4);
    assert(!words(0x21db4, 'D', 0) && !words(0x21db4, '?', 0));
    m68k_write16(DX, 4);
    assert(!run(0x21f7e));
}

static void confirm(bool yes) {
    setup();
    run_frame_stack(0x21b90, TOP);
    m68k_write16(ROW, 5);
    m68k_write16(0xffe2b4, 0xeee);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned polls = 0;
    for (unsigned pc = 0x21a58, i = 0; pc != BACK; ++i) {
        assert(i < 500000);
        if (pc == 0x21adc) {
            assert(++polls <= 100);
            pad_set(PAD_RIGHT, polls == 3 || polls == 23);
            pad_set(PAD_LEFT, yes && polls == 30);
            pad_set(yes ? PAD_C : PAD_B, polls == 91);
        }
        unsigned next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(CPU.a[7] == TOP + 4 && (uint16_t)CPU.d[0] == yes && polls == 91);
    if (!yes) assert(m68k_read16(X) == 12 && m68k_read16(Y) == 132);
    assert(!m68k_read16(0xffdcb0));
}

static void cycle(void) {
    setup();
    for (unsigned i = 0; i < 16; ++i) VDP.cram[16+i] = (i*2)&14;
    m68k_write16(SP + 8, 6);
    words(0x2208a, 1, 2);
    assert(VDP.cram[17] == 2 && VDP.cram[22] == 4 && VDP.cram[23] == 14);
    for (unsigned i = 2; i < 6; ++i) assert(VDP.cram[16+i] == i*2+2);
    m68k_write16(0xffbf18, 0xd100);
    m68k_write16(0xffbf60, 0xd140);
    run(0x21bfc);
    assert(!m68k_read32(0xffbf62));
}

static void directory(void) {
    setup();
    for (unsigned i = 0; i < 29; ++i) {
        uint32_t entry = 0x8811c + 8*i;
        m68k_write32(TOP + 4, m68k_read32(entry));
        uint16_t accepted = run_frame_stack(0x218fe, TOP);
        if (i < 24) {
            assert(accepted && m68k_read16(PLAYER_HOUSE) == i%3);
            assert(m68k_read16(0xffc04c) == 2 + i/3 && m68k_read16(0xffc050) == 1 + i/3);
        } else assert(accepted == (i == 24));
    }
    assert(!m68k_read32(0x88204));
    m68k_write32(TOP + 4, 0);
    assert(!(uint16_t)run_frame_stack(0x218fe, TOP));
}

static void key_at(unsigned key) {
    m68k_write16(X, 84 + (key%10)*16);
    m68k_write16(Y, 52 + (key/10)*16);
}

/* Enter the first directory entry using the controller only. On
 * the cancellation run, also visit both edit arrows and OK at the
 * field boundaries, with the key position set by the fixture. */
static void editor(bool accept) {
    setup();
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned polls = 0, index = 0;
    bool release = false;
    static const unsigned edits[] = {26,27,1,2,26,26,27,27,0,0,0,0,0,0,0,0,3,28,28,28};
    for (unsigned pc = 0x215bc, i = 0; pc != BACK; ++i) {
        assert(i < 900000);
        if (pc == 0x21656) {
            int key = -1;
            assert(++polls < 700);
            if (release) release = false;
            else if (accept) {
                unsigned target = index == 10 ? 28 : m68k_read8(m68k_read32(0x8811c) + index) - 'A';
                assert(index <= 10 && target < 29);
                unsigned col = (m68k_read16(X) - 84) / 16;
                unsigned row = (m68k_read16(Y) - 52) / 16;
                if (row < target/10) key = PAD_DOWN;
                else if (row > target/10) key = PAD_UP;
                else if (col < target%10) key = PAD_RIGHT;
                else if (col > target%10) key = PAD_LEFT;
                else { key = PAD_A; ++index; }
                release = true;
            } else if (polls < 40) key = PAD_RIGHT;
            else if (polls < 100) key = -1;
            else if (index < sizeof edits / sizeof *edits) {
                key_at(edits[index++]);
                key = PAD_A;
                release = true;
            } else key = PAD_START;
            for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, bit == key);
        }
        unsigned next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert((uint16_t)CPU.d[0] == accept && CPU.a[7] == TOP+4);
    if (accept) assert(index == 11 && m68k_read16(0xffc04c) == 2);
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, 0);
}

static void feedback(void) {
    setup();
    /* The random picker is bounded to [0,1]. Exercise both sounds
     * and the default branch with an out-of-range return. */
    for (unsigned choice = 0; choice < 3; ++choice) {
        for (int good = 0; good <= 1; ++good) {
            CPU.a[7] = TOP-2;
            CPU.d[0] = choice;
            unsigned pc = good ? 0x218a2 : 0x216e2;
            while (pc != (good ? 0x218beu : 0x21836u)) pc = unit_test_step(pc);
            assert(CPU.a[7] == TOP);
        }
    }
}

static void button(int key) {
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, bit == key);
}

/* Keep polling the actual controller through both list sizes,
 * audio preview wraparound, and Yes in both confirmation dialogs. */
static void menu(bool game, unsigned exit_code, bool on) {
    setup();
    init_sprites();
    run(0x9c2a);
    run(0x9bda);
    if (game) run(0x4e6e);
    m68k_write8(0xffdc50, on);
    m68k_write8(0xffdc51, on);
    m68k_write8(0xffbf7c, on);
    m68k_write16(TOP + 4, game);
    m68k_write32(TOP, BACK);
    CPU.a[7] = TOP;
    /* L/R are ignored on the last three rows. A/B/C accept them. */
    const char *keys = exit_code == 1 ? "UULB" : exit_code == 2 ? "ULC" :
                       exit_code == 3 ? "ULA" : game && !on ? "ADBDADAUUUAADDDAS" :
                       "LRDBCDLRDLLRRADLLRRAUUUUADDDAS";
    bool release = false;
    unsigned polls = 0;
    for (unsigned pc = 0x20da2, i = 0; pc != BACK; ++i) {
        assert(i < 1500000);
        if (pc == 0x20f1a || pc == 0x21adc) {
            assert(++polls < 600);
            int key = -1;
            if (release) release = false;
            else if (pc == 0x21adc) key = PAD_A;
            else if (!m68k_read16(DY)) {
                const char *buttons = "UDLRABCS";
                assert(*keys);
                if (*keys != ' ') {
                    for (int k = 0; k < PAD_COUNT; ++k) if (*keys == buttons[k]) key = k;
                    assert(key != -1);
                }
                ++keys;
                release = true;
            }
            button(key);
        }
        unsigned next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(!*keys && CPU.a[7] == TOP + 4 && CPU.d[0] == exit_code);
    assert(!m68k_read16(0xffbf2a) && !m68k_read8(0xffbf7f));
    button(-1);
}

static void rows(void) {
    setup();
    unsigned targets[] = {0x20f92,0x2103a,0x210ca,0x2117e,0x212ac,0x213c8,0x21408,0x2144e};
    for (unsigned row = 0; row < 8; ++row) {
        for (const char *p = " ABCGLRS"; *p; ++p) {
            CPU.d[0] = row;
            CPU.d[3] = *p;
            uint32_t pc = unit_test_step(0x20f78);
            assert(pc == targets[row]);
            for (int k = 0; k < 8 && pc != 0x21492; ++k) {
                if (pc == 0x20fc4 || pc == 0x2106c || pc == 0x210fc ||
                    pc == 0x21266 || pc == 0x21394 || pc == 0x213e0 ||
                    pc == 0x2141e || pc == 0x21464 || pc == 0x211b6 ||
                    pc == 0x21212 || pc == 0x212e4 || pc == 0x21340) break;
                pc = unit_test_step(pc);
            }
            bool accepted = (*p >= 'A' && *p <= 'C') || (row < 5 && (*p == 'L' || *p == 'R'));
            assert((pc != 0x21492) == accepted);
        }
    }
    CPU.a[7] = TOP;
    m68k_write32(0xffc260, self);
    assert(unit_test_step(0x21520) == 0x21528);
    assert(unit_test_step(0x21528) == 0x1220c && m68k_read32(TOP) == self);
}

void options_tests(void) {
    list();
    keyboard();
    confirm(true);
    confirm(false);
    cycle();
    directory();
    feedback();
    editor(true);
    editor(false);
    rows();
    menu(false, 0, true);
    menu(false, 3, false);
    menu(true, 0, false);
    menu(true, 1, true);
    menu(true, 2, true);
}
