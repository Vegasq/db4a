#include "game_data.h"
#include "hal.h"
#include <stdio.h>
#include <stdlib.h>

/* DMA, decompression and sound banks read consecutive bytes. Keep a
 * single immutable resource hot. A miss must not read adjacent C objects. */
static const struct game_resource *find_resource(uint32_t address) {
    static const struct game_resource *last;
    if (last && address >= last->start && address < last->end) return last;
    unsigned lo = 0, hi = game_resource_count;
    while (lo < hi) {
        unsigned mid = lo + (hi-lo)/2;
        const struct game_resource *r = &game_resources[mid];
        if (address < r->start) hi = mid;
        else if (address >= r->end) lo = mid + 1;
        else return last = r;
    }
    fprintf(stderr, "No game resource for %06X (reader %06X)\n", address, m68k_cur_block);
    exit(EXIT_FAILURE);
}

uint8_t game_data_byte(uint32_t address) {
    const struct game_resource *r = find_resource(address);
    return r->bytes[address-r->start];
}

uint16_t game_data_word(uint32_t address) {
    const struct game_resource *r = find_resource(address);
    const uint8_t *p = r->bytes + (address-r->start);
    return ((uint16_t)p[0] << 8) | (address+1 < r->end ? p[1] : game_data_byte(address+1));
}
