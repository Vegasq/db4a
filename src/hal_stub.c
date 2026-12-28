/* Minimal memory + trap stubs: enough to execute the generated blocks before
   the real HAL exists. Hardware registers are logged, not emulated, so we can
   see what the ROM asks for. Replaced by hal_mem.c / hal_vdp.c at M2. */
#include "m68k.h"
#include "hal.h"
#include "native_bus.h"
#include "psg.h"
#include "ym2612.h"
#include "vdp.h"
#include "input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

m68k_t CPU;

#ifdef DB4A_LINKED
#include "game_data.h"
#else
static const uint8_t *rom;
static size_t rom_len;
void hal_set_rom(const uint8_t *d, size_t n) { rom = d; rom_len = n; }
#endif
#ifdef DB4A_ASSET_AUDIT
void asset_read(uint32_t pc, uint32_t address, unsigned bytes);
#define TRACK_ROM(a, n) asset_read(m68k_cur_block, (a), (n))
#else
#define TRACK_ROM(a, n) ((void)0)
#endif
static uint8_t ram[0x10000];        /* $FF0000-$FFFFFF, mirrored */
uint8_t hal_z80_read68k(uint32_t a);
void    hal_z80_write68k(uint32_t a, uint8_t v);

static int is_z80(uint32_t a) {
    return (a & 0xFF0000) == 0xA00000
        || (a & 0xFFFF00) == 0xA11100
        || (a & 0xFFFF00) == 0xA11200;
}

unsigned long hal_io_reads, hal_io_writes;
int hal_native_shadow;
static void watch_check(uint32_t a, uint32_t v, int width);
int hal_log_io;

uint8_t *native_ram_checkpoint;
uint64_t native_ram_pages;
_Static_assert(sizeof ram == CHECK_PAGE * 64, "RAM snapshot bitmap size");

static inline void checkpoint_page(uint16_t offset) {
    unsigned page = offset / CHECK_PAGE;
    uint64_t mask = UINT64_C(1) << page;
    if (!(native_ram_pages & mask)) {
        unsigned start = page * CHECK_PAGE;
        memcpy(native_ram_checkpoint + start, ram + start, CHECK_PAGE);
        native_ram_pages |= mask;
    }
}

static void checkpoint_all(void) {
    if (native_ram_checkpoint)
        for (unsigned i = 0; i < sizeof ram; i += CHECK_PAGE) checkpoint_page(i);
}

void hal_reset_ram(void) {
    checkpoint_all();
    memset(ram, 0, sizeof ram);
}
const uint8_t *hal_ram_ptr(size_t *len) { if (len) *len = sizeof ram; return ram; }
/* Writable view, for the native-override equivalence checker only: it has to
   rewind RAM between running our C and running the cartridge's blocks. */
uint8_t *hal_ram_mut(size_t *len) {
    checkpoint_all();
    if (len) *len = sizeof ram;
    return ram;
}
void *hal_ram_state(size_t *len) { return hal_ram_mut(len); }

/* Hardware reads.
 *
 * $A10001  version register. Bit 7 export (non-Japanese), bit 6 PAL,
 *          bit 5 no Mega CD attached, bits 3-0 hardware revision.
 *          This matters: the boot code at $2840 tests bit 6 and only the
 *          PAL branch reaches `move.w #$2000, sr` at $285A, which is the
 *          sole instruction that unmasks interrupts. Reporting NTSC here
 *          leaves VBlank masked forever and the game never starts.
 *          This is a region E (PAL Europe) cartridge, so report a PAL
 *          export console.
 * $A11100  Z80 bus request. Bit 0 set means the Z80 still holds the bus;
 *          report it free so the ROM's wait loops terminate.
 * $C00004  VDP status. Report "not busy, not in DMA".
 */
#define VERSION_REG 0xE0

/* Histogram of hardware addresses touched, so we can see what the ROM polls. */
#define IOHIST 32
static struct { uint32_t addr; unsigned long n; } io_hist[IOHIST];
static void io_tally(uint32_t a, int write) {
    uint32_t key = a | (write ? 0x1000000u : 0u);
    for (int i = 0; i < IOHIST; i++) {
        if (io_hist[i].n == 0) { io_hist[i].addr = key; io_hist[i].n = 1; return; }
        if (io_hist[i].addr == key) { io_hist[i].n++; return; }
    }
}
void hal_io_report(void) {
    printf("\n--- hardware access histogram ---\n");
    for (int i = 0; i < IOHIST && io_hist[i].n; i++)
        printf("  %s %06X : %lu\n", (io_hist[i].addr & 0x1000000) ? "W" : "R",
               io_hist[i].addr & 0xFFFFFF, io_hist[i].n);
}

static void reject_shadow_io(uint32_t a) {
    fprintf(stderr, "[native] %06X forbidden device access at %06X\n", m68k_cur_block, a);
    exit(EXIT_FAILURE);
}

static uint8_t io_read8(uint32_t a) {
    if (hal_native_shadow) reject_shadow_io(a);
    hal_io_reads++;
    io_tally(a, 0);
    if (is_z80(a)) return hal_z80_read68k(a);
    uint8_t v = 0;
    switch (a) {
    case 0xA10001: v = VERSION_REG; break;

    case 0xA10003: v = pad_read_data(0); break;
    case 0xA10005: v = pad_read_data(1); break;
    case 0xA04000: case 0xA04001: case 0xA04002: case 0xA04003:
                   v = ym_read_status(); break;
    case 0xC00004: v = (uint8_t)(vdp_read_status() >> 8); break;
    case 0xC00005: v = (uint8_t)(vdp_read_status() & 0xFF); break;
    case 0xC00006: v = (uint8_t)(vdp_read_status() >> 8); break;
    case 0xC00007: v = (uint8_t)(vdp_read_status() & 0xFF); break;
    /* Byte access to the data port is rare; read the word once and pick a half. */
    case 0xC00000: case 0xC00002: v = (uint8_t)(vdp_read_data() >> 8); break;
    case 0xC00001: case 0xC00003: v = (uint8_t)(vdp_read_data() & 0xFF); break;
    default:       v = 0; break;
    }
    if (hal_log_io)
        fprintf(stderr, "[io ] blk %06X  read  %06X -> %02X\n", m68k_cur_block, a, v);
    return v;
}

uint8_t m68k_read8(uint32_t a) {
    a &= 0xFFFFFF;
#ifdef DB4A_LINKED
    if (a < game_data_end) return game_data_byte(a);
#else
    if (a < rom_len) {
        TRACK_ROM(a, 1);
        return rom[a];
    }
#endif
    if (a >= 0xFF0000) return ram[a & 0xFFFF];
    if (a >= 0xA00000) {
        if (native_bus_mode == BUS_REPLAY) return native_bus_event(READ_BYTE, a, 0);
        uint8_t v = io_read8(a);
        if (native_bus_mode == BUS_CAPTURE) native_bus_event(READ_BYTE, a, v);
        return v;
    }
    return 0;
}
static uint16_t io_read16(uint32_t a) {
    if (hal_native_shadow) reject_shadow_io(a);
    /* The VDP data port is a 16-bit register with a side effect: every read
       auto-increments the address. Servicing a word read as two byte reads
       consumes TWO entries and splices halves of different ones together, so
       it must be a single access. */
    if ((a & 0xFFFFE0) == 0xC00000 && (a & 0x1F) < 4) {
        hal_io_reads++;
        return vdp_read_data();
    }
    if (is_z80(a)) {
        uint8_t hi = hal_z80_read68k(a);
        return (uint16_t)((hi << 8) | hal_z80_read68k(a + 1));
    }
    uint8_t hi = io_read8(a);
    return (uint16_t)((hi << 8) | io_read8(a + 1));
}
uint16_t m68k_read16(uint32_t a) {
    a &= 0xFFFFFF;
#ifdef DB4A_LINKED
    if (a + 1 < game_data_end) return game_data_word(a);
#else
    if (a + 1 < rom_len) {
        TRACK_ROM(a, 2);
        return (uint16_t)((rom[a] << 8) | rom[a + 1]);
    }
#endif
    if (a >= 0xFF0000) return (uint16_t)((ram[a & 0xFFFF] << 8) | ram[(a + 1) & 0xFFFF]);
    if (a < 0xA00000) return 0;
    if (native_bus_mode == BUS_REPLAY) return native_bus_event(READ_WORD, a, 0);
    uint16_t v = io_read16(a);
    if (native_bus_mode == BUS_CAPTURE) native_bus_event(READ_WORD, a, v);
    return v;
}
uint32_t m68k_read32(uint32_t a) {
    uint32_t hi = m68k_read16(a);
    return (hi << 16) | m68k_read16(a + 2);
}

/* Device-internal operations (such as DMA reads and duplicated VDP
 * bytes) are consequences of one CPU operation. Capture that operation
 * at its original width. Replay consumes it without touching the device. */
static void checked_write(enum bus_event op, uint32_t a, uint16_t v) {
    native_bus_event(op, a, v);
    if (native_bus_mode == BUS_REPLAY) return;
    native_bus_mode = BUS_OFF;
    if (op == WRITE_BYTE) m68k_write8(a, v);
    else m68k_write16(a, v);
    native_bus_mode = BUS_CAPTURE;
}

void m68k_write8(uint32_t a, uint8_t v) {
    a &= 0xFFFFFF;
    if (a >= 0xFF0000) {
        if (native_ram_checkpoint) checkpoint_page(a);
        if (native_bus_mode) native_bus_event(RAM_BYTE, a, v);
        if (!hal_native_shadow) watch_check(a, v, 1);
        ram[a & 0xFFFF] = v;
        return;
    }
    if (a >= 0xA00000 && native_bus_mode) {
        checked_write(WRITE_BYTE, a, v);
        return;
    }
    if (hal_native_shadow && a >= 0xA00000) reject_shadow_io(a);
    if ((a & 0xFFFFE0) == 0xC00000) {
        /* A byte write to a VDP port duplicates the byte into both halves. */
        m68k_write16(a & ~1u, (uint16_t)((v << 8) | v));
        return;
    }
    if (is_z80(a)) { hal_z80_write68k(a, v); return; }
    switch (a) {
    case 0xA10003: pad_write_data(0, v); hal_io_writes++; io_tally(a,1); return;
    case 0xA10005: pad_write_data(1, v); hal_io_writes++; return;
    case 0xA10009: pad_write_ctrl(0, v); hal_io_writes++; io_tally(a,1); return;
    case 0xA1000B: pad_write_ctrl(1, v); hal_io_writes++; return;
    case 0xC00011: psg_write(v); hal_io_writes++; return;   /* PSG */
    case 0xA04000: case 0xA04001: case 0xA04002: case 0xA04003:
        ym_write(a & 3, v); hal_io_writes++; return;              /* YM2612 */
    default: break;
    }
    if (a >= 0xA00000) { hal_io_writes++; return; }
}
void m68k_write16(uint32_t a, uint16_t v) {
    a &= 0xFFFFFF;
    if (a >= 0xFF0000) {
        if (native_ram_checkpoint) {
            checkpoint_page(a);
            if ((a + 1) % CHECK_PAGE == 0) checkpoint_page(a + 1);
        }
        if (native_bus_mode) native_bus_event(RAM_WORD, a, v);
        if (!hal_native_shadow) watch_check(a, v, 2);
        ram[a & 0xFFFF] = (uint8_t)(v >> 8);
        ram[(a + 1) & 0xFFFF] = (uint8_t)v;
        return;
    }
    if (a >= 0xA00000 && native_bus_mode) {
        checked_write(WRITE_WORD, a, v);
        return;
    }
    if (hal_native_shadow && a >= 0xA00000) reject_shadow_io(a);
    /* BUSREQ and RESET are written as words (move.w #$0100,$A11100), so they
       must be routed here as well as in the byte path. */
    if (is_z80(a)) {
        hal_z80_write68k(a,     (uint8_t)(v >> 8));
        hal_z80_write68k(a + 1, (uint8_t)v);
        return;
    }
    if ((a & 0xFFFFE0) == 0xC00000) {
        hal_io_writes++;
        uint32_t p = a & 0x1F;
        if      (p < 4) vdp_write_data(v);
        else if (p < 8) vdp_write_control(v);
        return;
    }
    if (a >= 0xA00000) { hal_io_writes++; return; }
}
/* RAM watchpoint: DB4A_WATCH=FFBF12 logs every write to that address with the
 * block that did it. Block granularity, not instruction -- m68k_cur_block is
 * the entry PC of the block in flight, which is what you feed back into
 * tools/ to disassemble. Costs one compare on the RAM path when unset. */
static uint32_t watch_addr;      /* 0 = disabled */
static int      watch_ready;
unsigned long   hal_watch_hits;

static void watch_check(uint32_t a, uint32_t v, int width) {
    if (!watch_ready) {
        const char *e = getenv("DB4A_WATCH");
        watch_addr = e ? (uint32_t)strtoul(e, NULL, 16) : 0;
        watch_ready = 1;
    }
    if (!watch_addr) return;
    if (a > watch_addr || a + (uint32_t)width <= watch_addr) return;
    static long cap = -1;
    if (cap < 0) { const char *n = getenv("DB4A_WATCH_N"); cap = n ? atol(n) : 200; }
    if (cap == 0 || hal_watch_hits < (unsigned long)cap)
        fprintf(stderr, "[watch] %06X <- %0*X  from block %06X\n",
                a, width * 2, v, m68k_cur_block);
    hal_watch_hits++;
}

void m68k_write32(uint32_t a, uint32_t v) {
    m68k_write16(a, (uint16_t)(v >> 16));
    m68k_write16(a + 2, (uint16_t)v);
}

unsigned long hal_sr_writes;
int hal_log_sr;
void set_sr(uint16_t v) {
    if (native_bus_mode) native_bus_event(WRITE_SR, 0, v);
    /* The speculative pass updates the guest CPU. Only the reference
     * pass should publish a write to the host trace and counters. */
    if (!hal_native_shadow) {
        if (hal_log_sr && hal_sr_writes < 40)
            fprintf(stderr, "[sr] #%lu  <- %04X  (imask %u -> %u)\n",
                    hal_sr_writes, v, CPU.imask, (v >> 8) & 7);
        hal_sr_writes++;
    }
    set_ccr((uint8_t)(v & 0xFF));
    CPU.imask = (v >> 8) & 7;
    bool sup = (v >> 13) & 1;
    if (sup != CPU.super) {          /* stack pointers swap on a mode change */
        if (CPU.super) { CPU.ssp = CPU.a[7]; CPU.a[7] = CPU.usp; }
        else           { CPU.usp = CPU.a[7]; CPU.a[7] = CPU.ssp; }
        CPU.super = sup;
    }
}

void m68k_div_by_zero(void) {
    if (!hal_native_shadow) fprintf(stderr, "[trap] divide by zero\n");
}
void m68k_illegal(uint32_t pc) {
    if (native_bus_mode != BUS_OFF) native_bus_event(ILLEGAL, pc, 0);
    if (!hal_native_shadow) fprintf(stderr, "[trap] illegal @ %06X\n", pc);
}
void m68k_unimplemented(uint32_t pc) { fprintf(stderr, "[trap] unimplemented @ %06X\n", pc); }
