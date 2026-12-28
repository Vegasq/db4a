/* Only linked into the standalone cartridge read audit. Keep the first
 * observed reader for each byte. The boot checksum would cover every
 * byte from $200 on, so measure its accesses separately. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { SIZE = 1 << 20 };
static uint32_t first[SIZE];
static unsigned long long count[SIZE], checksum;

static void finish(void) {
    const char *path = getenv("DB4A_ASSET_LOG");
    FILE *out = path ? fopen(path, "w") : NULL;
    if (!out) abort();
    fprintf(out, "address,reader,visits\n");
    for (unsigned i = 0; i < SIZE; ++i)
        if (count[i]) fprintf(out, "%06X,%06X,%llu\n", i, first[i], count[i]);
    if (ferror(out) || fclose(out)) abort();
    fprintf(stderr, "Cartridge audit excluded %llu checksum bytes\n", checksum);
}

void asset_read(uint32_t pc, uint32_t address, unsigned bytes) {
    static int started;
    if (!started) {
        if (!getenv("DB4A_ASSET_LOG") || atexit(finish)) abort();
        started = 1;
    }
    if (address + bytes > SIZE) abort();
    if (pc == 0x293c) {
        checksum += bytes;
        return;
    }
    for (unsigned i = address; i < address + bytes; ++i)
        if (!count[i]++) first[i] = pc;
}
