#include "unit_fixture.h"
#include "vdp.h"

enum { MAP = 0xff0000, ZOOM = 0xff7380, SOURCE = 0xffc000, TOP = 0xfffff0 };

static void setup(void) {
    prepare();
    vdp_reset();
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write8(0xffe2b2, 255);
}

static void composition(void) {
    for (unsigned attr = 0; attr < 4; ++attr) {
        setup();
        CPU.d[0] = 32;
        CPU.d[1] = 56;
        CPU.d[2] = attr << 16 | 5; /* 2 x 2 */
        CPU.d[3] = 1;
        CPU.a[2] = SOURCE;
        uint32_t dest = MAP + 0x440 + (attr >= 2 ? 0x39c0 : 0);
        m68k_write32(dest, 0x55555555);
        m68k_write32(SOURCE + 32, 0x10203040);
        m68k_write32(SOURCE + 64, 0x11111111);
        m68k_write32(SOURCE + 96, 0x44444444);
        run_frame_stack(0x2427e, TOP);
        assert(m68k_read32(dest) == (attr & 1 ? 0x95a5b5c5 : 0x15253545));
        assert(m68k_read32(dest + 0x420) == (attr & 1 ? 0x99999999 : 0x11111111));
        assert(m68k_read32(dest + 32) == (attr & 1 ? 0xcccccccc : 0x44444444));
        assert(CPU.d[2] == (attr << 16 | 5) && CPU.a[0] == MAP);
    }
}

static void zoom(void) {
    setup();
    CPU.d[0] = 24;
    CPU.d[1] = 48;
    CPU.d[2] = CPU.d[3] = 0;
    CPU.a[0] = ZOOM;
    CPU.a[2] = SOURCE;
    m68k_write32(SOURCE, 0x12345678);
    m68k_write32(SOURCE + 4, 0x10030007);
    m68k_write32(ZOOM + 112, 0x05050505);
    run_frame_stack(0x2435a, TOP);
    assert(m68k_read32(ZOOM) == 0x01020304 && m68k_read32(ZOOM + 4) == 0x05060708);
    assert(m68k_read32(ZOOM + 112) == 0x01050503);
    for (int i = 0; i < 16; ++i) m68k_write8(ZOOM + i, i);
    CPU.a[1] = MAP;
    CPU.d[2] = 0x8000;
    CPU.d[3] = 2;
    CPU.d[4] = 2;
    run_frame_stack(0x24aee, TOP);
    /* A short step after the fifth nibble delays the next carry. */
    assert(m68k_read32(MAP) == 0x00112223);
    assert(m68k_read32(MAP + 32) == 0x34455566);
    assert(CPU.a[1] == MAP + 2*0x420);
    CPU.d[0] = 24;
    CPU.d[1] = 48;
    CPU.a[1] = 0x962d4;
    CPU.a[2] = 0x986de;
    CPU.a[3] = 0x95cf8;
    m68k_write16(0xfff3b2, 0x200);
    run_frame_stack(0x24a72, TOP);
}

static void display(void) {
    setup();
    run_frame_stack(0x24426, TOP);
    assert(VDP.reg[5] == 0x60 && VDP.reg[13] == 0x2a);
    assert(VDP.vsram[0] == 24 && VDP.vsram[1] == 24);
    CPU.a[1] = 0x96150;
    CPU.a[2] = 0x9631c;
    CPU.a[3] = 0x95cf8;
    CPU.d[6] = 0x155;
    run_frame_stack(0x23f5c, TOP);
    run_frame_stack(0x23fa0, TOP);
    assert(VDP.vram[0xc48c] == 0x80 && VDP.vram[0xc48d] == 1);
    assert(VDP.vram[0xe48c] == 0xa1 && VDP.vram[0xe48d] == 0xcf);
    assert(VDP.vram[0xc48d + 128] == 34);
    for (int i = 0; i < 64; ++i) VDP.cram[i] = (i * 2) & 0xeee;
    uint16_t sr = get_sr();
    run_frame_stack(0x24916, TOP);
    for (int i = 0; i < 64; ++i) assert(m68k_read16(0xffb3b6 + i*2) == VDP.cram[i]);
    assert(m68k_read16(0xffb3b0) == 40 && get_sr() == sr);
    run_frame_stack(0x24484, TOP);
    assert(VDP.reg[5] == 0x78 && VDP.reg[13] == 0x3d);
}

static void moving_pieces(void) {
    setup();
    m68k_write16(0xffc274, 1);
    CPU.a[3] = 0x95d0c;
    CPU.d[0] = 7;
    assert(run_frame_stack(0x244c8, TOP) == 0 && CPU.a[0] == 0xffa548);
    assert(m68k_read16(0xffe03c) == 0x600);
    CPU.d[0] = 7;
    assert((uint8_t)run_frame_stack(0x244c8, TOP) == 255);

    setup();
    m68k_write16(0xffc274, 1);
    CPU.a[6] = TOP;
    m68k_write16(TOP + 4, 3);
    m68k_write16(0xfff3ba, 4);
    m68k_write16(0xfff3b2, 0x3ff);
    m68k_write32(0xffe002, 0x24724);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned waits = 0, removed = 0;
    uint32_t pc = 0x249f0;
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 650000);
        uint32_t next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        if (pc == 0x24a40 && next == 0x24a22) {
            ++waits;
            vblank(next);
        }
        if (pc == 0x24a66) ++removed;
        pc = next;
    }
    assert(waits && removed == 9 && CPU.a[7] == TOP + 4);
    assert(m68k_read16(0xfff3b2) == (1 << (9 - 4)));
    assert(m68k_read16(0xffe2aa) == m68k_read16(0xffe2ac));
}

static void animated_zoom(void) {
    setup();
    m68k_write16(0xfff3ba, 7);
    m68k_write32(0xffe002, 0x24812);
    run_frame_stack(0x256aa, TOP);
    assert(m68k_read16(0xffb3b2) == 1 && CPU.a[4] == 0x24b8a + 7*252 + 17*12);
    assert(VDP.vram[0xe48c] == 0x80 && VDP.vram[0xe48d] == 1);
}

/* $256AA consumes only the first 17 samples per territory. Also run
 * the four extra table records through $24AEE in isolation. Sample a
 * nonuniform field so repeated and skipped pixels are distinguishable. */
void zoom_snapshots(void) {
    for (unsigned region = 0; region < 10; ++region) {
        setup();
        unsigned base = 0x24b8a + 252*region;
        for (unsigned i = 0; i < 112*112; ++i)
            m68k_write8(ZOOM+i, (i*7+(i/112)*3+(i>>4)) & 15);
        for (unsigned n = 0; n < 21; ++n) {
            unsigned p = base + n*12;
            unsigned cols = m68k_read16(p+8), rows = m68k_read16(p+10);
            assert(cols && cols <= 33 && rows && rows <= 14);
            CPU.d[2] = m68k_read32(p+4);
            CPU.d[3] = rows;
            CPU.d[4] = cols;
            CPU.a[1] = MAP;
            run_frame_stack(0x24aee, TOP);
            assert(CPU.a[1] == MAP + rows*0x420);
            for (unsigned row = 0; row < rows; ++row)
                for (unsigned i = 0; i < cols*32; ++i)
                    assert(putchar(m68k_read8(MAP + row*0x420 + i)) != EOF);
        }
        setup();
        m68k_write16(0xfff3ba, region);
        m68k_write32(0xffe002, 0x24812);
        m68k_write32(0xfff3be, 0x01000100);
        run_frame_stack(0x256aa, TOP);
        assert(CPU.a[4] == base + 17*12);
        for (unsigned i = 0; i < 4; ++i)
            assert(putchar(m68k_read8(0xfff3be + i)) != EOF);
    }
}

static void enter_map(unsigned house, unsigned stage) {
    setup();
    m68k_write16(PLAYER_HOUSE, house);
    m68k_write16(TOP + 4, stage);
    m68k_write16(0xffe41e, 0xaacd);
    uint32_t record = m68k_read32(0x96048 + 4*house) + stage*8;
    m68k_write32(0xfff3b6, m68k_read32(record));
    m68k_write16(0xfff3ba, m68k_read16(record + 6));
    m68k_write32(0xffe002, 0x24724);
    m68k_write8(0xa00036, 0);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    uint32_t pc = 0x26108;
    unsigned palettes = 0, finishes = 0;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 900000);
        if (pc == 0x26316) ++palettes;
        if (pc == 0x2616c) ++finishes;
        uint32_t next = unit_test_step(pc);
        if ((next == pc && (pc == 0xfda || pc == 0xfee)) ||
            (pc == 0x24a40 && next == 0x24a22)) vblank(next);
        pc = next;
    }
    assert(palettes == (stage > 0 && stage < 8) && finishes == (stage == 8));
    assert(CPU.a[7] == TOP + 4 && !m68k_read32(0xffe002));
    assert(m68k_read16(0xffe41e) == 0xaacd && m68k_read16(0xffe010) == 1);
    assert(VDP.reg[5] == 0x78 && VDP.reg[13] == 0x3d);
}

void territory_draw_tests(void) {
    composition();
    zoom();
    display();
    moving_pieces();
    animated_zoom();
    enter_map(0, 1);
    enter_map(2, 8);
}
