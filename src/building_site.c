/* $00F0FC. Test a footprint, then look for an adjacent friendly
 * building, slab or wall. The low word is zero on rejection, one
 * on success or minus the count of cells needing foundation.
 * Four-cell slabs also report a mask of skipped cells in $FFC258. */
#include "unit_internal.h"

enum {
    DOUBLE_SLAB = 1, YARD = 8, SKIPPED = 0xffc258, OVERRIDE = 0xffc148,
    MASK_BITS = 0x6bbbe, TOUCHES = 0x6bbc2, PERIMETER = 0x6b834,
    FLAGS = 0x6ccaa, USABLE = 6, MISSING = 10, OWNED = 12, CLASS = 14,
    TABLE = 16, REQUEST = 62
};

static uint16_t requested(void) {
    return m68k_read16(CPU.a[7] + REQUEST);
}

static uint32_t cells(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0xf0fc: {
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 20;
        word(3, m68k_read16(CPU.a[7] + 60));
        word(0, lsl16(requested(), 2));
        CPU.a[2] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        uint16_t shape = m68k_read16(CPU.a[2] + FOOTPRINT);
        word(2, shape * 2);
        CPU.a[3] = FOOTPRINT_CELLS + sx16(shape * 18);
        CPU.d[6] = 1;
        CPU.a[1] = FOOTPRINT_SIZES;
        word(0, add16(shape, shape));
        word(7, m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        cmp16(requested(), DOUBLE_SLAB);
        return resume(330, CPU.z ? 0xf146 : 0xf14a);
    }
    case 0xf146: case 0xf14a:
        result(pc == 0xf146 ? 0 : UINT32_MAX);
        return resume(pc == 0xf146 ? 18 : 8, 0xf14c);
    case 0xf14c:
        m68k_write16(SKIPPED, CPU.d[0]);
        CPU.d[5] = 0;
        m68k_write16(sp + OWNED, 0);
        m68k_write16(sp + MISSING, 0);
        CPU.a[4] = sp + USABLE;
        CPU.a[5] = MASK_BITS;
        m68k_write32(sp + TABLE, FLAGS);
        flags_logic32(FLAGS);
        return resume(118, 0xf2f6);
    case 0xf172:
        word(4, add16(CPU.d[3], m68k_read16(CPU.a[3])));
        CPU.a[3] += 2;
        slot_word(CPU.d[4]);
        return call(48, 0x57e6, 0xf17e);
    case 0xf17e:
        m68k_write16(sp + CLASS, CPU.d[0]);
        slot_word(CPU.d[4]);
        return call(48, 0x5798, 0xf18a);
    case 0xf18a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0xf18e : 0xf1a6);
    case 0xf18e:
        flags_logic16(requested());
        return resume(22, CPU.z ? 0xf194 : 0xf1a0);
    case 0xf194:
        m68k_write16(SKIPPED, 15);
        flags_logic16(15);
        return resume(30, 0xf4b2);
    case 0xf1a0: case 0xf274: case 0xf298: case 0xf2ec:
        CPU.d[6] = 0;
        flags_logic32(0);
        return resume(18, 0xf2fc);
    case 0xf1a6:
        test_word_bit(CPU.a[2] + TYPE_FLAGS, 8);
        return resume(38, CPU.z ? 0xf27a : 0xf1b4);
    case 0xf1b4:
        cmp16(requested(), DOUBLE_SLAB);
        return resume(30, CPU.z ? 0xf1be : 0xf256);
    case 0xf1be:
        m68k_write8(CPU.a[4], 0);
        CPU.d[0] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        flags_logic8(m68k_read8(CPU.a[1] + CPU.d[0] + 3));
        return resume(80, CPU.z ? 0xf1ea : 0xf1d4);
    case 0xf1d4:
        cmp16(m68k_read16(sp + CLASS), 12);
        return resume(30, CPU.z ? 0xf1ea : 0xf1dc);
    case 0xf1dc: case 0xf244:
        if (pc == 0xf244) m68k_write16(sp + MISSING, m68k_read16(sp + MISSING) + 1);
        word(0, sx8(m68k_read8(CPU.a[5])));
        m68k_write16(SKIPPED, add16(m68k_read16(SKIPPED), CPU.d[0]));
        return resume(pc == 0xf244 ? 54 : 38, 0xf2d8);
    case 0xf1ea:
        CPU.d[0] = sub32(sx16(m68k_read16(sp + CLASS)), 4);
        return resume(42, CPU.n ? 0xf244 : 0xf1f4);
    case 0xf1f4:
        cmp32(CPU.d[0], 9);
        return resume(32, cond_gt() ? 0xf244 : 0xf1fc);
    case 0xf1fc:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0xf206 + CPU.d[0]));
        return resume(40, 0xf206 + sx16(CPU.d[0]));
    case 0xf21a:
        m68k_write8(CPU.a[4], 1);
        flags_logic8(1);
        return resume(22, 0xf2d8);
    case 0xf222: case 0xf2b4:
        CPU.d[0] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        word(0, m68k_read8(CPU.a[1] + CPU.d[0] + 2) & 7);
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        if (pc == 0xf222) return resume(96, CPU.z ? 0xf23e : 0xf244);
        return resume(96, CPU.z ? 0xf2d8 : 0xf2d0);
    case 0xf23e:
        m68k_write16(sp + OWNED, 1);
        flags_logic16(1);
        return resume(16, 0xf244);
    case 0xf256: case 0xf27a: {
        bool slab = pc == 0xf256;
        word(2, lsl16(m68k_read16(sp + CLASS), 2));
        word(0, sub16(lsl16(CPU.d[2], 3), CPU.d[2]));
        CPU.a[1] = m68k_read32(sp + TABLE);
        flags_logic16(m68k_read16(CPU.a[1] + sx16(CPU.d[0]) + (slab ? 16 : 12)));
        if (slab) return resume(88, CPU.z ? 0xf26c : 0xf2d8);
        return resume(88, CPU.z ? 0xf290 : 0xf29c);
    }
    case 0xf26c: case 0xf290:
        flags_logic16(m68k_read16(OVERRIDE));
        if (pc == 0xf26c) return resume(26, CPU.z ? 0xf274 : 0xf2d8);
        return resume(26, CPU.z ? 0xf298 : 0xf29c);
    case 0xf29c:
        word(0, m68k_read16(sp + CLASS));
        cmp16(CPU.d[0], 10);
        return resume(34, CPU.z ? 0xf2b4 : 0xf2a6);
    case 0xf2a6: case 0xf2ac:
        cmp16(CPU.d[0], pc == 0xf2a6 ? 11 : 12);
        return resume(22, CPU.z ? 0xf2b4 : pc + 6);
    case 0xf2b2:
        return resume(10, 0xf2d4);
    case 0xf2d0:
        CPU.d[6] = 0;
        flags_logic32(0);
        return resume(18, 0xf2d8);
    case 0xf2d4:
        m68k_write16(sp + MISSING, add16(m68k_read16(sp + MISSING), 1));
        return resume(16, 0xf2d8);
    case 0xf2d8:
        cmp16(requested(), DOUBLE_SLAB);
        return resume(30, CPU.z ? 0xf2f0 : 0xf2e0);
    case 0xf2e0:
        slot_word(CPU.d[4]);
        return call(36, 0x1a8d8, 0xf2e8);
    case 0xf2e8:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0xf2f0 : 0xf2ec);
    case 0xf2f0:
        CPU.a[4]++;
        CPU.a[5]++;
        word(5, add16(CPU.d[5], 1));
        return resume(40, 0xf2f6);
    case 0xf2f6:
        cmp16(CPU.d[5], CPU.d[7]);
        return resume(14, cond_lt() ? 0xf172 : 0xf2fc);
    case 0xf2fc:
        flags_logic16(m68k_read16(OVERRIDE));
        return resume(26, CPU.z ? 0xf306 : 0xf482);
    case 0xf306:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0xf482 : 0xf30c);
    case 0xf30c:
        cmp16(requested(), YARD);
        return resume(30, CPU.z ? 0xf482 : 0xf316);
    default: abort();
    }
}
/* The perimeter table has 16 signed offsets per footprint. A zero
 * sentinel switches to looking for an owned slab inside the footprint.
 * A four-cell slab must touch through a cell which can be laid. */
static uint32_t perimeter(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xf316:
        CPU.d[4] = CPU.d[6] = 0;
        flags_logic32(0);
        return resume(12, 0xf31a);
    case 0xf31a: {
        uint16_t shape = m68k_read16(CPU.a[2] + FOOTPRINT);
        CPU.d[2] = sx16(CPU.d[4]);
        CPU.d[0] = add32(sx16(lsl16(shape, 4)), CPU.d[2]);
        CPU.a[1] = PERIMETER;
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(5, m68k_read16(CPU.a[1] + CPU.d[0]));
        return resume(98, CPU.z ? 0xf336 : 0xf394);
    }
    case 0xf336:
        CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[3] = FOOTPRINT_CELLS;
        return resume(38, 0xf38c);
    case 0xf340: {
        uint16_t shape = m68k_read16(CPU.a[2] + FOOTPRINT);
        word(2, 2*shape);
        CPU.a[1] = CPU.a[3] + sx16(18*shape);
        word(0, add16(CPU.d[5], CPU.d[5]));
        word(4, add16(m68k_read16(CPU.a[1] + sx16(CPU.d[0])), CPU.d[3]));
        slot_word(CPU.d[4]);
        return call(112, 0x57e6, 0xf362);
    }
    case 0xf362:
        cmp16(CPU.d[0], 10);
        return resume(22, CPU.z ? 0xf368 : 0xf38a);
    case 0xf368: case 0xf40e: {
        unsigned tile = pc == 0xf368 ? 4 : 5;
        CPU.d[tile] = lsl32(sx16(CPU.d[tile]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        word(0, m68k_read8(CPU.a[1] + CPU.d[tile] + 2) & 7);
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        if (pc == 0xf368) return resume(96, CPU.z ? 0xf384 : 0xf38a);
        return resume(92, CPU.z ? 0xf428 : 0xf45e);
    }
    case 0xf384: case 0xf3bc: case 0xf430:
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(18, 0xf468);
    case 0xf38a:
        word(5, add16(CPU.d[5], 1));
        return resume(8, 0xf38c);
    case 0xf38c:
        cmp16(CPU.d[5], CPU.d[7]);
        return resume(14, cond_ge() ? 0xf468 : 0xf392);
    case 0xf392:
        return resume(10, 0xf340);
    case 0xf394:
        word(5, add16(CPU.d[5], CPU.d[3]));
        slot_word(CPU.d[5]);
        return call(40, 0x1a96e, 0xf39e);
    case 0xf39e:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0xf3f4 : 0xf3a4);
    case 0xf3a4:
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0xf3b4 : 0xf45e);
    case 0xf3b4: case 0xf428:
        cmp16(requested(), DOUBLE_SLAB);
        if (pc == 0xf3b4) return resume(30, CPU.z ? 0xf3c2 : 0xf3bc);
        return resume(30, CPU.z ? 0xf434 : 0xf430);
    case 0xf3c2:
        CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[3] = TOUCHES;
        CPU.a[0] = 4;
        return resume(36, 0xf3ce);
    case 0xf3ce:
        flags_logic8(m68k_read8(CPU.a[7] + USABLE + sx16(CPU.d[5])));
        return resume(24, CPU.z ? 0xf3ec : 0xf3d4);
    case 0xf3d4:
        word(2, lsl16(CPU.d[5], 2));
        word(0, add16(CPU.d[2] * 2, CPU.d[2]));
        CPU.a[1] = CPU.a[3] + sx16(CPU.d[0]);
        flags_logic8(m68k_read8(CPU.a[1] + sx16(CPU.d[4])));
        return resume(66, CPU.z ? 0xf3ec : 0xf3e8);
    case 0xf3e8: case 0xf44e:
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(18, 0xf45e);
    case 0xf3ec:
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], CPU.a[0]);
        return resume(22, cond_ge() ? 0xf45e : 0xf3f2);
    case 0xf3f2:
        return resume(10, 0xf3ce);
    case 0xf3f4:
        slot_word(CPU.d[5]);
        return call(36, 0x57e6, 0xf3fc);
    case 0xf3fc:
        CPU.a[3] = sx16(CPU.d[0]);
        cmp16(CPU.d[0], 10);
        return resume(30, CPU.z ? 0xf40e : 0xf406);
    case 0xf406:
        word(0, CPU.a[3]);
        cmp16(CPU.d[0], 11);
        return resume(26, CPU.z ? 0xf40e : 0xf45e);
    case 0xf434:
        CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[4] = CPU.a[7] + USABLE;
        CPU.a[3] = TOUCHES + sx16(CPU.d[4]);
        CPU.a[0] = 4;
        return resume(60, 0xf446);
    case 0xf446:
        flags_logic8(m68k_read8(CPU.a[4]));
        return resume(18, CPU.z ? 0xf452 : 0xf44a);
    case 0xf44a:
        flags_logic8(m68k_read8(CPU.a[3]));
        return resume(18, CPU.z ? 0xf452 : 0xf44e);
    case 0xf452:
        CPU.a[4]++;
        CPU.a[3] += 12;
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], CPU.a[0]);
        return resume(54, cond_lt() ? 0xf446 : 0xf45e);
    case 0xf45e:
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 16);
        return resume(30, cond_lt() ? 0xf31a : 0xf468);
    case 0xf468:
        cmp16(requested(), DOUBLE_SLAB);
        return resume(30, CPU.z ? 0xf470 : 0xf482);
    case 0xf470:
        flags_logic16(m68k_read16(CPU.a[7] + OWNED));
        return resume(22, CPU.z ? 0xf482 : 0xf476);
    case 0xf476:
        cmp16(m68k_read16(SKIPPED), 15);
        return resume(34, cond_ge() ? 0xf482 : 0xf480);
    case 0xf480:
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(8, 0xf482);
    default: abort();
    }
}

static uint32_t verdict(void) {
    switch (m68k_cur_block) {
    case 0xf482:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0xf4a2 : 0xf486);
    case 0xf486:
        cmp16(m68k_read16(SKIPPED), 15);
        return resume(34, cond_ge() ? 0xf4a2 : 0xf490);
    case 0xf490:
        flags_logic16(m68k_read16(CPU.a[7] + MISSING));
        return resume(22, CPU.z ? 0xf49e : 0xf496);
    case 0xf496:
        word(0, sub16(0, m68k_read16(CPU.a[7] + MISSING)));
        return resume(26, 0xf4b4);
    case 0xf49e:
        result(1);
        return resume(18, 0xf4b4);
    case 0xf4a2:
        cmp16(requested(), DOUBLE_SLAB);
        return resume(30, CPU.z ? 0xf4aa : 0xf4b2);
    case 0xf4aa:
        m68k_write16(SKIPPED, 15);
        flags_logic16(15);
        return resume(20, 0xf4b2);
    case 0xf4b2:
        result(0);
        return resume(8, 0xf4b4);
    case 0xf4b4:
        CPU.a[7] += 20;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

/* $00F4BE. The layout check used when adjacency is not required.
 * Count non-slab tiles using A5. The class-12 test at $F572 is
 * preceded by a branch which reaches it only for class 10. */
static uint32_t layout(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xf4be: {
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        word(4, m68k_read16(CPU.a[7] + 48));
        uint16_t type = m68k_read16(CPU.a[7] + 50);
        CPU.a[2] = m68k_read32(BUILDING_TYPES + sx16(lsl16(type, 2)));
        uint16_t shape = m68k_read16(CPU.a[2] + FOOTPRINT);
        word(2, 2*shape);
        CPU.a[3] = FOOTPRINT_CELLS + sx16(18*shape);
        m68k_write16(CPU.a[7] + 6, 1);
        CPU.a[1] = FOOTPRINT_SIZES;
        word(0, add16(shape, shape));
        word(7, m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        CPU.a[5] = CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[4] = FLAGS;
        return resume(354, 0xf57c);
    }
    case 0xf50e:
        word(3, add16(CPU.d[4], m68k_read16(CPU.a[3])));
        CPU.a[3] += 2;
        slot_word(CPU.d[3]);
        return call(48, 0x57e6, 0xf51a);
    case 0xf51a:
        word(6, CPU.d[0]);
        slot_word(CPU.d[3]);
        return call(40, 0x5798, 0xf524);
    case 0xf524:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0xf528 : 0xf52a);
    case 0xf528: case 0xf54c: case 0xf566: case 0xf578:
        return resume(10, 0xf594);
    case 0xf52a:
        test_word_bit(CPU.a[2] + TYPE_FLAGS, 8);
        return resume(38, CPU.z ? 0xf54e : 0xf536);
    case 0xf536:
        word(0, lsl16(CPU.d[6], 2));
        word(6, sub16(lsl16(CPU.d[0], 3), CPU.d[0]));
        flags_logic16(m68k_read16(CPU.a[4] + 16 + sx16(CPU.d[6])));
        return resume(60, CPU.z ? 0xf544 : 0xf57a);
    case 0xf544: case 0xf55e:
        flags_logic16(m68k_read16(OVERRIDE));
        return resume(26, CPU.z ? pc + 8 : (pc == 0xf544 ? 0xf57a : 0xf568));
    case 0xf54e:
        word(2, lsl16(CPU.d[6], 2));
        word(0, sub16(lsl16(CPU.d[2], 3), CPU.d[2]));
        flags_logic16(m68k_read16(CPU.a[4] + 12 + sx16(CPU.d[0])));
        return resume(64, CPU.z ? 0xf55e : 0xf568);
    case 0xf568:
        cmp16(CPU.d[6], 10);
        return resume(22, CPU.z ? 0xf572 : 0xf56e);
    case 0xf56e:
        CPU.a[5]++;
        return resume(26, 0xf57a);
    case 0xf572:
        cmp16(CPU.d[6], 12);
        return resume(22, CPU.z ? 0xf578 : 0xf57a);
    case 0xf57a:
        word(5, add16(CPU.d[5], 1));
        return resume(8, 0xf57c);
    case 0xf57c:
        cmp16(CPU.d[5], CPU.d[7]);
        return resume(14, cond_lt() ? 0xf50e : 0xf580);
    case 0xf580:
        flags_logic16(m68k_read16(CPU.a[7] + 6));
        return resume(22, CPU.z ? 0xf594 : 0xf586);
    case 0xf586:
        move_word(0, CPU.a[5]);
        return resume(14, CPU.z ? 0xf590 : 0xf58a);
    case 0xf58a:
        word(0, sub16(0, CPU.a[5]));
        return resume(18, 0xf596);
    case 0xf590: case 0xf594:
        result(pc == 0xf590);
        return resume(pc == 0xf590 ? 18 : 8, 0xf596);
    case 0xf596:
        CPU.a[7] += 8;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

native_fn site_lookup(uint32_t pc) {
    if (pc >= 0xf0fc && pc <= 0xf30c) return cells;
    if (pc >= 0xf316 && pc <= 0xf480) return perimeter;
    if (pc >= 0xf482 && pc <= 0xf4b4) return verdict;
    if (pc >= 0xf4be && pc <= 0xf596) return layout;
    return NULL;
}
