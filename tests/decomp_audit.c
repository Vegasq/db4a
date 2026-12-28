/* Linked only into the audit build. Record the next PC before IRQ delivery. */
#include "m68k.h"
#include "script.h"
#include "native.h"
#include "unit.h"
#include <stdio.h>
#include <stdlib.h>

struct edge { uint32_t from, to; unsigned long count; };
static struct edge edges[65536];
static unsigned op[32], sub[32], query[21];
static struct {
    uint32_t base;
    unsigned counts[256];
} tables[] = { { .base = 0xfed20 }, { .base = 0xfece4 }, { .base = 0x6b998 } };
static uint32_t helper, back, tag;
static unsigned file_id;
static uint32_t command, handler;
static unsigned stream;
static FILE *out;
static unsigned long vm_hits, callback_hits;
static unsigned long unit_hits[0x100000 / 2];

/* A recording can enable mouse input partway through playback. Keep
 * the input but select the faithful cursor implementation on both
 * screens, so every audit step still corresponds to one ROM block. */
native_fn audit_native(uint32_t pc, native_fn fn) {
    if (script_vm_block(pc)) vm_hits++;
    else if (script_lookup(pc)) callback_hits++;
    else {
        fn = unit_lookup(pc);
        if (!fn) return NULL;
        if (pc / 2 >= sizeof unit_hits / sizeof *unit_hits) abort();
        unit_hits[pc / 2]++;
    }
    return fn;
}

static void finish(void) {
    extern unsigned long z80_pchist[65536];
    fprintf(out, "NATIVE %lu %lu\n", vm_hits, callback_hits);
    for (unsigned i = 0; i < sizeof unit_hits / sizeof *unit_hits; i++)
        if (unit_hits[i]) fprintf(out, "UNIT %06X %lu\n", 2 * i, unit_hits[i]);
    for (unsigned i = 0; i < 65536; i++) {
        struct edge e = edges[i];
        if (e.count) fprintf(out, "M %06X %06X %lu\n", e.from, e.to, e.count);
        if (z80_pchist[i]) fprintf(out, "Z %04X 0 %lu\n", i, z80_pchist[i]);
    }
    for (unsigned i = 0; i < 32; i++)
        fprintf(out, "SLOT %u %u %u %u\n", i, op[i], sub[i], i < 21 ? query[i] : 0);
    for (unsigned t = 0; t < sizeof tables / sizeof *tables; t++)
        for (unsigned i = 0; i < 256; i++)
            if (tables[t].counts[i])
                fprintf(out, "CALL %06X %u %06X %u\n", tables[t].base, i,
                        m68k_read32(tables[t].base + 4*i), tables[t].counts[i]);
    if (back || fclose(out)) abort();
}

void audit_edge(uint32_t src, uint32_t dst) {
    if (!out) {
        const char *path = getenv("DB4A_AUDIT_FILE");
        if (!path || !(out = fopen(path, "wb")) || atexit(finish)) abort();
    }
    unsigned k = ((src * 32771u + dst * 7331u) >> 1) & 65535;
    unsigned start = k;
    while (edges[k].count && (edges[k].from != src || edges[k].to != dst)) {
        k = (k + 1) & 65535;
        if (k == start) abort();
    }
    edges[k].from = src;
    edges[k].to = dst;
    edges[k].count++;

    if (dst == 0x16d30) {
        uint32_t sp = CPU.a[7];
        fprintf(out, "LOAD %06X %06X %06X\n", m68k_read32(sp + 4),
                m68k_read32(sp + 8), m68k_read32(sp + 12));
    }

    /* Separate command interpreter. Observe the real menu choice and
       record both sides of the indirect call, including changes to A2. */
    if (src == 0x9470)
        fprintf(out, "MENU %u\n", (uint16_t)CPU.d[3]);
    if (src == 0x418d4 && dst == 0x418f0) {
        stream = m68k_read16(CPU.a[7] + 0x3c);
        fprintf(out, "STREAM %u %06X\n", stream, CPU.d[0]);
    } else if (src == 0x418f8) {
        if (command) abort();
        command = CPU.a[2] - 2;
        handler = dst;
    } else if (dst == 0x41904 && command) {
        fprintf(out, "CMD %u %06X %06X %06X %08X\n",
                stream, command, handler, CPU.a[2], CPU.d[0]);
        command = 0;
    }

    if (src == 0x16f38) {
        unsigned i = CPU.d[4] & 31;
        if (dst != 0x16f44u + m68k_read16(0x16f44 + 2*i)) abort();
        op[i]++;
    } else if (src == 0x17270) {
        unsigned i = CPU.d[1] & 31;
        if (i >= 31 || dst != 0x172a0u + m68k_read16(0x172a0 + 2*i)) abort();
        sub[i]++;
    } else if (src == 0x171cc) {
        uint32_t ctx = CPU.a[2];
        if (m68k_read32(CPU.a[7]+4) != ctx) abort();
        uint32_t desc = m68k_read32(ctx + 4);
        script_descriptor d = script_read_descriptor(desc);
        unsigned offset = (uint16_t)CPU.d[1];
        if (offset > 1020 || offset % 4 || m68k_read32(d.callbacks + offset) != dst) abort();
        unsigned t = 0;
        while (t < sizeof tables / sizeof *tables && tables[t].base != d.callbacks) t++;
        if (t == sizeof tables / sizeof *tables) abort();
        if (!tables[t].counts[offset / 4]++)
            fprintf(out, "DESC %06X %06X %06X %06X %u %u %06X %u\n",
                    desc & 0xffffff, d.text, d.data, d.order, d.order_words,
                    d.data_words, d.callbacks, d.flag);
        if (dst == 0x4500c) {
            int i = (int8_t)m68k_read8(ctx + 11);
            unsigned which = m68k_read16(ctx + 22 + 2*i);
            query[which > 19 ? 20 : which]++;
        }
    }

    if (dst == 0x46d8 || dst == 0x4a6c) {
        if (back) abort();
        helper = dst;
        back = m68k_read32(CPU.a[7]);
        file_id = m68k_read16(CPU.a[7]+4);
        tag = m68k_read32(CPU.a[7]+6);
    } else if (back && dst == back) {
        fprintf(out, "CHUNK %06X %06X %u %08X %08X %08X\n",
                helper, back, file_id, tag, CPU.d[0], CPU.a[0]);
        back = 0;
    }
}
