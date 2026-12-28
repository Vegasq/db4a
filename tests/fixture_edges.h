/* The game never calls these hooks. Record the next PC returned by the
 * checked block, before the fixture can stub a callee or inject VBlank.
 * A hit here is evidence for that step only, separate from replay hits. */
#ifndef DB4A_FIXTURE_EDGES_H
#define DB4A_FIXTURE_EDGES_H
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

enum { EDGE_BUCKETS = 65536 };
static struct { uint32_t from, to, count; } fixture_edges[EDGE_BUCKETS];

static uint32_t fixture_step(uint32_t pc) {
    uint32_t next = m68k_run_until(pc, CPU.cycles + 1);
    unsigned key = (pc * 2654435761u + next * 2246822519u) >> 16;
    for (unsigned i = 0; i < EDGE_BUCKETS; ++i) {
        unsigned k = (key + i) & (EDGE_BUCKETS - 1);
        if (!fixture_edges[k].count) {
            fixture_edges[k].from = pc;
            fixture_edges[k].to = next;
        }
        if (fixture_edges[k].from == pc && fixture_edges[k].to == next) {
            ++fixture_edges[k].count;
            return next;
        }
    }
    abort();
}

static void fixture_dump(void) {
    const char *path = getenv("DB4A_TEST_EDGES");
    if (!path) return;
    FILE *out = fopen(path, "w");
    assert(out);
    uint64_t total = 0;
    for (unsigned k = 0; k < EDGE_BUCKETS; ++k) {
        if (!fixture_edges[k].count) continue;
        assert(fprintf(out, "%06X %06X %u\n", fixture_edges[k].from, fixture_edges[k].to,
                       fixture_edges[k].count) > 0);
        total += fixture_edges[k].count;
    }
    assert(total == native_checks && !fclose(out));
}
#endif
