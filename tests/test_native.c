/* Boundary cases and deliberate faults for the single-block checker. */
#include "hal.h"
#include "m68k.h"
#include "native.h"
#include "script.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t entry = 0x01108a, ctx = 0xff4000, sp = 0xff8000;
static const char *fault;

static uint32_t candidate(void) {
    uint16_t old = m68k_read16(ctx - 2);
    uint32_t ret = script_divide_by_five();
    if (!fault) return ret;
    if (!strcmp(fault, "exit")) return entry;  /* self-loop used to skip the reference */
    if (!strcmp(fault, "flag")) CPU.x ^= 1;
    if (!strcmp(fault, "ram")) m68k_write16(ctx - 2, old);
    if (!strcmp(fault, "cycles")) CPU.cycles--;
    if (!strcmp(fault, "control")) CPU.imask ^= 1;
    if (!strcmp(fault, "device")) m68k_write16(0xc00000, 42);
    return ret;
}

/* Keep the final CPU, cycles, RAM and exit PC correct even on a bad
 * bus transaction. Only the event comparison should catch these. */
static uint32_t request(void) {
    uint32_t port = 0xa11100;
    CPU.cycles += 20;
    flags_logic16(0x100);
    if (!strcmp(fault, "bus-time")) CPU.cycles--;
    if (!strcmp(fault, "bus-mask")) CPU.imask ^= 1;
    if (!strcmp(fault, "bus-address")) port += 2;
    if (!strcmp(fault, "bus-width")) m68k_write8(port, 1);
    else if (strcmp(fault, "bus-missing"))
        m68k_write16(port, !strcmp(fault, "bus-value") ? 0 : 0x100);
    if (!strcmp(fault, "bus-time")) CPU.cycles++;
    if (!strcmp(fault, "bus-mask")) CPU.imask ^= 1;
    if (!strcmp(fault, "bus-extra")) m68k_write16(port, 0);
    if (!strcmp(fault, "bus-ram")) m68k_write16(ctx, m68k_read16(ctx));
    if (!strcmp(fault, "bus-dirty")) m68k_write16(ctx - 1, 0xfedc);
    if (!strcmp(fault, "bus-sr")) set_sr(get_sr());
    return 0x1514;
}

static uint32_t poll_bus(void) {
    CPU.cycles += 30;
    uint8_t status = m68k_read8(!strcmp(fault, "bus-read") ? 0xa11101 : 0xa11100);
    CPU.z = !(status & 1);
    return CPU.z ? 0x151e : 0x1514;
}

/* $0FD4 saves D0. Omit that store. $0FDA is read-only, so insert
 * stores through each of the writable HAL interfaces. */
static uint32_t checkpoint_fault(void) {
    if (m68k_cur_block == 0xfd4) {
        CPU.a[7] -= 4;
        if (!strcmp(fault, "ram-other")) m68k_write32(ctx, 0xdead0000);
        if (!strcmp(fault, "ram-disjoint")) {
            m68k_write8(sp - 1, 0x77);
            m68k_write16(ctx, 0xcafe);
            m68k_write16(ctx, 0);
            m68k_write16(ctx - 1, 0xb00b);
        }
        CPU.d[0] &= 0xffff0000u;
        flags_logic16(0);
        CPU.cycles += 26;
    } else {
        if (!strcmp(fault, "ram-byte")) m68k_write8(ctx, 1);
        if (!strcmp(fault, "ram-word")) m68k_write16(0xffffff, 0xaabb);
        if (!strcmp(fault, "ram-cross")) m68k_write32(ctx - 2, 0x01234567);
        if (!strcmp(fault, "ram-sparse"))
            for (unsigned i = 0; i < 64; i += 3) m68k_write8(0xff0000 + 1024*i, i + 1);
        if (!strcmp(fault, "ram-alias")) {
            m68k_write16(ctx, 0x1234);
            ((uint8_t *)hal_ram_state(NULL))[ctx & 65535] = 0;
            hal_ram_mut(NULL)[0xffff] = 4;
        }
        if (!strcmp(fault, "ram-view")) hal_ram_mut(NULL)[ctx & 65535] = 1;
        if (!strcmp(fault, "ram-clear")) hal_reset_ram();
        cmp16(CPU.d[0], m68k_read16(0xffe006));
        CPU.cycles += 22;
    }
    return 0xfda;
}

static uint32_t diagnostic(void) {
    CPU.cycles += 130;
    CPU.a[0] = CPU.d[0];
    for (int i = 0; i < 8; ++i) CPU.d[i] = m68k_read32(CPU.a[0] + 4*i);
    CPU.a[1] = 0x554e4954;
    if (strcmp(fault, "illegal-skip"))
        m68k_illegal(!strcmp(fault, "illegal-pc") ? 0x4806 : 0x4804);
    return 0x4806;
}

native_fn test_lookup(uint32_t pc) {
    if (pc == 0x47f8) return diagnostic;
    if (pc == 0xfd4 || pc == 0xfda) return checkpoint_fault;
    if (pc == 0x150c) return request;
    if (pc == 0x1514) return poll_bus;
    return pc == entry ? candidate : NULL;
}

int main(int argc, char **argv) {
    static const int values[] = {-32768, -11, -5, -1, 0, 1, 5, 11, 32767};
    static const int indices[] = {-128, -12, -1, 0, 1, 127};
    static const uint8_t vectors[0x80] = {[0x79] = 1, [0x7a] = 2, [0x7b] = 4};
    hal_set_rom(vectors, sizeof vectors);
    fault = argc > 1 ? argv[1] : NULL;
    assert(native_checking());
    if (fault && !strncmp(fault, "illegal-", 8)) {
        CPU.d[0] = ctx;
        assert(m68k_run_until(0x47f8, 1) == 0x4806 && native_checks == 1);
        assert(native_mismatches == (unsigned)!!strcmp(fault, "illegal-ok"));
        return EXIT_SUCCESS;
    }
    if (fault && !strncmp(fault, "ram-", 4)) {
        CPU.a[7] = sp;
        CPU.d[0] = 0xdead0000;
        m68k_write32(sp, 0x12345678);
        int omitted = !strcmp(fault, "ram-missing") || !strcmp(fault, "ram-other")
                   || !strcmp(fault, "ram-disjoint");
        assert(m68k_run_until(omitted ? 0xfd4 : 0xfda, 1) == 0xfda);
        assert(native_mismatches == 1 && m68k_read32(sp) == 0x12345678);
        assert(m68k_read32(sp - 4) == (omitted ? 0xdead0000u : 0));
        for (unsigned i = 0; i < 65536; ++i)
            if (i < (sp & 65535) - 4 || i >= (sp & 65535) + 4)
                assert(!m68k_read8(0xff0000 + i));
        return EXIT_SUCCESS;
    }
    if (fault && !strncmp(fault, "bus-", 4)) {
        CPU = (m68k_t){ .super = true, .imask = 3 };
        m68k_write16(0xa11200, 0x100);
        m68k_write16(0xa11100, 0);
        assert(hal_z80_running());
        assert(m68k_run_until(0x150c, 1) == 0x1514);
        assert(!hal_z80_running());
        assert(!m68k_read16(ctx - 1));
        unsigned long reads = hal_io_reads;
        assert(m68k_run_until(0x1514, 21) == 0x151e);
        assert(hal_io_reads == reads + 1 && native_checks == 2);
        assert(native_mismatches == (unsigned)!!strcmp(fault, "bus-ok"));
        return EXIT_SUCCESS;
    }
    for (unsigned i = 0; i < sizeof indices / sizeof *indices; i++) {
        for (unsigned v = 0; v < sizeof values / sizeof *values; v++) {
            int index = indices[i], value = values[v];
            CPU = (m68k_t){ .super = true, .imask = 3, .cycles = 12345,
                            .x = 1, .v = 1, .c = 1, .usp = 0xff9000, .ssp = sp };
            CPU.d[0] = 0xff88aacc;
            CPU.a[7] = sp;
            m68k_write32(sp, 0x1234);
            m68k_write32(sp + 4, ctx);
            m68k_write16(ctx - 2, 0x7fff);
            m68k_write8(ctx + 11, (uint8_t)index);
            /* -12 aliases the destination. Read the operand before writing. */
            m68k_write16(ctx + 22 + index * 2, (uint16_t)value);
            uint64_t start = CPU.cycles;
            uint32_t pc = m68k_run_until(entry, start);
            assert(pc == entry && CPU.cycles == start);
            pc = m68k_run_until(pc, start + (i % 2 ? 246 : 1));
            assert(pc == 0x1234 && CPU.cycles == start + 246);
            assert(CPU.a[7] == sp + 4 && CPU.a[0] == ctx - 2);
            uint16_t q = (uint16_t)(value / 5);
            assert(m68k_read16(ctx - 2) == q && CPU.d[0] == (0xff880000u | q));
            assert(CPU.d[1] == (((uint32_t)(uint16_t)(value % 5) << 16) | q));
            assert(CPU.x == (index < 0) && CPU.n == (value / 5 < 0) && CPU.z == !q);
            assert(!CPU.v && !CPU.c && CPU.imask == 3);
            /* An interrupt just after a short slice must stack the RTS PC. */
            assert(m68k_interrupt(pc, 3) == pc && CPU.a[7] == sp + 4);
            assert(m68k_interrupt(pc, 6) == 0x10204 && CPU.imask == 6);
            assert(CPU.a[7] == sp - 2 && m68k_read32(CPU.a[7] + 2) == pc);
            if (fault) return native_mismatches == 1 ? EXIT_SUCCESS : EXIT_FAILURE;
            assert(!native_mismatches);
        }
    }
    return EXIT_SUCCESS;
}
