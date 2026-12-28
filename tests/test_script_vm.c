/* Walk each EMC operation a block at a time with the independent reference
 * checker enabled. No scheduled replay reaches every expression handler. */
#include "hal.h"
#include "m68k.h"
#include "native.h"
#include "script.h"
#include "unit.h"
#include "fixture_edges.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

enum {
    CTX = 0xff4000, DESC = 0xff4800, DATA = 0xff5000, ORDR = 0xff5200,
    TABLE = 0xff5800, SP = 0xff9000, BACK = 0x1234, CALLBACK = 0x1108a,
    FIRST = 0x16e78, LAST = 0x173e8
};
static unsigned char hit[LAST - FIRST + 1];
static unsigned steps;
static unsigned char rom[1024 * 1024];
static unsigned expected_slot, expected_target, dispatched;

static void prepare(uint32_t ctx) {
    hal_reset_ram();
    CPU = (m68k_t){ .super = true, .imask = 3, .cycles = 500,
                    .x = 1, .c = 1, .v = 1, .usp = 0xfff000, .ssp = SP };
    for (int i = 0; i < 8; i++) {
        CPU.d[i] = 0xdead8880u + i;
        CPU.a[i] = 0xffb000u + i * 4;
    }
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    m68k_write32(SP + 4, ctx);
    m68k_write32(CTX, DATA);
    m68k_write32(CTX + 4, DESC);
    m68k_write16(CTX + 8, 0x789a);
    m68k_write8(CTX + 10, 12);
    m68k_write8(CTX + 11, 9);
    m68k_write8(CTX + 52, 1);
    m68k_write32(DESC + 4, DATA);
    m68k_write32(DESC + 8, ORDR);
    m68k_write32(DESC + 16, TABLE);
    m68k_write32(TABLE + 4 * 255, CALLBACK);
    m68k_write16(ORDR + 4, 7);
    expected_slot = 255;
    expected_target = CALLBACK;
}

static uint32_t callback(uint32_t pc) {
    assert(pc == expected_target);
    assert(m68k_read32(CPU.a[7]) == 0x171e2);
    assert(m68k_read32(CPU.a[7] + 4) == CTX);
    assert((uint16_t)CPU.d[1] == 4 * expected_slot);
    dispatched++;
    /* Exercise the actual native leaves. Other callbacks would need the
       world state of a running mission, so supply only their ABI result. */
    if (script_lookup(pc) && expected_slot != 255) {
        steps++;
        uint32_t ret = fixture_step(pc);
        assert(ret == 0x171e2 && !native_mismatches);
        return ret;
    }
    CPU.d[0] = 0x12345678;
    CPU.a[7] += 4;
    return 0x171e2;
}

static void run(uint32_t pc) {
    unsigned guard = 0;
    while (pc != BACK) {
        assert(++guard < 32 && pc >= FIRST && pc <= LAST);
        assert(native_lookup(pc) == script_vm_step);
        hit[pc - FIRST] = 1;
        steps++;
        uint32_t start = pc;
        pc = fixture_step(pc);
        assert(!native_mismatches && !m68k_last_unknown);
        if (start == 0x171cc) pc = callback(pc);
    }
    assert(CPU.a[7] == SP + 4);
    assert(CPU.d[3] == 0xdead8883 && CPU.d[4] == 0xdead8884 && CPU.a[2] == 0xffb008);
}

static void callback_tests(const char *path) {
    FILE *f = fopen(path, "r");
    assert(f);
    unsigned file, ip, table, slot, target, rows = 0, slots = 0;
    unsigned char seen[5][256] = {{0}};
    /* Table indices can share an address, including across files.
     * Check registration even for slots absent from all six replays.
     * Only valid block starts may be passed to the range lookups. */
    unsigned targets[79];
    unsigned entries = 0;
    dispatched = 0;
    while (fscanf(f, "%x%x%x%x%x", &file, &ip, &table, &slot, &target) == 5) {
        assert((file == 1 || file == 3 || file == 4) && slot < 256);
        unsigned i = 0;
        while (i < entries && targets[i] != target) ++i;
        if (i == entries) {
            unsigned block = 0;
            while (block < BLOCK_COUNT && BLOCK_ADDR[block] != target) ++block;
            assert(block < BLOCK_COUNT);
            native_fn leaf = script_lookup(target), gameplay = unit_lookup(target);
            assert(!script_vm_block(target) && (leaf != NULL) != (gameplay != NULL));
            assert(native_lookup(target) == (leaf ? leaf : gameplay));
            assert(entries < sizeof targets / sizeof *targets);
            targets[entries++] = target;
        }
        if (!seen[file][slot]) slots++;
        seen[file][slot] = 1;
        rows++;
        prepare(CTX);
        m68k_write32(CTX, ip);
        m68k_write32(DESC + 16, table);
        m68k_write32(0xffd5ac, 0xff6000);
        m68k_write32(0xffdca8, 0xff6100);
        m68k_write16(0xff605c, 0x1abc);
        m68k_write16(0xff6104, 0x2def);
        m68k_write16(0xff6106, 0x3456);
        m68k_write16(0xff611a, 0x8888);
        expected_target = target;
        expected_slot = slot;
        run(0x16ef0);
        assert(CPU.d[0] == 1 && dispatched == rows);
    }
    assert(feof(f) && rows == 673 && slots == 79 && entries == 76);
    fclose(f);
    printf("EMC: %u callback instructions, %u table slots, %u native entries\n", rows, slots, entries);
}

static void leaf_tests(void) {
    static const uint32_t pcs[] = {
        0xc652, 0x2e520, 0x2e52c, 0x2e538, 0x45f82, 0x446c4, 0x112ee, 0x45a88
    };
    static const uint16_t values[] = {0, 1, 0x7fff, 0x8000, 0xffff};
    for (unsigned i = 0; i < sizeof pcs / sizeof *pcs; i++) {
        assert(script_lookup(pcs[i]));
        for (unsigned j = 0; j < sizeof values / sizeof *values; j++) {
            prepare(CTX);
            CPU.x = j & 1;
            uint32_t object = 0xffff6000;
            m68k_write32(0xffd5ac, object);
            m68k_write32(0xffdca8, object);
            if (i < 4) {
                static const unsigned offsets[] = {0x5c, 4, 6, 0x1a};
                m68k_write16(object + offsets[i], values[j]);
            }
            steps++;
            assert(fixture_step(pcs[i]) == BACK);
            assert(!native_mismatches && CPU.x == (j & 1));
            if (i < 4) {
                assert(CPU.a[0] == object && CPU.d[0] == (0xdead0000u | values[j]));
            } else {
                assert(CPU.d[0] == (i == 7 ? 0xdead8880u : 0));
            }
        }
    }
}

static void instruction(uint16_t header, uint16_t argument, uint16_t left, uint16_t right) {
    prepare(CTX);
    m68k_write16(DATA, header);
    m68k_write16(DATA + 2, argument);
    m68k_write16(CTX + 22 + 2 * 9, right);
    m68k_write16(CTX + 22 + 2 * 10, left);
    run(0x16ef0);
}

static void context_tests(void) {
    for (int i = 0; i < 4; i++) {
        prepare(0);
        run((uint32_t[]){0x16e78, 0x16e9c, 0x16edc, 0x16ef0}[i]);
        assert(CPU.d[0] == 0);
    }
    prepare(CTX);
    m68k_write32(SP + 8, DESC);
    run(0x16e78);
    assert(!m68k_read32(CTX) && m68k_read32(CTX + 4) == DESC);
    assert(m68k_read16(CTX + 10) == 0x110f && !m68k_read8(CTX + 52));
    prepare(CTX);
    m68k_write16(SP + 8, 2);
    run(0x16e9c);
    assert(m68k_read32(CTX) == DATA + 14);
    prepare(CTX);
    run(0x16edc);
    assert(CPU.d[0] == 1);
    prepare(CTX);
    m68k_write32(CTX, 0);
    run(0x16ef0);
    assert(CPU.d[0] == 0);
    prepare(CTX);
    m68k_write32(CTX + 4, 0);
    run(0x16e9c);
    assert(CPU.d[0] == 0);
}

static void expression_tests(void) {
    static const uint16_t values[] = {0, 1, 2, 15, 16, 31, 63, 64, 0x7fff, 0x8000, 0xfffe, 0xffff};
    const unsigned count = sizeof values / sizeof *values;
    for (unsigned op = 0; op < 4; op++)
        for (unsigned i = 0; i < count; i++)
            instruction(0x5000 | op, 0, 0, values[i]);
    for (unsigned op = 0; op <= 30; op++) {
        for (unsigned i = 0; i < count; i++) {
            for (unsigned j = 0; j < count; j++) {
                if ((op == 11 || op == 16) && !values[j]) continue;
                instruction(0x5100 | op, 0, values[i], values[j]);
                assert(CPU.d[0] == (op < 18));
                if (op >= 18) assert(m68k_read32(CTX) == 0);
            }
        }
    }
    /* Preserve the bad selector's real exit without executing it. */
    prepare(CTX);
    CPU.a[2] = CTX;
    CPU.d[1] = 31;
    assert(fixture_step(0x17270) == 0x1e2a0);
    steps++;
}

static void operand_tests(void) {
    for (unsigned op = 0; op < 32; op++) {
        if (op == 14 || op == 16 || op == 17) continue;
        for (unsigned i = 0; i < 3; i++)
            instruction(0x4000 | (op << 8) | i, 0, 0x5555, i);
    }
    instruction(0x8007, 0, 0, 0);
    assert(m68k_read32(CTX) == DATA + 14);
    instruction(0x4eff, 0, 0, 0);
    assert(m68k_read16(CTX + 8) == 0x5678);
    instruction(0x6380, 0, 0, 0);
    assert(m68k_read16(CTX + 22 + 2 * 8) == 0xff80);
    instruction(0x2300, 0xcafe, 0, 0);
    assert(m68k_read16(CTX + 22 + 2 * 8) == 0xcafe);
    instruction(0x0300, 0, 0, 0);
    assert(m68k_read16(CTX + 22 + 2 * 8) == 0);
    for (unsigned op = 5; op <= 11; op++) {
        if (op == 8) continue;
        instruction(0x2000 | (op << 8), 0xff81, 0x4000, 0xaaaa);
    }
    prepare(CTX);
    m68k_write32(DESC + 4, DATA + 5);
    m68k_write16(DATA, 0x4201);
    run(0x16ef0);
    for (unsigned i = 0; i < 2; i++) {
        prepare(CTX);
        m68k_write8(CTX + 11, 15);
        m68k_write16(DATA, i ? 0x4801 : 0x5200);
        run(0x16ef0);
        assert(!CPU.d[0] && !m68k_read32(CTX));
    }
}

int main(int argc, char **argv) {
    assert(argc == 3 && native_checking());
    FILE *f = fopen(argv[1], "rb");
    assert(f && fread(rom, 1, sizeof rom, f) == sizeof rom);
    fclose(f);
    hal_set_rom(rom, sizeof rom);
    context_tests();
    expression_tests();
    operand_tests();
    callback_tests(argv[2]);
    leaf_tests();
    unsigned blocks = 0;
    for (unsigned i = 0; i < BLOCK_COUNT; i++) {
        uint32_t pc = BLOCK_ADDR[i];
        if (pc < FIRST || pc > LAST) continue;
        if (!hit[pc - FIRST]) fprintf(stderr, "untested EMC block %06X\n", pc);
        assert(hit[pc - FIRST]);
        blocks++;
    }
    assert(blocks == 108 && !native_mismatches && native_checks == steps);
    fixture_dump();
    printf("EMC: %u distinct blocks, %u checked steps\n", blocks, steps);
    return 0;
}
