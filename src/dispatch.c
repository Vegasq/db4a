/* PC -> block dispatch.
 *
 * Generated blocks return the next PC, so execution is a flat loop rather than
 * nested calls. A PC with no recompiled block is where the fallback interpreter
 * will go; until it exists we stop and report, so gaps are loud rather than
 * silently wrong. */
#include "m68k.h"
#include "native.h"
#include "native_bus.h"
#include "buildmenu.h"
#include "probe.h"
#include "widescreen.h"
#include "mapview.h"
#include "objects.h"
#include <string.h>
#include <stdlib.h>
#include "hal.h"
#include "z80.h"
#include "invariant.h"
#include "vdp.h"
#include "psg.h"
#include "ym2612.h"
#include "render.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef DB4A_AUDIT
void audit_edge(uint32_t source, uint32_t target);
native_fn audit_native(uint32_t pc, native_fn fn);
#endif

unsigned long m68k_blocks_run;
unsigned long z80_slices, z80_slices_off;

/* Execution trace for the differential oracle (layer 3).
 *
 * One 8-byte record per BLOCK entry: PC plus a 32-bit FNV-1a hash of
 * D0-D7/A0-A7, using byte-for-byte the same hash as the patched reference
 * core so the two traces are directly comparable. The reference logs every
 * instruction, so its trace is filtered to block-start PCs before diffing. */
static FILE *trace_fp;
static int   trace_init;

static void trace_block(uint32_t pc) {
    if (!trace_init) {
        const char *path = getenv("DB4A_TRACE");
        trace_fp = path ? fopen(path, "wb") : NULL;
        trace_init = 1;
    }
    if (!trace_fp) return;
    uint32_t h = 2166136261u;
    for (int i = 0; i < 16; i++) {
        uint32_t v = (i < 8) ? CPU.d[i] : CPU.a[i - 8];
        for (int b = 0; b < 4; b++) { h ^= (v >> (b * 8)) & 0xFF; h *= 16777619u; }
    }
    uint32_t rec[2] = { pc, h };
    fwrite(rec, 4, 2, trace_fp);
}
/* DB4A_REGS=7504[,7468] dumps the register file on entry to those blocks.
 *
 * A block reached only through a function pointer has no static caller to
 * read, so the way to learn what it is passed is to watch it being passed.
 * That is how the map column-draw and the sprite emitter were read. Pairs with
 * DB4A_LOG_NT, which names the block worth looking at in the first place.
 * DB4A_REGS_N caps the dump (default 8). */
static void regs_probe(uint32_t pc) {
    static uint32_t want[8]; static int nwant = -1; static long cap = -1, seen = 0;
    if (nwant < 0) {
        nwant = 0;
        const char *e = getenv("DB4A_REGS");
        if (e) { char b[128]; snprintf(b, sizeof b, "%s", e);
                 for (char *t = strtok(b, ","); t && nwant < 8; t = strtok(NULL, ","))
                     want[nwant++] = (uint32_t)strtoul(t, NULL, 16); }
        const char *n = getenv("DB4A_REGS_N"); cap = n ? atol(n) : 8;
    }
    if (!nwant) return;
    for (int i = 0; i < nwant; i++) if (pc == want[i]) {
        if (seen++ >= cap) return;
        fprintf(stderr, "[regs] %06X d0=%08X d1=%08X d2=%08X d3=%08X d6=%08X d7=%08X\n",
                pc, CPU.d[0], CPU.d[1], CPU.d[2], CPU.d[3], CPU.d[6], CPU.d[7]);
        fprintf(stderr, "[regs] %06X a0=%08X a1=%08X a2=%08X a3=%08X a4=%08X a5=%08X a6=%08X\n",
                pc, CPU.a[0], CPU.a[1], CPU.a[2], CPU.a[3], CPU.a[4], CPU.a[5], CPU.a[6]);
        return;
    }
}

uint32_t m68k_cur_block;   /* block currently executing, for I/O attribution */
unsigned long m68k_irq_taken, m68k_irq_masked;
uint32_t m68k_last_unknown;

/* Optional per-block execution profile, for finding spin loops. */
unsigned long *m68k_profile;
int m68k_profiling;

void m68k_profile_enable(void) {
    m68k_profile = calloc(BLOCK_COUNT, sizeof *m68k_profile);
    m68k_profiling = m68k_profile != NULL;
}

/* 68000 interrupt entry. Level 6 (VBlank) is the only one this ROM uses.
 *
 * Sequence per the 68000 manual: latch SR, force supervisor mode (switching
 * to the supervisor stack if we were in user mode), raise the interrupt mask
 * to the level being serviced, push PC then SR, and vector. RTE in the
 * handler undoes all of it. */
uint32_t m68k_interrupt(uint32_t pc, int level) {
    if (level <= (int)CPU.imask && level < 7) { m68k_irq_masked++; return pc; }

    uint16_t sr = get_sr();
    if (!CPU.super) {                 /* swap to the supervisor stack */
        CPU.usp = CPU.a[7];
        CPU.a[7] = CPU.ssp;
        CPU.super = true;
    }
    CPU.imask = (uint8_t)level;

    CPU.a[7] -= 4; m68k_write32(CPU.a[7], pc);
    CPU.a[7] -= 2; m68k_write16(CPU.a[7], sr);

    m68k_irq_taken++;
#ifdef DB4A_LINKED
    return level == 6 ? 0x17f4 : 0x200;
#else
    return m68k_read32(0x60 + (uint32_t)level * 4);   /* autovector 24+level */
#endif
}

/* Ring buffer of recently executed blocks. When execution reaches a PC with no
   block -- almost always a jump through a corrupted pointer -- the trail of
   blocks that led there is far more useful than the faulting address alone. */
#define TRAIL 64
static uint32_t trail[TRAIL];
static unsigned trail_n;

static void trail_push(uint32_t pc) { trail[trail_n++ % TRAIL] = pc; }

void m68k_dump_crash(uint32_t pc) {
    fprintf(stderr, "\n=== BAD PC %08X ===\n", pc);
    fprintf(stderr, "D0-D7 %08X %08X %08X %08X %08X %08X %08X %08X\n",
            CPU.d[0],CPU.d[1],CPU.d[2],CPU.d[3],CPU.d[4],CPU.d[5],CPU.d[6],CPU.d[7]);
    fprintf(stderr, "A0-A7 %08X %08X %08X %08X %08X %08X %08X %08X\n",
            CPU.a[0],CPU.a[1],CPU.a[2],CPU.a[3],CPU.a[4],CPU.a[5],CPU.a[6],CPU.a[7]);
    fprintf(stderr, "SR imask=%u super=%d  N=%u Z=%u V=%u C=%u X=%u\n",
            CPU.imask, (int)CPU.super, CPU.n, CPU.z, CPU.v, CPU.c, CPU.x);

    fprintf(stderr, "\nstack at A7=%08X:\n", CPU.a[7]);
    for (int i = 0; i < 8; i++) {
        uint32_t a = CPU.a[7] + (uint32_t)(i * 4);
        fprintf(stderr, "   %08X: %08X\n", a, m68k_read32(a));
    }

    /* Record the address so the next `make analyse` picks it up. Discovery
     * reaches everything the game has been played through, but the RAM
     * dispatch at $FFFFE002 means a state nobody has entered yet can always
     * produce a PC no static pass predicted. Appending it here turns that from
     * "parse the crash by hand" into one rebuild. DB4A_SEEDS overrides the
     * path; trace.py reads build/seeds.txt as scratch alongside the tracked
     * data/seeds.txt. */
    {
        const char *sp = getenv("DB4A_SEEDS");
        if (!sp) sp = "build/seeds.txt";
        FILE *sf = fopen(sp, "a");
        if (sf) {
            fprintf(sf, "%06X   # unknown PC, reached from %06X\n",
                    pc, trail_n ? trail[(trail_n - 1) % TRAIL] : 0);
            fclose(sf);
            fprintf(stderr, "\nrecorded %06X in %s -- `make analyse && make` will cover it\n",
                    pc, sp);
        }
    }

    unsigned n = trail_n < TRAIL ? trail_n : TRAIL;
    fprintf(stderr, "\nlast %u blocks executed (most recent last):\n", n);
    for (unsigned i = 0; i < n; i++) {
        unsigned idx = (trail_n - n + i) % TRAIL;
        fprintf(stderr, "   %2u: %06X\n", n - i - 1, trail[idx]);
    }
    fflush(stderr);
}

static int find_block(uint32_t pc) {
    unsigned lo = 0, hi = BLOCK_COUNT;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        if (BLOCK_ADDR[mid] == pc) return (int)mid;
        if (BLOCK_ADDR[mid] < pc) lo = mid + 1; else hi = mid;
    }
    return -1;
}

#ifdef DB4A_NATIVE_ONLY
/* This build has the PC index but no generated 68000 functions. A missing
 * replacement must fail the replay even if its exit would be predictable. */
static uint32_t run_native(uint32_t pc, native_fn fn) {
    if (!native_active() || native_checking()) {
        fprintf(stderr, "native-only audit requires DB4A_NATIVE=1\n");
        exit(EXIT_FAILURE);
    }
    if (!fn) {
        fprintf(stderr, "no native 68000 implementation for PC %06X\n", pc);
        exit(EXIT_FAILURE);
    }
    return fn();
}
#else
/* Equivalence checker for native overrides (DB4A_NATIVE=check).
 *
 * Runs both implementations on the same CPU and RAM snapshot. Run
 * the cartridge first for blocks with I/O to capture device reads.
 * Compare every page written by either implementation. A write to a
 * page the other side never touched is included. The check-full mode
 * copies and compares the complete RAM without using write tracking.
 *
 * The cartridge's result is the one that survives, so a run with checking on
 * behaves identically to a run with overrides off and stays a valid recording.
 */
static uint8_t chk_before[0x10000], chk_first[0x10000];
unsigned long native_mismatches;
unsigned long native_checks;
struct check_stats { unsigned long calls, bad; };
static struct check_stats *per_block;
static bool eager_snapshot;

static void copy_pages(uint8_t *dest, const uint8_t *src) {
    if (eager_snapshot) {
        memcpy(dest, src, sizeof chk_first);
        return;
    }
    for (uint64_t pages = native_ram_pages; pages; pages &= pages - 1) {
        unsigned start = __builtin_ctzll(pages) * CHECK_PAGE;
        memcpy(dest + start, src + start, CHECK_PAGE);
    }
}

/* Save the first result and rewind. Any page first touched in
 * the second pass still holds its original bytes, which are also
 * that page's final bytes for the first implementation. Capture
 * those in chk_first without overwriting previously saved pages. */
static void rewind_ram(uint8_t *ram) {
    copy_pages(chk_first, ram);
    copy_pages(ram, chk_before);
    if (!eager_snapshot) native_ram_checkpoint = chk_first;
}

static bool same_ram(const uint8_t *ram) {
    if (eager_snapshot) return !memcmp(chk_first, ram, sizeof chk_first);
    for (uint64_t pages = native_ram_pages; pages; pages &= pages - 1) {
        unsigned start = __builtin_ctzll(pages) * CHECK_PAGE;
        if (memcmp(chk_first + start, ram + start, CHECK_PAGE)) return false;
    }
    return true;
}

static void native_report(void) {
    for (unsigned i = 0; i < BLOCK_COUNT; i++) {
        struct check_stats s = per_block[i];
        if (s.calls)
            fprintf(stderr, "[native] PC %06X calls=%lu mismatched=%lu internal_deadlines=0\n",
                    BLOCK_ADDR[i], s.calls, s.bad);
    }
    fprintf(stderr, "[native] %lu calls checked, %lu mismatched\n",
            native_checks, native_mismatches);
}

static uint32_t native_verify(int index, native_fn nf) {
    uint32_t pc = BLOCK_ADDR[index];
    size_t len = 0;
    uint8_t *ram = hal_ram_mut(&len);
    if (len != sizeof chk_before) abort();
    if (!native_checks++) {
        const char *mode = getenv("DB4A_NATIVE");
        eager_snapshot = mode && !strcmp(mode, "check-full");
        per_block = calloc(BLOCK_COUNT, sizeof *per_block);
        if (!per_block || atexit(native_report)) abort();
    }
    struct check_stats *stats = &per_block[index];
    stats->calls++;

    m68k_t   cpu0   = CPU;
    uint64_t cycle0 = CPU.cycles;

    /* A bus block runs the reference first. Its I/O happens once,
     * including reads with side effects. Rewind just the CPU and RAM
     * and supply those same reads to the candidate. */
    bool bus = native_bus_block(pc);
    native_ram_pages = 0;
    if (eager_snapshot) memcpy(chk_before, ram, len);
    else native_ram_checkpoint = chk_before;
    bool busdiff = false;
    m68k_t cpu_r;
    uint32_t p;
    if (bus) {
        native_bus_begin();
        p = BLOCK_FN[index]();
        cpu_r = CPU;
        rewind_ram(ram);
        CPU = cpu0;
        native_bus_replay();
    }
    hal_native_shadow = 1;
    uint32_t pc_c  = nf();
    hal_native_shadow = 0;
    uint64_t cyc_c = CPU.cycles - cycle0;
    m68k_t   cpu_c = CPU;

    /* Each faithful replacement is exactly one block. This keeps all
       scheduler boundaries and fixes the reference extent independently
       of the return PC supplied by the replacement. */
    if (bus) {
        busdiff = !native_bus_end();
        CPU = cpu_r;
    } else {
        rewind_ram(ram);
        CPU = cpu0;
        p = BLOCK_FN[index]();
    }
    uint64_t cyc_r = CPU.cycles - cycle0;
    native_ram_checkpoint = NULL;

    /* Registers matter as much as RAM. The first version of this checker
       compared RAM, cycles and the exit PC only, and passed on every one of
       9319 calls while the run still diverged -- because the override left
       d0-d2 holding whatever the caller had put there, and the code after the
       exit reads them. Compare the whole CPU. */
    unsigned regdiff = 0;
    if (cpu_c.pc != CPU.pc || cpu_c.usp != CPU.usp || cpu_c.ssp != CPU.ssp ||
        cpu_c.imask != CPU.imask || cpu_c.super != CPU.super ||
        cpu_c.trace != CPU.trace || cpu_c.stopped != CPU.stopped) {
        if (native_mismatches < 12)
            fprintf(stderr, "[native] %06X CPU control state differs\n", pc);
        regdiff++;
    }
    for (int r = 0; r < 8; r++) {
        if (cpu_c.d[r] != CPU.d[r] && native_mismatches < 12)
            fprintf(stderr, "[native] %06X  d%d C=%08X ROM=%08X\n", pc, r, cpu_c.d[r], CPU.d[r]);
        if (cpu_c.a[r] != CPU.a[r] && native_mismatches < 12)
            fprintf(stderr, "[native] %06X  a%d C=%08X ROM=%08X\n", pc, r, cpu_c.a[r], CPU.a[r]);
        regdiff += (cpu_c.d[r] != CPU.d[r]) + (cpu_c.a[r] != CPU.a[r]);
    }
    if (cpu_c.n != CPU.n || cpu_c.z != CPU.z || cpu_c.v != CPU.v ||
        cpu_c.c != CPU.c || cpu_c.x != CPU.x) {
        if (native_mismatches < 12)
            fprintf(stderr, "[native] %06X  flags C=%d%d%d%d%d ROM=%d%d%d%d%d\n", pc,
                    cpu_c.x, cpu_c.n, cpu_c.z, cpu_c.v, cpu_c.c,
                    CPU.x, CPU.n, CPU.z, CPU.v, CPU.c);
        regdiff++;
    }

    unsigned diffs = 0;
    unsigned first = 0;
    /* Most checks match. Count individual bad bytes only on failure. */
    const uint8_t *candidate = bus ? ram : chk_first;
    const uint8_t *reference = bus ? chk_first : ram;
    if (!same_ram(ram)) {
        /* Complete the first image for contiguous diagnostics across
         * a page boundary, even if only one page was written. */
        if (!eager_snapshot)
            for (unsigned i = 0; i < len; i += CHECK_PAGE)
                if (!(native_ram_pages & (UINT64_C(1) << (i / CHECK_PAGE))))
                    memcpy(chk_first + i, ram + i, CHECK_PAGE);
        for (size_t k = 0; k < len; k++)
            if (candidate[k] != reference[k]) { if (!diffs) first = (unsigned)k; diffs++; }
    }

    if (busdiff || diffs || regdiff || cyc_c != cyc_r || p != pc_c) {
        if (native_mismatches < 12) {
            fprintf(stderr, "[native] %06X mismatch:", pc);
            if (busdiff) fprintf(stderr, " bus events differ");
            if (p != pc_c)     fprintf(stderr, " exit C=%06X ROM=%06X", pc_c, p);
            if (cyc_c != cyc_r) fprintf(stderr, " cycles C=%llu ROM=%llu",
                                        (unsigned long long)cyc_c, (unsigned long long)cyc_r);
            if (diffs) {
                fprintf(stderr, " %u RAM bytes, first FF%04X C=%02X ROM=%02X",
                        diffs, first, candidate[first], reference[first]);
                for (size_t k = first; k < len && k < first + 0x60; k++)
                    if (candidate[k] != reference[k])
                        fprintf(stderr, "\n           FF%04X  C=%02X  ROM=%02X",
                                (unsigned)k, candidate[k], reference[k]);
            }
            fputc('\n', stderr);
        }
        native_mismatches++;
        stats->bad++;
    }
    if (bus) copy_pages(ram, chk_first);
    return p;
}
#endif

/* Run until CPU.cycles reaches `deadline`, or a PC has no block. */
uint32_t m68k_run_until(uint32_t pc, uint64_t deadline) {
    m68k_last_unknown = 0;
    while (CPU.cycles < deadline) {
        int i = find_block(pc);
        if (i < 0) {
            m68k_last_unknown = pc;
            m68k_dump_crash(pc);
            return pc;
        }
        if (m68k_profiling) m68k_profile[i]++;
        m68k_cur_block = pc;
        trail_push(pc);
        trace_block(pc);
        regs_probe(pc);
        /* Draw the map columns the cartridge leaves out, so the widescreen
           extension has something true to show. Observer only -- no cycles,
           no registers touched. Costs two compares per block when off. */
        if (pc == WS_COL_PLANE_A || pc == WS_COL_PLANE_B) {
            widescreen_note_column(pc);
            mapview_observe(pc);
        } else if (pc == WS_ROW_PLANE_A || pc == WS_ROW_PLANE_B) {
            mapview_observe(pc);   /* vertical scrolling finds the map too */
        }
        if (pc == OBJ_EMITTER) objects_predict();
        if (pc == OBJ_SAT_DMA) objects_verify();
        /* A native override replaces the recompiled block with hand-written C
           that does the same job and returns the same next PC. Looked up after
           find_block deliberately: an override must sit on a real block entry,
           and requiring the block to exist keeps that honest. */
        /* Several screens cannot be told apart from RAM or from the scene
           pointer, so they are identified by their input handler running.
           probe_any is 0 unless something claimed a slot. */
        if (probe_any)
            for (unsigned k = 0; k < PROBE_SLOTS; k++)
                if (pc == probe_pc[k]) probe_hit[k] = 1;
        native_fn nf = native_active() ? native_lookup(pc) : NULL;
#ifdef DB4A_AUDIT
        if (nf) nf = audit_native(pc, nf);
#endif
#ifdef DB4A_NATIVE_ONLY
        pc = run_native(pc, nf);
#else
#ifdef DB4A_AUDIT
        /* The audit registry admits only one-block faithful functions,
           even if recorded mouse events would enable modern scrolling. */
        bool verify = nf && native_checking();
#else
        bool verify = nf && native_checking() && native_faithful_only(pc);
#endif
        if (verify) pc = native_verify(i, nf);
        else pc = nf ? nf() : BLOCK_FN[i]();
#endif
#ifdef DB4A_AUDIT
        audit_edge(m68k_cur_block, pc);
#endif
        m68k_blocks_run++;
    }
    return pc;
}

/* Run one PAL frame, interleaving the 68000 and Z80 in small slices.
 *
 * Frame-granular scheduling is not good enough: the ROM writes a command into
 * Z80 RAM and then polls for the reply in a tight loop. If the Z80 only gets
 * to run once the 68000's whole frame is done, that poll spins for the entire
 * frame and the handshake can never complete inside it. Slicing keeps the two
 * processors in step at roughly the granularity real hardware provides.
 */
#define SLICE_CYCLES 500
/* Z80 3546893 Hz vs 68000 7600489 Hz on PAL. */

/* Who is waiting?  The vsync wait at $FD4 pushes D0 then spins at $FDA, so the
   caller's return address sits at 4(A7). Sampling it identifies the sequencer
   function that is blocked, which a PC profile alone cannot show. */
unsigned long waiter_hits[64];
uint32_t      waiter_addr[64];
unsigned      waiter_n;
int           waiter_enable;

/* DB4A_LOG_SFX: $2DDAE is the game's "play sound N" entry -- the callers push
 * the id as a long and jsr there. Logging the id at the call identifies which
 * sound any given effect is, which is otherwise guesswork. */
static void sfx_log(uint32_t pc) {
    if (pc != 0x001664u && pc != 0x00167Au) return;
    static FILE *fp; static int init;
    if (!init) { const char *p = getenv("DB4A_LOG_SFX"); fp = p ? fopen(p, "w") : NULL; init = 1; }
    if (fp) fprintf(fp, "%06X %u %u\n", pc,
                    (unsigned)m68k_read32(CPU.a[7] + 4), (unsigned)CPU.cycles);
}

static void sample_waiter(uint32_t pc) {
    if (!waiter_enable || pc != 0x000FDAu) return;
    uint32_t ret = m68k_read32(CPU.a[7] + 4);
    for (unsigned i = 0; i < waiter_n; i++)
        if (waiter_addr[i] == ret) { waiter_hits[i]++; return; }
    if (waiter_n < 64) { waiter_addr[waiter_n] = ret; waiter_hits[waiter_n] = 1; waiter_n++; }
}

uint32_t m68k_run_frame(uint32_t pc) {
    const uint64_t start = CPU.cycles;
    uint64_t deadline = start + PAL_FRAME_CYCLES;
    int z80_on = hal_z80_running();
    /* Cycle 0 of a frame is the start of active display and the VBlank
       interrupt is raised once this returns, so line L begins at
       L * PAL_FRAME_CYCLES / PAL_LINES cycles in. Scroll state is latched
       there because the game rewrites vertical scroll DURING the frame and a
       real VDP draws each line with the value in effect at that line. */
    unsigned line = 0;
    vdp_frame_start = start;
    render_frame_begin();
    while (CPU.cycles < deadline) {
        while (line < PAL_LINES) {
            uint64_t at = start + (uint64_t)line * PAL_FRAME_CYCLES / PAL_LINES;
            if (at > CPU.cycles) break;
            render_line_latch(line);
            line++;
        }
        uint64_t chunk = CPU.cycles + SLICE_CYCLES;
        /* Stop at the next line boundary so a latch is never overshot. */
        if (line < PAL_LINES) {
            uint64_t next = start + (uint64_t)line * PAL_FRAME_CYCLES / PAL_LINES;
            if (next < chunk) chunk = next;
        }
        if (chunk > deadline) chunk = deadline;
        if (chunk <= CPU.cycles) chunk = CPU.cycles + 1;   /* always advance */
        sample_waiter(pc);
        sfx_log(pc);
        /* Checked per slice rather than per block: a corrupted SP or PC stays
           corrupted, so slice granularity still catches it within 500 cycles
           while costing nothing measurable. */
        INV_CHECK(INV_SP_RANGE, IS_RAM_ADDR(CPU.a[7]), "stack pointer left RAM", CPU.a[7], pc);
        INV_CHECK(INV_SP_ALIGN, (CPU.a[7] & 1) == 0,   "stack pointer is odd",   CPU.a[7], pc);
        INV_CHECK(INV_PC_RANGE, IS_ROM_ADDR(pc),       "PC left ROM",            pc,       CPU.a[7]);
        pc = m68k_run_until(pc, chunk);
        if (m68k_last_unknown) return pc;
        /* Advance the sound chips BEFORE the Z80 runs, so it polls a current
         * chip rather than a frozen one.
         *
         * These used to be called once at the end of the frame. The Dune sound
         * driver paces itself by writing 0x15 to YM2612 register 0x27 -- start
         * Timer A, enable its flag, clear it -- and then spinning on
         * `bit 0,(hl)` until the overflow appears. With the timers only
         * advancing at a frame boundary that flag could not change while the
         * Z80 was running, so the driver burned its entire slice in the spin
         * loop and received one timer event per frame instead of the ~10000 it
         * expects. That is what made the music crawl and then stop entirely.
         */
        psg_run(CPU.cycles);
        /* NOT ym_run(CPU.cycles) here.
         *
         * The Z80 is about to execute the span that ends at CPU.cycles, so
         * running the chip to CPU.cycles first puts it AHEAD of the Z80 for
         * the whole slice. Every register write the driver makes then lands at
         * the end of the slice instead of where the Z80 actually is -- and a
         * Timer A restart that lands late overflows late. At a 500-cycle slice
         * against a ~95us timer period that is most of a period of delay per
         * restart, and the driver restarts the timer constantly.
         *
         * The chip is advanced on demand instead: z80_read and z80_write both
         * bring it to the Z80's position before answering, and the end of the
         * frame catches it up. That keeps the flag current for the driver's
         * poll -- which is what the eager call was for -- without ever running
         * the chip past the code that is driving it. */
        z80_on = hal_z80_running();
        z80_slices++; if (!z80_on) z80_slices_off++;
        if (z80_on) {
            uint64_t target = (CPU.cycles * Z80_NUM) / Z80_DEN;
            if (Z80.cycles < target) z80_run(target);
        } else {
            /* Bus held by the 68000: the Z80 is stopped, so keep its clock
               aligned rather than letting it owe a huge catch-up later. */
            Z80.cycles = (CPU.cycles * Z80_NUM) / Z80_DEN;
        }
    }
    psg_run(CPU.cycles);
    ym_run(CPU.cycles);
    /* A frame cut short (unknown PC, or a slice that ran long) can leave later
       lines unlatched; fill them so the renderer never mixes latched and live
       state within one frame. */
    while (line < PAL_LINES) { render_line_latch(line); line++; }
    return pc;
}

uint32_t m68k_run(uint32_t pc, unsigned long max_blocks) {
    m68k_blocks_run = 0;
    m68k_last_unknown = 0;
    while (m68k_blocks_run < max_blocks) {
        int i = find_block(pc);
        if (i < 0) {                       /* interpreter fallback goes here */
            m68k_last_unknown = pc;
            m68k_dump_crash(pc);
            return pc;
        }
        if (m68k_profiling) m68k_profile[i]++;
        m68k_cur_block = pc;
        trail_push(pc);
        trace_block(pc);
        regs_probe(pc);
        /* Draw the map columns the cartridge leaves out, so the widescreen
           extension has something true to show. Observer only -- no cycles,
           no registers touched. Costs two compares per block when off. */
        if (pc == WS_COL_PLANE_A || pc == WS_COL_PLANE_B) {
            widescreen_note_column(pc);
            mapview_observe(pc);
        } else if (pc == WS_ROW_PLANE_A || pc == WS_ROW_PLANE_B) {
            mapview_observe(pc);   /* vertical scrolling finds the map too */
        }
        if (pc == OBJ_EMITTER) objects_predict();
        if (pc == OBJ_SAT_DMA) objects_verify();
#ifdef DB4A_NATIVE_ONLY
        pc = run_native(pc, native_lookup(pc));
#else
        pc = BLOCK_FN[i]();
#endif
        m68k_blocks_run++;
    }
    return pc;
}
