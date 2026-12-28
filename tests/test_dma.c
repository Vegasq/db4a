#include "unit_fixture.h"
#include "vdp.h"
#include "input.h"

enum { HEAD = 0xffe2aa, TAIL = 0xffe2ac, BASE = 0xffe02a, SRC = 0xff1000,
       LIMIT = 0x1188, MODE = 0xffe00c };

static void setup(bool display) {
    prepare();
    vdp_reset();
    m68k_write8(0xa01b21, 0);
    m68k_write16(MODE, display ? 0x8144 : 0x8104);
    m68k_write16(MODE + 2, 0x8f04);
    CPU.a[5] = 0xc00004;
    CPU.a[6] = 0xc00000;
}

static void enqueue(uint16_t kind, uint32_t source, uint16_t dest, uint16_t length) {
    CPU.d[0] = kind;
    CPU.d[1] = ((uint32_t)dest << 16) | length;
    CPU.a[0] = source;
    run(0x38e);
}

static void consume(void) {
    run(0x82e);
    assert(VDP.reg[1] == m68k_read8(MODE + 1) && vdp_autoinc() == 4);
    assert(CPU.imask == 3 && !m68k_read8(0xa01b20));
}

static void wrap_queue(void) {
    setup(false);
    m68k_write16(HEAD, 630);
    m68k_write16(TAIL, 630);
    m68k_write32(SRC, 0xff123456);
    enqueue(2, SRC + 1, 0xbffe, 2);
    enqueue(0x102, SRC, 4, 2);
    enqueue(0x202, SRC, 0, 1);
    enqueue(0x301, 0x55ee, 0x1300, 5);
    enqueue(0x401, 0x120, 0x1400, 5);
    for (unsigned i = 0; i < 5; ++i) VDP.vram[0x240 + i] = 30 + i;
    consume();
    assert(m68k_read16(HEAD) == 40 && m68k_read16(TAIL) == 40);
    assert(VDP.vram[0xbffe] == 0xff && VDP.vram[0xc001] == 0x56);
    assert(VDP.cram[2] == (0xff12 & 0xeee) && VDP.cram[3] == (0x3456 & 0xeee));
    assert(VDP.vsram[0] == 0x712 && VDP.dma_transfers == 5 && VDP.dma_words == 15);
    for (unsigned i = 0; i < 5; ++i) {
        assert(VDP.vram[0x1300 + i] == 0x55);
        /* The existing VDP model converts the copy source to a byte
         * address by doubling the value programmed in registers 21:22. */
        assert(VDP.vram[0x1400 + i] == 30 + i);
    }
    assert(VDP.vram_writes == 3);
    consume();
    assert(VDP.dma_transfers == 5);
}

static void split_transfers(void) {
    for (unsigned kind = 0; kind < 3; ++kind) {
        bool words = kind == 0, fill = kind == 1;
        unsigned command = words ? 2 : fill ? 0x301 : 0x401;
        unsigned source = words ? SRC : fill ? 0x5a55 : 0x410;
        for (unsigned full = 0; full <= 1; full++) {
            setup(true);
            unsigned first = LIMIT - (full ? 0 : 64);
            enqueue(2, SRC, 0x2000, first / 2);
            enqueue(command, source, 0x8000, 120);
            consume();
            assert(m68k_read16(HEAD) == 10 && m68k_read16(TAIL) == 20);
            unsigned bytes = LIMIT - first;
            assert(VDP.dma_transfers == (full ? 1 : 2));
            assert(m68k_read32(BASE + 12) == source + (fill ? 0 : bytes));
            assert(m68k_read16(BASE + 16) == 0x8000 + bytes);
            assert(m68k_read16(BASE + 18) == 120 - (words ? bytes / 2 : bytes));
            consume();
            assert(m68k_read16(HEAD) == 20 && VDP.dma_transfers == (full ? 2 : 3));
            assert(VDP.dma_words == first / 2 + 120);
        }
    }
}

static void sprite_and_scroll(void) {
    setup(true);
    m68k_write16(0xffe020, 0xda00);
    m68k_write16(0xffe026, 0x6400);
    m68k_write32(0xffe3b6, 0x01020304);
    m68k_write32(0xffe3ba, 0x56789abc);
    for (unsigned i = 0; i < 640; ++i) m68k_write8(0xffe428 + i, i + 5);
    run(0x6712);
    assert(VDP.dma_transfers == 1 && VDP.dma_words == 320);
    assert(VDP.vram_writes == 323 && VDP.vsram_writes == 2);
    for (unsigned i = 0; i < 640; ++i) assert(VDP.vram[0xda00 + i] == (uint8_t)(i + 5));
    for (unsigned i = 0; i < 4; ++i) assert(VDP.vram[0x6400 + i] == i + 1);
    assert(VDP.vsram[0] == 0x678 && VDP.vsram[1] == 0x2bc);
    for (unsigned which = 0; which < 3; ++which) {
        m68k_write32(0xffbf04, SRC);
        m68k_write32(0xffbf08, SRC + 256);
        m68k_write16(0xffbf0c, which ? 0x202 : 0);
        m68k_write8(0xffbf7e, 1);
        m68k_write16(0xffbf18, which == 2 ? 0xf3b0 : 0);
        m68k_write16(0xffbf60, which == 2 ? 0xf3c0 : 0);
        m68k_write8(0xfff3b7, 0xaa);
        m68k_write8(0xfff3c7, 0xbb);
        for (unsigned i = 0; i < 512; ++i) m68k_write8(SRC + i, 25 + which + i / 7);
        run(0x6712);
        assert(m68k_read16(0xffbf0c) == (which ? 0x303 : 0x101));
        assert(m68k_read32(0xffbf04) == SRC && m68k_read8(0xffbf7e));
        run(0x6712);
        assert(!m68k_read32(0xffbf04) && !m68k_read32(0xffbf08));
        assert(!m68k_read16(0xffbf0c) && !m68k_read8(0xffbf7e));
        assert(m68k_read8(0xfff3b7) == (which == 2 ? 0x2a : 0xaa));
        assert(m68k_read8(0xfff3c7) == (which == 2 ? 0x3b : 0xbb));
        assert(VDP.dma_transfers == 5 + 4 * which && VDP.reg[1] == 0x44);
        for (unsigned i = 0; i < 512; ++i) assert(VDP.vram[0xf780 + i] == m68k_read8(SRC + i));
    }
}

void vblank(uint32_t back) {
    m68k_t before = CPU;
    uint16_t sr = get_sr();
    uint32_t pc = m68k_interrupt(back, 6);
    assert(pc == 0x17f4);
    for (unsigned i = 0; pc != back; ++i) {
        assert(i < 100000);
        pc = unit_test_step(pc);
    }
    for (int i = 0; i < 8; ++i) {
        assert(CPU.a[i] == before.a[i]);
        assert(CPU.d[i] == before.d[i]);
    }
    assert(sr == get_sr() && CPU.cycles > before.cycles);
}

static void frame_events(void) {
    setup(false);
    CPU.a[7] = SP;
    m68k_write32(0xffe002, 0x6712);
    m68k_write16(0xffe006, 0xffff);
    m68k_write32(0xffe01a, 0xffffffff);
    m68k_write8(0xffe426, 2);
    m68k_write8(0xa00036, 0);
    m68k_write32(0xfff800, 0x0313143d);
    vblank(0x1864);
    assert(VDP.dma_transfers == 1);
    assert(!m68k_read16(0xffe006) && !m68k_read32(0xffe01a));
    assert(m68k_read8(0xffe426) == 1 && !m68k_read32(0xfff800));
    assert(m68k_read8(0xa00036) == 3 && m68k_read8(0xa01b42) == 20);
    m68k_write32(0xffe002, 0);
    m68k_write32(0xfff800, 0x043c1414);
    vblank(0x123456);
    assert(m68k_read8(0xa00036) == 6 && m68k_read8(0xa01b45) == 60);
    assert(!m68k_read8(0xffe426));
    m68k_write32(0xfff800, 0x81141414);
    vblank(0x123456);
    assert(m68k_read8(0xa00036) == 6 && !m68k_read32(0xfff800));
    assert(m68k_read16(0xffe006) == 2 && m68k_read32(0xffe01a) == 2);
}

static void controller_strobe(void) {
    setup(false);
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    m68k_write8(0xffe41e, 255);
    unsigned long reads = pad_reads, writes = pad_data_writes;
    pad_set(PAD_A, 1);
    pad_set(PAD_UP, 1);
    pad_set(PAD_B, 1);
    CPU.d[2] = 0;
    assert(run(0xec0) == 0x51 && CPU.z);
    assert(pad_reads == reads + 4 && pad_data_writes == writes + 4);
    assert(m68k_read32(0xffe41a) == 0x51510000 && CPU.imask == 3);
    CPU.d[2] = 0x80000000;
    assert(!run(0xec0) && CPU.n);
    assert(m68k_read16(0xffe41a) == 0x51);
    pad_set(PAD_UP, 0);
    pad_set(PAD_B, 0);
    pad_set(PAD_A, 0);
    pad_set(PAD_START, 1);
    pad_set(PAD_C, 1);
    assert(run(0xec0) == 0xa0 && m68k_read16(0xffe41a) == 0xa0a0);
    pad_set(PAD_START, 0);
    pad_set(PAD_C, 0);
    m68k_write8(0xffe41f, 1);
    assert(!run(0xec0) && m68k_read16(0xffe41a) == 0xa0a0);
    m68k_write32(0xffe422, 0x47d2);
    m68k_write16(0xfffffe, 0x1234);
    assert(run(0xec0) == 0x1234 && m68k_read32(0xffe41a) == 0x1234);
}

static void menu_handlers(void) {
    setup(true);
    m68k_write32(0xffe428, 0x11223344);
    m68k_write16(0xffe020, 0xc000);
    run(0x13144);
    assert(VDP.dma_transfers == 1 && VDP.vram[0xc000] == 0x11);
    assert(VDP.vram[0xc003] == 0x44 && VDP.vram_writes == 321);
    m68k_write32(0xffd30c, 0xffff0002);
    run(0xb540);
    assert(m68k_read32(0xffd306) == 0xffff0002 && m68k_read32(0xffc598) == 1);
    assert(VDP.dma_transfers == 2);

    CPU.d[2] = 0;
    CPU.d[0] = 0x1234c000;
    CPU.d[1] = 0x40000000;
    assert(run(0xf78) == 0x12340000 && CPU.z && !CPU.n);
    assert(VDP.addr == 0xc000);
    m68k_write16(0xffe026, 0xe000);
    words(0x17ba0, 0xffff, 0);
    assert(VDP.vram[0xe000] == 7 && VDP.vram[0xe001] == 255);
    words(0x17bd6, -720, 0);
    assert(m68k_read32(0xffe002) == 0x17c32 && m68k_read32(0xffd704) == 0x8000);
    CPU.a[7] = SP;
    vblank(BACK);
    assert(VDP.vram[0xe002] == 7 && VDP.vram[0xe003] == 255);
    assert(m68k_read32(0xffd704) == 0x8800);
    m68k_write32(0xffd6fc, 0xfebf0000);
    m68k_write32(0xffd704, 0x30000);
    vblank(BACK);
    assert(m68k_read32(0xffd6fc) == 0xfffcffff);
    m68k_write8(0xffd70b, 0);
    m68k_write32(0xffd6fc, 0xfebf0000);
    vblank(BACK);
    assert(!m68k_read8(0xffd70a) && m68k_read32(0xffd704) == 0x58000);
    for (unsigned i = 0; i < 360; ++i) vblank(BACK);
    assert(m68k_read32(0xffd6fc) == 0xfd300000 && m68k_read32(0xffd704) == 0x8000);
    run(0x17c22);
    assert(!m68k_read32(0xffe002));
}

static void palette_and_objects(void) {
    enum { TABLE = 0xffa62c, OBJ = 0xffa500, PALETTE = 0xffb3b6, TIMER = 0xffb3b0 };
    setup(true);
    m68k_write32(0xfff3b6, 0x00100020);
    m68k_write16(TABLE, 0xabcd);
    m68k_write8(OBJ + 24, 6);
    m68k_write32(OBJ + 16, 0x10000);
    m68k_write32(OBJ + 20, 0x20000);
    m68k_write16(OBJ + 26, 0xc010);
    m68k_write32(OBJ + 28, INFO);
    m68k_write32(OBJ + 32, INFO);
    m68k_write16(INFO + 4, 1);
    m68k_write32(INFO + 6, 0x00080010);
    m68k_write16(INFO + 10, 2);
    m68k_write8(OBJ + 36 + 24, 2);
    m68k_write32(OBJ + 36 + 8, 224 << 16);
    m68k_write8(OBJ + 72 + 24, 3);
    run(0x24724);
    assert(VDP.vram[0xc000] == 0xab && VDP.vram[0xc001] == 0xcd);
    assert(VDP.dma_transfers == 1 && VDP.cram_writes == 4);
    assert(m68k_read16(TIMER) == 7 && m68k_read16(TIMER + 2) == 2);
    assert(m68k_read16(TABLE) == 0xa0 && m68k_read16(TABLE + 6) == 0x90);
    assert(m68k_read32(OBJ + 8) == 0x30000 && !m68k_read8(OBJ + 36 + 24));
    assert(m68k_read32(TABLE + 8) == 0x00830102 && m68k_read16(TABLE + 12) == 16);
    assert(m68k_read32(TABLE + 16) == 0x00930203);
    assert(m68k_read32(TABLE + 24) == 0x00830104 && m68k_read16(TABLE + 28) == 0xc03b);
    assert(!m68k_read32(TABLE + 40));
    m68k_write16(TIMER + 4, 1);
    run(0x24724);
    assert(m68k_read16(TIMER) == 6 && m68k_read32(OBJ + 8) == 0x30000);
    assert(VDP.vram[0xc001] == 0xa0 && VDP.dma_transfers == 2);
    setup(true);
    m68k_write16(TIMER, 2);
    m68k_write16(0xfff3be, 0xffad);
    m68k_write16(0xfff3c0, 0xfbbc);
    m68k_write32(PALETTE, 0xfffe0022);
    run(0x24812);
    assert(!VDP.dma_transfers && VDP.vsram[0] == 0x3bc);
    assert(VDP.vram[0xa800] == 0xff && VDP.vram[0xa801] == 0xad);
    run(0x24812);
    assert(VDP.dma_transfers == 1 && VDP.dma_words == 64 && VDP.reg[1] == 0x64);
    assert(m68k_read32(PALETTE) == 0x0ccc0000 && VDP.cram[0] == 0xccc && !VDP.cram[1]);
}

void dma_tests(void) {
    palette_and_objects();
    controller_strobe();
    menu_handlers();
    frame_events();
    wrap_queue();
    split_transfers();
    sprite_and_scroll();
}
