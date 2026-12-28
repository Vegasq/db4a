#include "unit_fixture.h"
#include <string.h>

static void number(unsigned value, unsigned flags, const char *expected) {
    m68k_write32(SP + 4, value);
    m68k_write32(SP + 8, CTX);
    m68k_write32(SP + 12, INFO);
    m68k_write32(SP + 16, flags);
    unsigned count = run(0x49978), p = m68k_read32(CTX);
    assert(count == strlen(expected) && p == (value ? INFO + 21 - count : INFO));
    for (unsigned i = 0; i <= count; ++i) assert(m68k_read8(p + i) == (uint8_t)expected[i]);
}

static void strings(void) {
    m68k_write32(CTX, 0x41424300);
    m68k_write32(SP + 4, CTX);
    assert(run(0x49a40) == 3);
    m68k_write32(SP + 4, INFO);
    m68k_write32(SP + 8, CTX);
    m68k_write32(SP + 12, 2);
    m68k_write32(INFO, 0xffffffff);
    run(0x49a58);
    assert(CPU.a[0] == INFO && m68k_read32(INFO) == 0x4142ffff);
    m68k_write32(SP + 12, 7);
    m68k_write32(INFO+4, 0xffffffff);
    run(0x49a58);
    assert(CPU.a[0] == INFO && m68k_read32(INFO+4) == 255);
    assert(!run(0x49af0));
    m68k_write8(INFO+1, 0);
    assert(run(0x49af0) == (uint32_t)-66);
    run(0x49acc);
    assert(CPU.a[0] == INFO && m68k_read32(INFO) == 0x41414243 && !m68k_read8(INFO+4));
    m68k_write8(CTX, 0x80);
    m68k_write8(INFO, 0);
    assert(run(0x49af0) == (uint32_t)-128);
}

static void stream(void) {
    m68k_write32(SP + 4, CTX);
    m68k_write32(SP + 8, INFO);
    m68k_write32(CTX, 0x415aff00);
    m68k_write32(INFO, INFO+16);
    m68k_write32(INFO+16, 0xff);
    m68k_write32(INFO+8, 3);
    assert(run(0x49c70) == UINT32_MAX);
    assert(m68k_read32(INFO) == INFO+19 && m68k_read32(INFO+16) == 0x415affff);
    m68k_write16(CTX, 0x0a00);
    m68k_write16(0xffc050, 7);
    assert(!run(0x49c70));
    assert(!m68k_read16(0xffc050) && !m68k_read32(INFO+8));
    assert(m68k_read32(INFO) == INFO+19);
    run(0x47f0);
    assert(unit_test_step(0x4a00) == 0x200);
}

void format_io_tests(void) {
    prepare();
    number(0, 0x2000, "");
    number(0x80000000u, 0x2000, "-2147483648");
    number(123456789, 0x2000, "123456789");
    number(UINT32_MAX, 0x1000, "4294967295");
    number(077743, 0x800, "77743");
    number(0xffa089, 0x200, "FFA089");
    number(0xffa089, 0, "ffa089");
    strings();
    stream();
}
