/* $0294BE. Draw either the selected unit or the active building. A2
 * starts as the building, A3 starts as the unit and is reused for
 * type, occupant and house pointers. The guest stack holds arguments
 * to the portrait, progress and health routines. */
#include "unit_internal.h"

enum {
    FOCUS = 0xffc248, ACTIVE = 0xffc578, MESSAGE = 0xffc030, HOUSE_PTR = 0xffc278,
    FACTION = 0x4c, PRODUCT = 0x52, ICON_ID = 20, DURATION = 0x4e,
    REMAINING = 0x56, SELECTION = 0x8000, FACTORY = 2, YARD = 8,
    PALACE = 2, REPAIR = 13, STARPORT = 11, DONE = 0x299dc
};

/* A1 points at the relevant field of the first 30-byte house record.
 * The ADD, shift and subtraction in the index calculation also set X. */
static uint16_t faction_word(uint32_t b, uint32_t first) {
    CPU.a[1] = first;
    uint16_t twice = sx8(m68k_read8(b + HOUSE)) * 2;
    word(2, twice);
    word(0, sub16(twice * 16, twice));
    return m68k_read16(first + sx16(CPU.d[0]));
}

static uint32_t message(unsigned id, unsigned cycles) {
    CPU.d[3] = id;
    flags_logic32(id);
    return resume(cycles, 0x121fe);
}

/* $12144 updates the message and promotes a finished order to ready.
 * The panel temporarily focuses the cell occupied by this factory. */
static uint32_t factory_status(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x12144:
        save(b);
        save(CPU.d[3]);
        CPU.d[3] = 0;
        push_word(m68k_read16(FOCUS));
        return call(86, 0x1a96e, 0x12156);
    case 0x12156:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x121fe : 0x12160);
    case 0x12160:
        CPU.a[1] = building_type(b);
        test_word_bit(CPU.a[1] + TYPE_FLAGS, FACTORY);
        return resume(106, CPU.z ? 0x121d8 : 0x1217e);
    case 0x1217e:
        test_word_bit(b + OBJECT_FLAGS2, 2);
        return resume(38, CPU.z ? 0x12196 : 0x1218a);
    case 0x1218a:
        move_word(0, 144);
        m68k_write16(MESSAGE, 144);
        return resume(34, 0x12206);
    case 0x12196:
        cmp8(m68k_read8(b + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x121d4 : 0x1219e);
    case 0x1219e:
        test_word_bit(b + OBJECT_FLAGS, 0x4000);
        return resume(38, CPU.z ? 0x121ae : 0x121aa);
    case 0x121aa: return message(40, 18);
    case 0x121ae:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? 0x121b8 : 0x121b4);
    case 0x121b4: return message(46, 18);
    case 0x121b8:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0x121c0 : 0x121c4);
    case 0x121c0: case 0x121c4:
        CPU.d[3] = pc == 0x121c0 ? 38 : 39;
        flags_logic32(CPU.d[3]);
        return resume(pc == 0x121c0 ? 18 : 8, 0x121c6);
    case 0x121c6: {
        uint32_t addr = b + OBJECT_FLAGS2;
        uint8_t value = m68k_read8(addr) & ~64;
        m68k_write8(addr, value);
        CPU.z = !(value & 32);
        m68k_write8(addr, value | 32);
        return resume(52, 0x121fe);
    }
    case 0x121d4: return message(41, 18);
    case 0x121d8:
        cmp8(m68k_read8(b + OBJECT_TYPE), PALACE);
        return resume(30, CPU.z ? 0x121e0 : 0x121fe);
    case 0x121e0:
        word(0, add16(faction_word(b, 0x6c764), 41));
        move_word(3, CPU.d[0]);
        return resume(92, 0x121fe);
    case 0x121fe:
        m68k_write16(MESSAGE, CPU.d[3]);
        move_word(0, CPU.d[3]);
        return resume(20, 0x12206);
    case 0x12206:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t building_panel(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x294be:
        save(info);
        save(b);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(ACTIVE);
        CPU.a[3] = m68k_read32(SELECTED_UNIT);
        result(CPU.a[2]);
        return resume(114, CPU.z ? 0x29904 : 0x294d6);
    case 0x294d6:
        result(info);
        return resume(14, CPU.z ? 0x294dc : 0x29904);
    case 0x294dc:
        test_word_bit(b + OBJECT_FLAGS2, SELECTION);
        return resume(38, CPU.z ? 0x29904 : 0x294ea);
    case 0x294ea:
        CPU.a[3] = building_type(b);
        slot_word(m68k_read16(CPU.a[3] + ICON_ID));
        return call(112, 0x98dc, 0x29506);
    case 0x29506:
        slot_word(m68k_read16(info + MAX_HIT_POINTS));
        push_word(m68k_read16(b + HIT_POINTS));
        return call(62, 0x96c6, 0x29514);
    case 0x29514:
        CPU.a[7] += 2;
        word(0, sx8(m68k_read8(b + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(58, CPU.z ? 0x29526 : 0x298ee);
    case 0x29526:
        test_word_bit(b + OBJECT_FLAGS2, 2);
        return resume(38, CPU.z ? 0x29568 : 0x29532);
    case 0x29532:
        slot_word(64);
        return call(40, 0x9942, 0x2953c);
    case 0x2953c:
        word(0, add16(sx8(-m68k_read8(b + 0x55)), 100));
        slot_word(CPU.d[0]);
        push_word(100);
        return call(82, 0x9856, 0x29554);
    case 0x29554:
        CPU.a[7] += 2;
        test_word_bit(b + OBJECT_FLAGS2, 256);
        return resume(54, CPU.z ? 0x29564 : DONE);
    case 0x29564: return resume(10, 0x298fa);

    /* A captured factory inherits the product already in its queue.
     * A yard's link indexes buildings. Other links index units. */
    case 0x29568:
        word(0, m68k_read16(b + FACTION));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(38, CPU.z ? 0x295da : 0x29574);
    case 0x29574:
        flags_logic8(m68k_read8(b + LINKED_UNIT));
        return resume(22, CPU.n ? 0x295d4 : 0x2957a);
    case 0x2957a:
        CPU.a[0] = building_type(b);
        test_word_bit(CPU.a[0] + TYPE_FLAGS, FACTORY);
        return resume(106, CPU.z ? 0x295d4 : 0x29598);
    case 0x29598:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0x295a0 : 0x295ba);
    case 0x295a0: case 0x295ba:
        word(0, sx8(m68k_read8(b + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, pc == 0x295a0 ? 0xbafe : 0x43656, pc + 14);
    case 0x295ae: case 0x295c8:
        move_word(0, sx8(m68k_read8(CPU.a[0] + OBJECT_TYPE)));
        m68k_write16(b + PRODUCT, CPU.d[0]);
        return resume(38, 0x295da);
    case 0x295d4:
        m68k_write8(b + LINKED_UNIT, 255);
        flags_logic8(255);
        return resume(16, 0x295da);
    default: abort();
    }
}

static uint32_t availability(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x295da:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0x295e2 : 0x29610);
    case 0x295e2:
        test_word_bit(b + OBJECT_FLAGS2, 256);
        return resume(38, CPU.z ? 0x2963c : 0x295ee);
    case 0x295ee: case 0x295f6:
        cmp16(m68k_read16(b + PRODUCT), pc == 0x295ee ? 1 : 14);
        return resume(30, CPU.z ? 0x2963c : pc + 8);
    case 0x295fe:
        cmp8(m68k_read8(b + OBJECT_TYPE), STARPORT);
        return resume(30, CPU.z ? 0x29606 : 0x29608);
    case 0x29606: return resume(10, 0x2963c);
    case 0x29608: case 0x29634: return call(28, 0x9cf0, pc + 6);
    case 0x2960e: case 0x2963a: return resume(10, 0x29642);
    case 0x29610:
        cmp8(m68k_read8(b + OBJECT_TYPE), STARPORT);
        return resume(30, CPU.z ? 0x29624 : 0x29618);
    case 0x29618:
        test_word_bit(b + OBJECT_FLAGS2, 256);
        return resume(38, CPU.z ? 0x29624 : 0x29634);
    case 0x29624:
        cmp8(m68k_read8(b + OBJECT_TYPE), 5);
        return resume(30, CPU.z ? 0x2962c : 0x2963c);
    case 0x2962c:
        flags_logic16(m68k_read16(0xffc728));
        return resume(26, CPU.z ? 0x29634 : 0x2963c);
    case 0x2963c: return call(28, 0x9cdc, 0x29642);
    case 0x29642:
        cmp8(m68k_read8(b + OBJECT_TYPE), STARPORT);
        return resume(30, CPU.z ? 0x2989a : 0x2964c);
    default: abort();
    }
}

static uint32_t product_info(uint32_t table, unsigned kind) {
    word(0, lsl16(kind, 2));
    return m68k_read32(table + sx16(CPU.d[0]));
}

static uint32_t production_panel(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x2964c:
        test_word_bit(CPU.a[3] + TYPE_FLAGS, FACTORY);
        return resume(38, CPU.z ? 0x2972e : 0x2965a);
    case 0x2965a:
        move_word(3, m68k_read16(b + PRODUCT));
        return resume(22, CPU.n ? 0x29694 : 0x29660);
    case 0x29660:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0x29668 : 0x2967c);
    case 0x29668:
        CPU.a[0] = product_info(BUILDING_TYPES, CPU.d[3]);
        slot_word(m68k_read16(CPU.a[0] + ICON_ID));
        return resume(82, 0x2968e);
    case 0x2967c:
        CPU.a[1] = product_info(UNIT_TYPES, CPU.d[3]);
        slot_word(m68k_read16(CPU.a[1] + ICON_ID));
        return resume(72, 0x2968e);
    case 0x2968e: return call(28, 0x9942, 0x29694);
    case 0x29694:
        test_word_bit(b + OBJECT_FLAGS2, 0x4000);
        return resume(38, CPU.z ? 0x29724 : 0x296a2);
    case 0x296a2:
        word(4, m68k_read16(FOCUS));
        CPU.d[0] = position_tile(m68k_read32(b + POSITION));
        m68k_write16(FOCUS, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return call(184, 0x12144, 0x296d2);
    case 0x296d2:
        m68k_write16(FOCUS, CPU.d[4]);
        word(4, lsr16(m68k_read16(b + REMAINING), 8));
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(72, CPU.z ? 0x296e6 : 0x296ee);
    case 0x296e6: case 0x296ee:
        CPU.a[1] = pc == 0x296e6 ? BUILDING_TYPES : UNIT_TYPES;
        return resume(pc == 0x296e6 ? 30 : 20, 0x296f4);
    case 0x296f4:
        word(3, lsl16(CPU.d[3], 2));
        CPU.a[1] = m68k_read32(CPU.a[1] + sx16(CPU.d[3]));
        word(3, m68k_read16(CPU.a[1] + 24));
        flags_logic16(CPU.d[4]);
        return resume(58, CPU.n ? 0x2971a : 0x29702);
    case 0x29702:
        CPU.d[4] = sx16(CPU.d[4]);
        CPU.d[0] = sub32(sx16(CPU.d[3]), CPU.d[4]);
        slot_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(66, 0x9856, 0x29714);
    case 0x29714: case 0x29782: case 0x297fa:
        CPU.a[7] += 2;
        return resume(26, DONE);
    case 0x2971a: case 0x29724: case 0x29800: case 0x29810:
        return call(28, 0x9bb4, pc + 6);
    case 0x29720: case 0x2972a: case 0x29806: case 0x29816: return resume(10, DONE);
    case 0x2972e:
        cmp8(m68k_read8(b + OBJECT_TYPE), REPAIR);
        return resume(30, CPU.z ? 0x29736 : 0x29788);
    case 0x29736:
        flags_logic8(m68k_read8(b + LINKED_UNIT));
        return resume(22, CPU.n ? 0x29788 : 0x2973c);
    case 0x2973c:
        word(0, sx8(m68k_read8(b + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, 0x43656, 0x2974a);
    case 0x2974a:
        CPU.a[3] = CPU.a[0];
        word(3, lsl16(sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE)), 2));
        CPU.a[1] = m68k_read32(UNIT_TYPES + sx16(CPU.d[3]));
        slot_word(m68k_read16(CPU.a[1] + ICON_ID));
        return call(116, 0x9942, 0x29768);
    case 0x29768:
        CPU.d[2] = m68k_read16(b + REMAINING);
        CPU.d[0] = sub32(m68k_read16(CPU.a[3] + 0x5a), CPU.d[2]);
        slot_word(CPU.d[0]);
        push_word(m68k_read16(CPU.a[3] + 0x5a));
        return call(102, 0x9856, 0x29782);
    case 0x29788:
        cmp8(m68k_read8(b + OBJECT_TYPE), PALACE);
        return resume(30, CPU.z ? 0x29792 : 0x2981a);
    case 0x29792:
        cmp8(m68k_read8(b + HOUSE), 1);
        return resume(30, CPU.z ? 0x2979a : 0x297a0);
    case 0x2979a:
        slot_word(94);
        return resume(22, 0x297b4);
    case 0x297a0:
        CPU.a[0] = product_info(UNIT_TYPES, m68k_read16(b + PRODUCT));
        slot_word(m68k_read16(CPU.a[0] + ICON_ID));
        return resume(80, 0x297b4);
    case 0x297b4: return call(28, 0x9942, 0x297ba);
    case 0x297ba:
        flags_logic16(m68k_read16(b + DURATION));
        return resume(22, CPU.z ? 0x297c0 : 0x2980a);
    case 0x297c0: return call(28, 0x9cdc, 0x297c6);
    case 0x297c6:
        word(3, faction_word(b, 0x6c75e));
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(98, CPU.z ? 0x29800 : 0x297e4);
    case 0x297e4:
        CPU.d[2] = m68k_read16(b + REMAINING);
        CPU.d[0] = sub32(sx16(CPU.d[3]), CPU.d[2]);
        slot_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(82, 0x9856, 0x297fa);
    case 0x2980a: return call(28, 0x9cf0, 0x29810);
    default: abort();
    }
}

/* Power shows consumption against output, storage shows credits
 * against capacity, and the starport shows shipment progress. */
static uint32_t economy_panel(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x2981a: return call(28, 0x9b9e, 0x29820);
    case 0x29820:
        byte(0, m68k_read8(b + OBJECT_TYPE));
        cmp8(CPU.d[0], 9);
        return resume(34, CPU.z ? 0x29838 : 0x2982a);
    case 0x2982a: case 0x29830:
        cmp8(CPU.d[0], pc == 0x2982a ? 12 : 17);
        return resume(22, CPU.z ? 0x2985e : pc + 6);
    case 0x29836: return resume(10, 0x29890);
    case 0x29838:
        CPU.a[1] = m68k_read32(HOUSE_PTR);
        move_word(3, m68k_read16(CPU.a[1] + 28));
        return resume(42, CPU.z ? 0x29844 : 0x29846);
    case 0x29844: case 0x2987e:
        CPU.d[3] = 1;
        flags_logic32(1);
        return resume(8, pc + 2);
    case 0x29846:
        slot_word(CPU.d[3]);
        CPU.a[1] = m68k_read32(HOUSE_PTR);
        push_word(m68k_read16(CPU.a[1] + 26));
        return call(74, 0x96bc, 0x29858);
    case 0x29858: case 0x2988a: case 0x298e8:
        CPU.a[7] += 2;
        return resume(26, DONE);
    case 0x2985e:
        CPU.a[1] = m68k_read32(HOUSE_PTR);
        CPU.d[3] = m68k_read32(CPU.a[1] + HOUSE_CREDITS);
        CPU.d[4] = m68k_read32(CPU.a[1] + HOUSE_STORAGE);
        flags_logic32(CPU.d[4]);
        CPU.a[0] = 2047;
        return resume(70, 0x29876);
    case 0x29872:
        CPU.d[4] = lsr32(CPU.d[4], 1);
        CPU.d[3] = lsr32(CPU.d[3], 1);
        return resume(32, 0x29876);
    case 0x29876:
        cmp32(CPU.d[4], CPU.a[0]);
        return resume(16, cond_hi() ? 0x29872 : 0x2987a);
    case 0x2987a:
        flags_logic32(CPU.d[3]);
        return resume(14, CPU.z ? 0x2987e : 0x29880);
    case 0x29880:
        slot_word(CPU.d[3]);
        push_word(CPU.d[4]);
        return call(46, 0x96ac, 0x2988a);
    case 0x29890: case 0x298f4: return call(28, 0x9bb4, pc + 6);
    case 0x29896: case 0x29900: return resume(10, DONE);
    case 0x2989a: case 0x298ee: return call(28, 0x9baa, pc + 6);
    case 0x298a0:
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0x298ae);
    case 0x298ae:
        CPU.a[3] = CPU.a[0];
        cmp16(m68k_read16(CPU.a[3] + 48), -1);
        return resume(34, cond_le() ? DONE : 0x298ba);
    case 0x298ba:
        word(3, faction_word(b, 0x6c760));
        CPU.d[2] = sx16(m68k_read16(CPU.a[3] + 46));
        CPU.d[0] = sub32(sx16(CPU.d[3]), CPU.d[2]);
        slot_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(154, 0x96bc, 0x298e8);
    case 0x298fa: return call(28, 0x9cdc, 0x29900);
    default: abort();
    }
}

static uint32_t unit_panel(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x29904: return call(28, 0x9cdc, 0x2990a);
    case 0x2990a:
        result(unit);
        return resume(14, CPU.z ? 0x299d0 : 0x29910);
    case 0x29910:
        test_word_bit(unit + OBJECT_FLAGS2, SELECTION);
        return resume(38, CPU.z ? 0x299d0 : 0x2991e);
    case 0x2991e:
        cmp8(m68k_read8(unit + HOUSE), 3);
        return resume(30, CPU.z ? 0x29926 : 0x29940);
    case 0x29926:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x29940 : 0x2992e);
    case 0x2992e:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 3);
        return resume(30, CPU.z ? 0x29936 : 0x2993a);
    case 0x29936: case 0x2993a:
        CPU.d[3] = pc == 0x29936 ? 94 : 104;
        flags_logic32(CPU.d[3]);
        return resume(pc == 0x29936 ? 18 : 8, 0x2993c);
    case 0x2993c:
        slot_word(CPU.d[3]);
        return resume(18, 0x29956);
    case 0x29940:
        CPU.a[0] = type_record(unit);
        slot_word(m68k_read16(CPU.a[0] + ICON_ID));
        return resume(84, 0x29956);
    case 0x29956: return call(28, 0x98dc, 0x2995c);
    case 0x2995c:
        move_word(3, m68k_read16(unit + HIT_POINTS));
        return resume(22, CPU.z ? 0x299bc : 0x29962);
    case 0x29962:
        CPU.a[0] = type_record(unit);
        slot_word(m68k_read16(CPU.a[0] + MAX_HIT_POINTS));
        push_word(CPU.d[3]);
        return call(122, 0x96c6, 0x29980);
    case 0x29980:
        CPU.a[7] += 2;
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(46, CPU.z ? 0x2998a : 0x299a0);
    case 0x2998a:
        word(0, sx8(m68k_read8(unit + AMOUNT)));
        slot_word(CPU.d[0]);
        push_word(100);
        return call(66, 0x96ac, 0x2999c);
    case 0x2999c:
        CPU.a[7] += 2;
        return resume(26, 0x299a6);
    case 0x299a0: return call(28, 0x9baa, 0x299a6);
    case 0x299a6:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? DONE : 0x299b4);
    case 0x299b4: return call(28, 0x4de4, 0x299ba);
    case 0x299ba: case 0x299ce: return resume(10, DONE);
    case 0x299bc: case 0x299d0: return call(28, 0x9b80, pc + 6);
    case 0x299c2: case 0x299d6: return call(28, 0x9baa, pc + 6);
    case 0x299c8: return call(28, 0x4c58, 0x299ce);
    case DONE:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn hud_status_lookup(uint32_t pc) {
    if (pc >= 0x12144 && pc <= 0x12206) return factory_status;
    if (pc < 0x294be || pc > DONE) return NULL;
    if (pc <= 0x295d4) return building_panel;
    if (pc <= 0x29642) return availability;
    if (pc <= 0x29816) return production_panel;
    if (pc <= 0x29900) return economy_panel;
    return unit_panel;
}
