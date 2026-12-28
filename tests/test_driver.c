/* Exercise every discovered entry and each supported RAM patch against
 * the reference CPU, including addresses that no replay currently visits.
 * The fake bus retains writes, and reads can vary between accesses. */
#include "sound_driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t mem[65536];
static uint8_t image[6282];
static uint32_t seed = 0x4567ab89;
static unsigned reads, writes;
static unsigned bank, shifts;
static bool banking;

static uint8_t pattern(unsigned address) {
    return address ^ (address >> 8) ^ (address >> 16);
}

static unsigned sample(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

uint8_t z80_read(uint16_t addr) {
    reads++;
    if (banking && addr >= 0x8000)
        return pattern((bank << 15) | (addr & 0x7fff));
    if (addr >= 0x4000 && addr < 0x6000) return sample();
    return mem[addr];
}

void z80_write(uint16_t addr, uint8_t value) {
    writes++;
    if (banking && addr == 0x6000) {
        bank = (bank >> 1) | ((value & 1) << 8);
        shifts++;
        return;
    }
    mem[addr] = value;
}

uint8_t z80_in(uint16_t port) { (void)port; abort(); }
void z80_out(uint16_t port, uint8_t value) { (void)port; (void)value; abort(); }

static void prepare(unsigned pc, unsigned i) {
    Z80 = (z80_t){
        .a=i, .f=i, .b=sample(), .c=sample(), .d=sample(), .e=sample(),
        .h=sample(), .l=sample(), .a_=sample(), .f_=sample(), .b_=sample(),
        .c_=sample(), .d_=sample(), .e_=sample(), .h_=sample(), .l_=sample(),
        .ix=sample(), .iy=sample(), .sp=sample(), .pc=pc,
        .i=sample(), .r=255-i, .iff1=i&1, .iff2=i&2, .im=i%3,
        .cycles=((uint64_t)sample()<<32) | sample(), .irq_line=i&4, .irq_until=sample()
    };
    if (i < 4) {
        Z80.b = Z80.h = Z80.d = 0;
        Z80.e = Z80.l = Z80.c = i;
        Z80.sp = i;
        Z80.ix = Z80.iy = i ? 0x4000 : 0xffff;
    } else if (i > 251) {
        Z80.b = Z80.h = Z80.l = Z80.d = Z80.e = 255;
        Z80.c = i;
        Z80.sp = 0xffff;
        Z80.ix = Z80.iy = 0xffff;
    }
}

/* A complete clear is interrupted during actual boot. Test the rest too,
 * including the self-written JP (HL) and register restoration. */
static void clear_ram(const uint8_t *program) {
    memset(mem, 0xa5, sizeof mem);
    memcpy(mem, program, 38);
    Z80 = (z80_t){0};
    z80_reset();
    unsigned n = 0;
    while (Z80.pc != 0x25 && ++n < 9000) sound_driver_check();
    if (Z80.pc != 0x25 || mem[0] != 0xe9) abort();
    for (int i = 38; i < 8192; ++i) if (mem[i]) abort();
    for (int i = 0; i < 3; ++i) {
        if (sound_driver_check() != 4 || Z80.pc != 0) abort();
    }
}

static void setup(unsigned pc) {
    memset(mem, 0, sizeof mem);
    memcpy(mem, image, sizeof image);
    mem[0x2b7] = 0xc9;   /* no active DAC */
    Z80 = (z80_t){ .pc=pc, .sp=0x1b1e, .ix=0xbaad };
    mem[Z80.sp] = 0xad;
    mem[Z80.sp+1] = 0xde;
}

static void run_until(unsigned target) {
    for (unsigned i = 0; Z80.pc != target; ++i) {
        if (i == 10000) {
            fprintf(stderr, "did not reach %04X, stuck at %04X\n", target, Z80.pc);
            abort();
        }
        sound_driver_check();
    }
}

static void commands(void) {
    /* Command 1B writes a status byte. Cross the ring boundary at FF,
     * at the selector and at either parameter, then cover all other heads. */
    uint8_t command[] = {0xff, 0x1b, 7, 0xab};
    for (unsigned i = 0; i < 64; ++i) {
        setup(0x0950);
        mem[0x37] = i;
        mem[0x36] = (i+4) & 63;
        for (unsigned j = 0; j < 4; ++j)
            mem[0x1b40+((i+j) & 63)] = command[j];
        run_until(0x08f7);
        if (mem[0x1b29] != 0xab || mem[0x37] != mem[0x36] || Z80.sp != 0x1b1e) abort();
    }
    /* The empty reader must yield to the sample services until the 68k
     * publishes a byte by moving the write index. */
    setup(0x01d1);
    run_until(0x01e1);
    sound_driver_check();
    if (Z80.pc != 0x01d3) abort();
    mem[0x1b40] = 0x42;
    mem[0x36] = 1;
    run_until(0xdead);
    if (Z80.a != 0x42 || mem[0x37] != 1) abort();
}

static void bank_tests(void) {
    unsigned starts[] = {0, 0x7f90, 0x7ffa, 0x7fff, 0x8000, 0x12ffff, 0xffffff};
    unsigned lengths[] = {1, 2, 6, 7, 12, 32, 127, 128, 255};
    banking = true;
    for (unsigned i = 0; i < sizeof starts / sizeof *starts; ++i) {
        for (unsigned j = 0; j < sizeof lengths / sizeof *lengths; ++j) {
            unsigned from = starts[i], n = lengths[j];
            setup(0x01f9);
            bank = 0x1ff;
            shifts = 0;
            Z80.a = from >> 16;
            Z80.h = from >> 8;
            Z80.l = from;
            Z80.d = 0x1d;
            Z80.c = n;
            mem[0x1b20] = 1;
            run_until(n > 6 && (from & 0x7fff) <= 0x7ff9 ? 0x0291 : 0x02a4);
            if (mem[0x1b21] & 1) abort();
            mem[0x1b20] = 0;
            run_until(0xdead);
            if (shifts != ((from & 0x7fff)+n > 32768 ? 18u : 9u) ||
                Z80.ix != 0xbaad || Z80.sp != 0x1b20 || mem[0x1b21] & 1) abort();
            for (unsigned k = 0; k < n; ++k)
                if (mem[0x1d00+k] != pattern((from+k) & 0xffffff)) abort();
        }
    }
    banking = false;
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    FILE *rom = fopen(argv[2], "rb");
    if (!rom || fseek(rom, 0x294e, SEEK_SET) || fread(image, 1, sizeof image, rom) != sizeof image)
        return 2;
    fclose(rom);
    FILE *input = fopen(argv[1], "r");
    if (!input) { perror(argv[1]); return 1; }
    char row[100];
    if (!fgets(row, sizeof row, input)) return 2;
    sound_driver_init(mem);
    unsigned cases = 0, clear = 0, driver = 0;
    uint8_t program[38] = {0};
    for (int a = 0; a < 65536; ++a) mem[a] = sample();
    while (fgets(row, sizeof row, input)) {
        char name[16], code[9];
        unsigned pc;
        if (sscanf(row, "%15[^,],%x,%8[0-9a-f]", name, &pc, code) != 3 ||
            pc >= 8192 || strlen(code) % 2) return 2;
        bool boot = !strcmp(name, "clear");
        if (boot) clear++;
        else if (!strcmp(name, "driver")) driver++;
        else return 2;
        unsigned n = strlen(code)/2;
        uint8_t op[4];
        for (unsigned j = 0; j < n; ++j) {
            unsigned v;
            if (sscanf(code+2*j, "%2x", &v) != 1) return 2;
            op[j] = v;
        }
        if (boot) {
            if (pc+n > sizeof program) return 2;
            if (pc || op[0] == 0xaf) memcpy(program+pc, op, n);
        }
        for (unsigned i = 0; i < 256; ++i) {
            prepare(pc, i);
            mem[0] = boot ? 0xaf : 0xf3;
            memcpy(mem+pc, op, n);
            if (pc == 0x15f9 || pc == 0x1616) mem[pc+2] = i;
            reads = writes = 0;
            sound_driver_check();
            if (reads < n) abort();
            cases++;
        }
    }
    fclose(input);
    if (clear != 26 || driver != 2556) {
        fprintf(stderr, "unexpected program forms %u/%u\n", clear, driver);
        return 1;
    }
    clear_ram(program);
    commands();
    bank_tests();
    printf("driver: %u cases across %u boot and %u driver forms, full RAM clear, queue and banks passed\n",
           cases, clear, driver);
    return 0;
}
