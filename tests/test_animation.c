/* Exercise both interpretations of the shared 16-byte nodes. */
#include "unit_fixture.h"

enum {
    FREE = 0xffd2f8, TILES = 0xffd2fa, EFFECTS = 0xffd2fc, HEAD = 0xc8c8,
    STEP = 0xfffffe, HOME = 17*64 + 10, CELL = MAP_CELLS + 4*HOME,
    TILE_TICK = 0xb1c2, SPRITE_TICK = 0xb224, REMOVE = 0xb2ba, DROP = 0xb326
};

static void init(void) {
    prepare();
    init_sprites();
    run(0xb064);
}

static uint32_t tile(unsigned id, unsigned position, unsigned size) {
    m68k_write16(SP + 8, position);
    m68k_write16(SP + 10, size);
    m68k_write16(SP + 12, 2);
    words(0xae58, id, 0);
    return sx16(m68k_read16(TILES));
}

static uint32_t effect(unsigned id) {
    m68k_write16(SP + 4, id);
    m68k_write32(SP + 6, 0x11800a80);
    m68k_write16(SP + 10, 1);
    run(0xaeda);
    return CPU.a[0];
}

static void drop(uint32_t node) {
    CPU.a[0] = node;
    run(DROP);
}

static void tile_pool(void) {
    init();
    assert(!m68k_read16(TILES) && !m68k_read16(EFFECTS));
    for (int i = 0; i < 163; ++i) {
        uint32_t addr = sx16(HEAD + 16*i);
        assert(m68k_read16(addr + 12) == (i ? HEAD + 16*(i-1) : 0));
        assert(m68k_read16(addr + 14) == (i == 162 ? 0 : HEAD + 16*(i+1)));
    }
    for (int i = 0; i < 163; ++i) assert(tile(0, HOME+i, 0) == sx16(HEAD + 16*i));
    assert(!m68k_read16(FREE));
    assert(tile(0, HOME+163, 0) == sx16(HEAD + 16*162));
    words(REMOVE, HOME+1, 0);
    assert(m68k_read16(FREE) == HEAD + 16 && m68k_read16(sx16(HEAD) + 12) == HEAD + 32);
    words(REMOVE, HOME, 0);
    assert(m68k_read16(sx16(HEAD) + 14) == HEAD + 16 && m68k_read16(FREE) == HEAD);
    words(REMOVE, HOME+162, 0);
    assert(m68k_read16(TILES) == HEAD + 16*161);

    init();
    run(TILE_TICK);
    for (int i = 0; i < 4; ++i) {
        m68k_write16(STEP, 10);
        run(TILE_TICK);
        assert(m68k_read16(0xffd300) == (1 - i + 3) % 3);
        assert(m68k_read16(0xffd304) == (1 - i + 3) % 3);
        assert(m68k_read16(0xffe2ac) == 40*(i + 2));
    }
    m68k_write16(CELL, 0x4200);
    m68k_write16(CELL + 4, 0x2600);
    m68k_write16(CELL + 4*64, 0x8200);
    uint32_t node = tile(11, HOME, 3);
    assert(m68k_read16(CELL) == 318 && m68k_read16(CELL + 4) == 319);
    assert(m68k_read16(CELL + 4*64) == 0x8200 + 320);
    assert(m68k_read16(node + 8) == 90);
    m68k_write16(STEP, 1);
    run(TILE_TICK);
    assert(m68k_read16(node + 8) == 89);
    m68k_write16(STEP, 0);
    run(TILE_TICK);
    assert(m68k_read16(node + 8) == 5 && m68k_read16(CELL) == 210);

    m68k_write16(node + 6, 3);
    m68k_write16(CELL, 0x832a);
    CPU.a[0] = node;
    run(0xb0a4);
    assert(m68k_read16(CELL) == 0x072a);

    assert(tile(27, HOME, 0) == node);
    assert(tile(35, HOME + 1, 0) == node + 16);
    run(TILE_TICK);
    assert(m68k_read16(node + 6) == 276 && m68k_read16(node + 8) == 1);
    run(TILE_TICK);
    assert(!m68k_read16(TILES));
}

static void sprite_pool(void) {
    init();
    run(SPRITE_TICK);
    drop(0);
    m68k_write16(FREE, 0);
    assert(!effect(0));
    init();
    /* Sequence 12 has a negative first duration. D0 still carries
     * the unsigned low word of the free head. */
    assert(effect(12) == HEAD && !m68k_read16(EFFECTS));
    assert(!effect(0) && m68k_read16(EFFECTS) == HEAD);
    uint32_t first = sx16(HEAD);
    assert(m68k_read32(first) == 0x11800a80);
    uint32_t second = effect(1), third = effect(2);
    assert(second == first + 16 && third == first + 32);
    drop(first + 48);
    assert(m68k_read16(EFFECTS) == HEAD + 32);
    drop(second);
    assert(m68k_read16(third + 14) == HEAD && m68k_read16(first + 12) == HEAD + 32);
    m68k_write16(FREE, 0);
    drop(first);
    assert(!m68k_read16(third + 14) && m68k_read16(FREE) == HEAD);
    drop(third);
    assert(!m68k_read16(EFFECTS));

    init();
    effect(0);
    effect(1);
    effect(2);
    m68k_write32(second, 0x11ff0bed);
    m68k_write32(first, 0x11020a19);
    m68k_write32(SP + 4, 0x11800a80);
    run(0xb750);
    assert(m68k_read16(EFFECTS) == HEAD + 16 && !m68k_read32(second + 12));
    m68k_write32(SP + 4, 0x11800b80);
    run(0xb750);
    assert(!m68k_read16(EFFECTS));

    init();
    effect(1);
    m68k_write32(SP + 4, 0);
    run(0xaf64);
    m68k_write32(SP + 4, first);
    m68k_write16(SP + 8, 12);
    run(0xaf64);
    assert(m68k_read16(first + 10) == 12);
    m68k_write16(STEP, 1);
    run(SPRITE_TICK);
    assert(m68k_read16(first + 10) == 11);
    m68k_write16(STEP, 0);
    uint16_t old = m68k_read16(first + 6);
    run(SPRITE_TICK);
    /* The just-released sprite is first on the free list again. */
    assert(m68k_read16(first + 6) == old && m68k_read16(first + 10) == 10);
    assert(m68k_read32(sx16(old) + 8) == m68k_read32(0x60e84 + 154*8 + 4));
    m68k_write16(first + 6, 0);
    run(SPRITE_TICK);
    run(SPRITE_TICK);
    assert(!m68k_read16(EFFECTS));

    /* Force two distinct termination paths using a RAM frame pair. */
    for (int i = 0; i < 2; ++i) {
        init();
        effect(0);
        effect(0);
        m68k_write16(first + 4, 0x00ff);
        m68k_write16(first + 8, 0x7400);
        m68k_write16(0xff7400, 0xffff);
        m68k_write16(0xff7402, i ? 1 : 0);
        run(SPRITE_TICK);
        assert(!m68k_read16(EFFECTS));
    }
}

static void transfer_queue(void) {
    enum { QUEUE = 0xffe02a, HEAD_PTR = 0xffe2aa, TAIL_PTR = 0xffe2ac, READY = 0xffe2b2 };
    prepare();
    m68k_write8(READY, 0x5a);
    CPU.d[0] = 2;
    CPU.d[1] = 0x60000008;
    CPU.a[0] = 0xab12fffa;
    run(0x38e);
    assert(m68k_read16(TAIL_PTR) == 20 && m68k_read8(READY) == 0x5a);
    assert(m68k_read16(QUEUE) == 2 && m68k_read32(QUEUE + 2) == 0x12fffa);
    assert(m68k_read32(QUEUE + 6) == 0x60000003);
    assert(m68k_read32(QUEUE + 12) == 0x130000 && m68k_read32(QUEUE + 16) == 0x60060005);
    CPU.d[0] = 0x300;
    CPU.d[1] = 0x20000004;
    CPU.a[0] = 0x12fffc;
    run(0x38e);
    assert(m68k_read16(TAIL_PTR) == 30 && m68k_read32(QUEUE + 26) == 0x20000004);
    CPU.d[0] = 2;
    CPU.d[1] = 2;
    run(0x38e);
    assert(m68k_read16(TAIL_PTR) == 40 && m68k_read16(QUEUE + 38) == 2);
    CPU.d[1] = 0;
    CPU.d[2] = 630;
    run(0x38e);
    assert(m68k_read16(TAIL_PTR) == 630);

    /* The ring now has no space. Poll until a VBlank consumes one
     * entry and wraps the frame word. */
    CPU.d[1] = 1;
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    uint32_t pc = 0x38e;
    for (int i = 0; i < 6; ++i) pc = unit_test_step(pc);
    assert(pc == 0xfd4 && m68k_read8(READY) == 255);
    assert(m68k_read32(CPU.a[7]) == 0x40c);
    m68k_write16(0xffe006, 0xffff);
    assert(unit_test_step(pc) == 0xfda);
    assert(unit_test_step(0xfda) == 0xfda);
    m68k_write16(HEAD_PTR, 10);
    m68k_write16(0xffe006, 0);
    assert(unit_test_step(0xfda) == 0xfe0);
    pc = unit_test_step(0xfe0);
    assert(pc == 0x40c);
    for (int i = 0; i < 8; ++i) pc = unit_test_step(pc);
    assert(pc == BACK && CPU.a[7] == SP + 4);
    assert(!m68k_read16(TAIL_PTR) && m68k_read8(READY) == 0x5a);
    assert(m68k_read32(QUEUE + 632) == 0x130000);

    CPU.d[0] = 0x12345678;
    CPU.a[7] = SP;
    assert(unit_test_step(0xfe4) == 0xfee && m68k_read8(READY) == 255);
    assert(unit_test_step(0xfee) == 0xfee);
    m68k_write16(HEAD_PTR, 0);
    assert(unit_test_step(0xfee) == 0xff4);
    assert(unit_test_step(0xff4) == BACK && CPU.d[0] == 0x12345678);
    assert(!m68k_read16(HEAD_PTR) && !m68k_read16(TAIL_PTR));
}

void animation_tests(void) {
    transfer_queue();
    tile_pool();
    sprite_pool();
}
