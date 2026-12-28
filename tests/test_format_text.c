#include "unit_fixture.h"
#include <string.h>

enum { FORMAT = 0xff6800, DATA = 0xff6900, ARGUMENTS = 0xff6a00 };

static void put(uint32_t addr, const char *s) {
    do { m68k_write8(addr++, *s); } while (*s++);
}

static void check(uint32_t addr, const char *s) {
    do { assert(m68k_read8(addr++) == (uint8_t)*s); } while (*s++);
}

static void format(const char *fmt, const char *expected, uint32_t a, uint32_t b, uint32_t c) {
    put(FORMAT, fmt);
    m68k_write32(SP + 4, INFO);
    m68k_write32(SP + 8, FORMAT);
    m68k_write32(SP + 12, a);
    m68k_write32(SP + 16, b);
    m68k_write32(SP + 20, c);
    unsigned length = strlen(expected);
    m68k_write16(INFO + length, 0xffff);
    uint32_t n = run(0x491c2);
    if (n != length) fprintf(stderr, "format %s got %u, expected %u\n", fmt, n, length);
    assert(n == length);
    check(INFO, expected);
    assert(m68k_read8(INFO + length + 1) == 255);
}

static void output(void) {
    prepare();
    put(DATA, "sand");
    format("", "", 0, 0, 0);
    format("%d + %i = %+d", "-3 + 10 = +7", -3, 10, 7);
    format("% hd %hu/%ld", " 3 65535/-2", 0x10003, -1, -2);
    format("%+08ld %-05u %lu", "-0000123 34000 4294967295", -123, 34, -1);
    format("%#o %#.5o %o", "037 00037 37", 31, 31, 31);
    format("%#X %#x %x", "0XA3 0x2f 8", 163, 47, 8);
    format("%#.0x %.0d %u", "  0", 0, 0, 0);
    format("%p %p", "0x00001abc 00000000", 0x1abc, 0, 0);
    format("%6.3s|%-6s|%c", "   san|sand  |Q", DATA, DATA, 'Q');
    format("%*.*s", "sa    ", -6, 2, DATA);
    format("%*.*s", "  sand", 6, 12, DATA);
    format("%10.4d|% d", "      0023| 0", 23, 0, 0);
    format("%% %@ %z", "% @ z", 0, 0, 0);
    m68k_write32(CTX, UINT32_MAX);
    format("AB%nCD%hn!", "ABCD!", CTX + 4, CTX, 0);
    assert(m68k_read32(CTX + 4) == 2 && m68k_read32(CTX) == 0x0004ffff);
    put(FORMAT, "\xff");
    m68k_write8(INFO + 1, 0x33);
    assert(run(0x491c2) == UINT32_MAX && m68k_read16(INFO) == 0xff33);
    format("%c", "x", 'x', 0, 0);
}

static void stream(const char *fmt) {
    put(FORMAT, fmt);
    m68k_write32(SP + 4, CTX);
    m68k_write32(SP + 8, FORMAT);
    m68k_write32(SP + 12, ARGUMENTS);
    m68k_write32(CTX, INFO);
    m68k_write32(CTX + 8, 0);
    for (unsigned i = 0; i < 4; ++i) m68k_write32(ARGUMENTS + 4*i, 1);
}

static void diagnostics(void) {
    prepare();
    stream("!%+3d%02d%-2d");
    assert(run(0x4935c) == 8);
    assert(m68k_read32(CTX) == INFO && !m68k_read32(CTX + 8));
    /* The unlimited string stream never runs out of space in practice.
     * Force a final byte through the console and check the original return. */
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    assert(unit_test_step(0x491c2) == 0x4935c);
    m68k_write32(CPU.a[6] - 28, 0);
    CPU.a[7] += 4;
    CPU.d[0] = 7;
    uint32_t pc = 0x491f4;
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 30);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP + 4 && CPU.d[0] == 7);

    const char *floats[] = {"%E", "%Le", "%f", "%.0g", "%G"};
    for (unsigned i = 0; i < sizeof floats / sizeof *floats; ++i) {
        prepare();
        stream(floats[i]);
        m68k_write32(0xffdedc, INFO);
        m68k_write32(0xffdee4, 256);
        CPU.a[7] = SP;
        m68k_write32(SP, BACK);
        pc = 0x4935c;
        for (int j = 0; pc != 0x200; ++j) {
            assert(j < 2000);
            pc = unit_test_step(pc);
        }
        assert(m68k_read32(0xffdedc) == INFO + 119);
        for (int j = 0; j < 119; ++j) assert(m68k_read8(INFO + j) == m68k_read8(0x492e4 + j));
    }
    /* $4A00 resets. The console only returns unsigned bytes, so the
     * checks for -1 from fixed padding also require direct entries. */
    assert(unit_test_step(0x4961a) == 0x49708);
    unsigned errors[] = {0x497da, 0x4983a, 0x49878, 0x498ce, 0x4992e};
    for (unsigned i = 0; i < sizeof errors / sizeof *errors; ++i) {
        CPU.d[2] = UINT32_MAX;
        assert(unit_test_step(errors[i] - 6) == errors[i]);
        assert(unit_test_step(errors[i]) == 0x4994c);
    }
}

static void adapters(void) {
    static const unsigned wrappers[] = {0x491a4, 0x49230, 0x4924c, 0x492ca};
    for (unsigned i = 0; i < 4; ++i) {
        prepare();
        uint32_t out = i & 1 ? CTX : 0xffdec0;
        uint32_t fmt = SP + (i & 1 ? 8 : 4);
        put(FORMAT, "%u!");
        m68k_write32(out, INFO);
        m68k_write32(out + 8, 100);
        m68k_write32(SP + 4, out);
        m68k_write32(fmt, FORMAT);
        m68k_write32(fmt + 4, i >= 2 ? ARGUMENTS : 42);
        m68k_write32(ARGUMENTS, 42);
        assert(run(wrappers[i]) == 3);
        assert(m68k_read32(out) == INFO + 3 && m68k_read32(INFO) == 0x34322100);
    }
    prepare();
    put(FORMAT, "%u!");
    m68k_write32(SP + 4, INFO);
    m68k_write32(SP + 8, FORMAT);
    m68k_write32(SP + 12, ARGUMENTS);
    m68k_write32(ARGUMENTS, 42);
    m68k_write32(INFO, UINT32_MAX);
    assert(run(0x49268) == 3);
    check(INFO, "42!");
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    assert(unit_test_step(0x49268) == 0x4935c);
    m68k_write32(CPU.a[6] - 24, 0);
    CPU.a[7] += 4;
    CPU.d[0] = 7;
    uint32_t pc = 0x49290;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 30);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP + 4 && CPU.d[0] == 7);
}

void format_text_tests(void) {
    output();
    diagnostics();
    adapters();
}
