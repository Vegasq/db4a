/* Whole-machine save states.
 *
 * Every component already keeps its state in one contiguous block, so this is
 * a header plus those blocks written back to back. Each block records its size
 * in the file, and loading checks them: a state written by a build whose
 * structs differ is refused rather than loaded into the wrong layout, which
 * would corrupt the machine in ways that look like emulation bugs.
 *
 * The 68000 PC is passed in and out separately because it lives in the dispatch
 * loop's local variable rather than in the CPU struct.
 */
#include "savestate.h"
#include "skirmish.h"
#include "battle.h"
#include "hal.h"
#include "input.h"
#include "m68k.h"
#include "vdp.h"
#include "z80.h"
#include "psg.h"
#include "ym2612.h"
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

void *hal_z80_ram_state(size_t *len);
size_t hal_z80_bus_size(void);
void hal_z80_bus_save(void *p);
void hal_z80_bus_load(const void *p);
void *psg_state(size_t *len);
void *ym_state(size_t *len);

#define SS_MAGIC   0x41344244u        /* "DB4A" little-endian */
#define SS_VERSION 2u
#define SS_SKIRMISH 3u

typedef struct {
    uint32_t magic, version, pc;
    uint32_t frame;        /* when it was taken: a resumed run must line up
                              with input replay and anything else counting
                              frames, or it silently diverges */
    uint32_t n_blocks;
} ss_header;

/* Anything whose size differs from the running build means the state was
   written by a different binary, so sizes are the compatibility check. */
static int put(FILE *f, const void *p, size_t n) {
    uint32_t sz = (uint32_t)n;
    return fwrite(&sz, 4, 1, f) == 1 && fwrite(p, 1, n, f) == n;
}

static int get(FILE *f, void *p, size_t n) {
    uint32_t sz = 0;
    if (fread(&sz, 4, 1, f) != 1 || sz != (uint32_t)n) return 0;
    return fread(p, 1, n, f) == n;
}

int savestate_write(const char *path, uint32_t pc, uint32_t frame) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    int result = savestate_stream(f, pc, frame);
    if (fclose(f)) result = -1;
    if (result) remove(path);
    return result;
}

int savestate_stream(FILE *f, uint32_t pc, uint32_t frame) {
    struct battle_state selection;
    size_t selection_size = battle_save(&selection);
    ss_header h = { SS_MAGIC, skirmish.active ? SS_SKIRMISH : SS_VERSION,
                    pc, frame, 7 + (selection_size != 0) + skirmish.active };
    int ok = fwrite(&h, sizeof h, 1, f) == 1;

    size_t n;
    void *p;
    uint8_t bus[64];

    ok &= put(f, &CPU, sizeof CPU);
    p = hal_ram_state(&n);      ok &= put(f, p, n);
    ok &= put(f, &VDP, sizeof VDP);
    ok &= put(f, &Z80, sizeof Z80);
    p = hal_z80_ram_state(&n);  ok &= put(f, p, n);
    hal_z80_bus_save(bus);      ok &= put(f, bus, hal_z80_bus_size());
    p = psg_state(&n);          ok &= put(f, p, n);
    p = ym_state(&n);           ok &= put(f, p, n);
    if (selection_size) ok &= put(f, &selection, selection_size);
    if (skirmish.active) ok &= put(f, &skirmish, sizeof skirmish);

    return ok ? 0 : -1;
}

int savestate_read(const char *path, uint32_t *pc, uint32_t *frame) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    ss_header h;
    if (fread(&h, sizeof h, 1, f) != 1 ||
        h.magic != SS_MAGIC || (h.version != SS_VERSION && h.version != SS_SKIRMISH) ||
        (h.version == SS_VERSION ? (h.n_blocks != 7 && h.n_blocks != 8)
                                 : (h.n_blocks != 8 && h.n_blocks != 9))) {
        fclose(f);
        return -2;                       /* not ours, or a different version */
    }

    /* Stage every block before touching the live mission. Version 2 counts
       the two Z80 memory/bus records as one in the header. */
    size_t ram_n, zram_n, psg_n, ym_n;
    void *ram = hal_ram_state(&ram_n), *zram = hal_z80_ram_state(&zram_n);
    void *psg = psg_state(&psg_n), *ym = ym_state(&ym_n);
    uint8_t bus[64];
    struct block { void *dest; size_t size; } blocks[] = {
        {&CPU, sizeof CPU}, {ram, ram_n}, {&VDP, sizeof VDP}, {&Z80, sizeof Z80},
        {zram, zram_n}, {bus, hal_z80_bus_size()}, {psg, psg_n}, {ym, ym_n}
    };
    size_t bytes = 0;
    for (size_t i = 0; i < sizeof blocks / sizeof *blocks; i++) bytes += blocks[i].size;
    uint8_t *data = malloc(bytes);
    if (!data) { fclose(f); return -1; }
    int ok = 1;
    size_t offset = 0;
    for (size_t i = 0; ok && i < sizeof blocks / sizeof *blocks; i++) {
        ok = get(f, data + offset, blocks[i].size);
        offset += blocks[i].size;
    }
    struct battle_state selection = {0};
    int selected = h.n_blocks == (h.version == SS_VERSION ? 8 : 9);
    if (ok && selected) {
        /* Old selections end immediately before the control groups. */
        uint32_t size;
        ok = fread(&size, sizeof size, 1, f) == 1 &&
             (size == offsetof(struct battle_state, controls) || size == sizeof selection) &&
             fread(&selection, 1, size, f) == size && battle_valid(&selection);
    }
    struct skirmish_config match = {0};
    if (ok && h.version == SS_SKIRMISH)
        ok = get(f, &match, sizeof match) && match.active == 1 && match.result <= 2 &&
             skirmish_valid(match.map, match.player, match.enemy);
    fclose(f);
    if (!ok) { free(data); return -3; }
    offset = 0;
    for (size_t i = 0; i < sizeof blocks / sizeof *blocks; i++) {
        memcpy(blocks[i].dest, data + offset, blocks[i].size);
        offset += blocks[i].size;
    }
    free(data);
    skirmish = match;
    hal_z80_bus_load(bus);
    battle_load(selected ? &selection : NULL);
    /* Version 2 omits controller I/O. Boot sets both TH pins to output
       in the same block as the width word, and every poll returns them
       high. A fresh process otherwise cannot read A or Start after load. */
    pad_restore_ports(m68k_read16(0xffe00a) == 320);
    *pc = h.pc;
    if (frame) *frame = h.frame;
    return 0;
}
