/* European cartridge sound programs. These are resumable routines. A step
 * always ends at an original instruction boundary, including in busy waits.
 * Only program selectors patched in RAM are read as code. The original CPU
 * state is also the continuation, so changing modes needs no state conversion. */
#include "sound_driver.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t *ram;
#ifdef DB4A_DRIVER_ONLY
unsigned (*z80_run_step)(void) = sound_driver_step;
enum { replay = false };
#else
static bool replay;
#endif

static _Noreturn void fail(const char *reason) {
    fprintf(stderr, "Z80 driver at %04X cycle %" PRIu64 " failed: %s\n",
            Z80.pc, Z80.cycles, reason);
    exit(1);
}

/* Opt-in evidence, kept out of the save format. */
static FILE *report;
static struct {
    uint64_t steps, events, ym_reads, ym_writes, psg, bank, window_reads,
             window_writes, hold, busy, queue;
    uint64_t clear[38], driver[0x2000];
} stats;

static void dump_report(void) {
    if (!report) return;
#define COUNT(field) fprintf(report, #field " %" PRIu64 "\n", stats.field)
    COUNT(steps);
    COUNT(events);
    COUNT(ym_reads);
    COUNT(ym_writes);
    COUNT(psg);
    COUNT(bank);
    COUNT(window_reads);
    COUNT(window_writes);
    COUNT(hold);
    COUNT(busy);
    COUNT(queue);
#undef COUNT
    for (int i = 0; i < 38; ++i)
        if (stats.clear[i]) fprintf(report, "clear %04X %" PRIu64 "\n", i, stats.clear[i]);
    for (int i = 0; i < 0x2000; ++i)
        if (stats.driver[i]) fprintf(report, "driver %04X %" PRIu64 "\n", i, stats.driver[i]);
    fclose(report);
    report = NULL;
}

static void observe(bool write, uint16_t address) {
    stats.events++;
    if (address < 0x4000) {
        address &= 0x1fff;
        if (address == 0x1b20 && !write) stats.hold++;
        if (address == 0x1b21 && write) stats.busy++;
        if (address >= 0x1b40 && address < 0x1b80 && !write) stats.queue++;
    } else if (address < 0x6000) {
        if (write) stats.ym_writes++;
        else stats.ym_reads++;
    } else if (address < 0x6100 && write) stats.bank++;
    else if (address == 0x7f11 && write) stats.psg++;
    else if (address >= 0x8000) {
        if (write) stats.window_writes++;
        else stats.window_reads++;
    }
}

#ifndef DB4A_DRIVER_ONLY
/* The reference performs I/O once. Compare native accesses in order at
 * their original time, serving reference read results without touching
 * the chips, bank latch or shared bus a second time. */
typedef struct {
    uint64_t time;
    uint16_t address;
    bool write;
    uint8_t value;
} access_t;
static access_t bus[8];
static unsigned count, cursor;

static void record(bool write, uint16_t address, uint8_t value) {
    if (count >= sizeof bus / sizeof *bus) fail("access buffer full");
    bus[count++] = (access_t){Z80.cycles, address, write, value};
}

static uint8_t consume(bool write, uint16_t address, uint8_t value) {
    if (cursor == count) fail("extra native access");
    access_t a = bus[cursor++];
    if (a.write != write || a.address != address || a.time != Z80.cycles ||
        (write && a.value != value)) {
        fprintf(stderr, "access %u: expected %c %04X=%02X at %" PRIu64
                        ", got %c %04X=%02X at %" PRIu64 "\n",
                cursor, a.write ? 'W' : 'R', a.address, a.value, a.time,
                write ? 'W' : 'R', address, value, Z80.cycles);
        fail("bus mismatch");
    }
    return a.value;
}
#endif

static inline uint8_t read8(uint16_t address) {
    if (report) observe(false, address);
#ifndef DB4A_DRIVER_ONLY
    if (replay) return consume(false, address, 0);
#endif
    return z80_read(address);
}

static inline void write8(uint16_t address, uint8_t value) {
    if (report) observe(true, address);
#ifndef DB4A_DRIVER_ONLY
    if (replay) {
        consume(true, address, value);
        return;
    }
#endif
    z80_write(address, value);
}

#include "driver/registers.h"
#include "driver/program.h"

static unsigned run_step(bool clear) {
    if (Z80.halted) return finish(Z80.pc, 4);
    if (Z80.pc >= 0x2000) fail("outside driver RAM");
    if (report) {
        stats.steps++;
        if (clear) stats.clear[Z80.pc]++;
        else stats.driver[Z80.pc]++;
    }
    if (!replay && z80_profiling) z80_pc_hits[Z80.pc]++;
    return clear ? power_clear() : driver();
}

static bool clearing(void) {
    return Z80.pc < 38 && (ram[0] == 0xaf || ram[0] == 0xe9);
}

unsigned sound_driver_step(void) {
    return run_step(clearing());
}

#ifndef DB4A_DRIVER_ONLY
unsigned sound_driver_check(void) {
    z80_t before, expected;
    memcpy(&before, &Z80, sizeof before);
    bool clear = clearing();
    count = cursor = 0;
    z80_observe_data = record;
    unsigned ticks = z80_step();
    z80_observe_data = NULL;
    memcpy(&expected, &Z80, sizeof expected);
    memcpy(&Z80, &before, sizeof Z80);
    replay = true;
    unsigned actual = run_step(clear);
    replay = false;
    if (ticks != actual || cursor != count || memcmp(&Z80, &expected, sizeof Z80)) {
        fprintf(stderr, "driver comparison at %04X: ticks %u/%u, accesses %u/%u, "
                "next PC %04X/%04X, AF %02X%02X/%04X, R %02X/%02X\n",
                before.pc, ticks, actual, count, cursor, expected.pc, Z80.pc,
                expected.a, expected.f, af(), expected.r, Z80.r);
        fail("state mismatch");
    }
    return actual;
}
#endif

void sound_driver_init(const uint8_t *mem) {
    ram = mem;
    const char *mode = getenv("DB4A_DRIVER");
#ifdef DB4A_DRIVER_ONLY
    if (mode && *mode && strcmp(mode, "native")) fail("only the native sound driver is linked");
#else
    if (!mode || !*mode || !strcmp(mode, "stock")) z80_run_step = z80_step;
    else if (!strcmp(mode, "native")) z80_run_step = sound_driver_step;
    else if (!strcmp(mode, "check")) z80_run_step = sound_driver_check;
    else fail("DB4A_DRIVER must be stock, check or native");
#endif
    const char *path = getenv("DB4A_DRIVER_LOG");
    if (path && *path && !report) {
#ifndef DB4A_DRIVER_ONLY
        if (z80_run_step == z80_step) fail("driver log requires native or check");
#endif
        report = fopen(path, "w");
        if (!report) fail("cannot open driver log");
        atexit(dump_report);
    }
}
