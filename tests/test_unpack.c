#include "unit_fixture.h"
#include "vdp.h"

enum { STREAM = 0xff5000, OUT = 0xff4000, LIST = 0xff6000,
       HEAD = 0xffe2aa, TAIL = 0xffe2ac, QUEUE = 0xffe02a };

static void packed(const uint8_t *source, unsigned size) {
    prepare();
    for (unsigned i = 0; i < size; i++) m68k_write8(STREAM + i, source[i]);
    CPU.a[0] = STREAM;
    CPU.a[1] = OUT;
    CPU.d[0] = 0xfabc0001;
    CPU.d[3] = 0x87650005;
}

static void streams(void) {
    static const uint8_t commands[] = {
        0x83, 'a', 'b', 'c', 0x30, 3, 0xc0, 1, 0, 0xff, 7, 0, 9, 0,
        0xfe, 2, 1, '!', 0x80
    };
    const char expected[] = "abcabcabcbcabcabcab";
    packed(commands, sizeof commands);
    m68k_write8(OUT + 19 + 258, 123);
    assert(run(0xc32) == 0xfffc);
    assert(CPU.d[3] == 0x87650005 && CPU.a[0] == STREAM && CPU.a[1] == OUT);
    assert(m68k_read8(SP - 22) == 1);
    for (unsigned i = 0; i < 19; i++) assert(m68k_read8(OUT + i) == expected[i]);
    for (unsigned i = 0; i < 258; i++) assert(m68k_read8(OUT + 19 + i) == '!');
    assert(m68k_read8(OUT + 19 + 258) == 123);

    static const uint8_t high_offsets[] = {
        0x7f, 0xff, 0xc1, 0x12, 0x81, 0xff, 4, 0, 0x16, 0x81, 0x80
    };
    packed(high_offsets, sizeof high_offsets);
    for (unsigned i = 0; i < 10; i++) m68k_write8(OUT - 4095 + i, 20 + i);
    for (unsigned i = 0; i < 8; i++) m68k_write8(OUT + 0x8112 + i, 40 + i);
    run(0xc32);
    for (unsigned i = 0; i < 10; i++) assert(m68k_read8(OUT + i) == 20 + i);
    for (unsigned i = 0; i < 8; i++) assert(m68k_read8(OUT + 10 + i) == 40 + i);
    assert(m68k_read8(SP - 22) == 0x81);

    /* Zero repeat count wraps DBRA. Stop after the first two writes. */
    static const uint8_t wrap[] = { 0xfe, 0, 0, 23, 0x80 };
    packed(wrap, sizeof wrap);
    CPU.a[7] = SP;
    uint32_t pc = 0xc32;
    while (pc != 0xcc0) pc = unit_test_step(pc);
    assert(CPU.d[1] == 0xffff);
    assert(unit_test_step(pc) == pc && unit_test_step(pc) == pc);
    assert(m68k_read16(OUT) == 0x1717 && CPU.d[1] == 0xfffd);
}

static void descriptor(uint32_t source, uint32_t dest_words) {
    assert(m68k_read16(QUEUE) == 2 && m68k_read32(QUEUE + 2) == source);
    assert(m68k_read32(QUEUE + 6) == dest_words);
}

/* Trigger the real interrupt when the producer waits. Inspect the queue
 * before the interrupt and VRAM after it returns. */
static void upload(uint32_t pc, bool list) {
    vdp_reset();
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8144);
    m68k_write16(0xffe00e, 0x8f02);
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    unsigned waits = 0;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 1000);
        if (pc == 0xfee) {
            uint16_t tail = m68k_read16(TAIL);
            assert(tail == (list || waits ? 10 : 0));
            if (list && !waits) descriptor(0x10000, 0xffe00010);
            if (waits) descriptor(0xff0000, list ? 0x00000020 : 0x80100020);
            vblank(pc);
            assert(m68k_read16(HEAD) == tail);
            waits++;
        }
        pc = unit_test_step(pc);
    }
    assert(waits == 2 && CPU.a[7] == SP + 4);
    assert(m68k_read16(HEAD) == 0);
    assert(m68k_read16(TAIL) == (list ? 10 : 0));
    if (list) descriptor(0x20000, 0x00400030);
    for (unsigned i = 0; i < 64; i++) {
        assert(m68k_read8(0xff0000 + i) == 0xa5);
        assert(VDP.vram[(list ? 0 : 0x8010) + i] == 0xa5);
    }
    if (list)
        for (unsigned i = 0; i < 32; i++) assert(VDP.vram[0xffe0 + i] == m68k_read8(0x10000 + i));
}

void unpack_tests(void) {
    streams();
    static const uint8_t fill[] = { 0xfe, 64, 0, 0xa5, 0x80 };
    packed(fill, sizeof fill);
    m68k_write16(LIST, 1);
    m68k_write32(LIST + 2, 0x10000);
    m68k_write16(LIST + 6, 0x8002);
    m68k_write32(LIST + 8, STREAM);
    m68k_write16(LIST + 12, 3);
    m68k_write32(LIST + 14, 0x20000);
    CPU.a[0] = LIST;
    CPU.a[1] = 0xffe0;
    upload(0xcd8, true);
    packed(fill, sizeof fill);
    CPU.a[1] = 0x8010;
    CPU.d[0] = 65;
    upload(0xd20, false);
}
