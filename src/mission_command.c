/* $027B4C. Interpret the latched pad button in the context of the
 * selected object. D3 is the tile, D4 the proposed unit order and
 * D5 the confirmation consumed at $E26C. A2 and A3 change roles
 * between the three buttons. Preserve the exact call boundaries. */
#include "unit_internal.h"
#include "skirmish.h"
#include "battle.h"

enum {
    CELL = 0xffc240, GOAL = 0xffc244, FOCUS = 0xffc248, BUTTON = 0xffbf2b,
    ACTIVE = 0xffc578, LAST_OWNED = 0xffc57c, MODE = 0xffc264, TITLE = 0xffc030,
    PALACE_ARMED = 0xffdc4c, PALACE_TILE = 0xffc1a8, PRODUCT = 0x52,
    QUEUED = 0xffc174, SELECTED = 0x8000, READY = 0x2000, EXIT = 0x287ce,
    REFOCUS = 0x2832e, TRY_UNIT = 0x27ee4
};

static void compare_owner(uint32_t obj) {
    word(0, sx8(m68k_read8(obj + HOUSE)));
    cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
}

static void change_bit(uint32_t addr, uint8_t mask, bool set) {
    uint8_t old = m68k_read8(addr);
    CPU.z = !(old & mask);
    m68k_write8(addr, set ? old | mask : old & ~mask);
}

static void change_selection(uint32_t obj, bool select) {
    uint16_t value = m68k_read16(obj + OBJECT_FLAGS2);
    value = select ? value | SELECTED : value & ~SELECTED;
    m68k_write16(obj + OBJECT_FLAGS2, value);
    flags_logic16(value);
}

static uint32_t call_word(uint16_t id, uint32_t dest, unsigned cycles, uint32_t next) {
    slot_word(id);
    return call(cycles, dest, next);
}

/* A retained unit takes precedence over the object under the cursor.
 * Placement and armed palace targeting can also suppress a new pick. */
static uint32_t command_start(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], b = CPU.a[3];
    switch (pc) {
    case 0x27b4c: {
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        uint16_t cell = m68k_read16(CELL);
        uint8_t button = m68k_read8(BUTTON);
        battle_command(&cell, &button);
        word(3, cell);
        CPU.d[5] = 0;
        word(0, button);
        cmp16(CPU.d[0], 'A');
        return resume(150, CPU.z ? 0x27b7c : 0x27b68);
    }
    case 0x27b68:
        cmp16(CPU.d[0], 'B');
        return resume(22, CPU.z ? 0x2838e : 0x27b70);
    case 0x27b70:
        cmp16(CPU.d[0], 'S');
        return resume(22, CPU.z ? 0x2855c : 0x27b78);
    case 0x27b78: return resume(10, 0x28596);
    case 0x27b7c:
        m68k_write16(GOAL, CPU.d[3]);
        return call_word(CPU.d[3], 0x1a96e, 52, 0x27b8a);
    case 0x27b8a:
        CPU.a[3] = CPU.a[0];
        CPU.a[2] = m68k_read32(SELECTED_UNIT);
        result(CPU.a[2]);
        return resume(38, CPU.z ? 0x27ba8 : 0x27b96);
    case 0x27b96:
        compare_owner(unit);
        return resume(42, CPU.z ? 0x27ba4 : 0x27ba8);
    case 0x27ba4:
        CPU.a[4] = b;
        CPU.a[3] = 0;
        return resume(12, 0x27ba8);
    case 0x27ba8:
        flags_logic32(m68k_read32(ACTIVE));
        return resume(30, CPU.z ? 0x27c12 : 0x27bb0);
    case 0x27bb0:
        CPU.a[0] = m68k_read32(ACTIVE);
        compare_owner(CPU.a[0]);
        return resume(62, CPU.z ? 0x27bc4 : 0x27c12);
    case 0x27bc4: case 0x27bee:
        cmp32(b, m68k_read32(ACTIVE));
        if (pc == 0x27bc4) return resume(32, CPU.z ? 0x27bea : 0x27bcc);
        return resume(32, CPU.z ? 0x27c12 : 0x27bf6);
    case 0x27bcc:
        cmp8(m68k_read8(CPU.a[0] + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0x27bd4 : 0x27bea);
    case 0x27bd4:
        test_word_bit(CPU.a[0] + OBJECT_FLAGS2, 128);
        return resume(38, CPU.z ? 0x27bea : 0x27be0);
    case 0x27be0:
        flags_logic16(m68k_read16(PALACE_ARMED));
        return resume(26, CPU.z ? 0x27bea : 0x27be8);
    case 0x27be8: case 0x27c10:
        CPU.a[3] = 0;
        return resume(8, pc + 2);
    case 0x27bea:
        result(b);
        return resume(14, CPU.z ? 0x27c12 : 0x27bee);
    case 0x27bf6:
        CPU.a[0] = m68k_read32(ACTIVE);
        cmp8(m68k_read8(CPU.a[0] + OBJECT_TYPE), 8);
        return resume(50, CPU.z ? 0x27c04 : 0x27c12);
    case 0x27c04:
        test_word_bit(CPU.a[0] + OBJECT_FLAGS2, READY);
        return resume(38, CPU.z ? 0x27c12 : 0x27c10);
    case 0x27c12:
        result(b);
        return resume(14, CPU.z ? 0x27d5c : 0x27c18);
    default: abort();
    }
}

static uint32_t select_building(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[3];
    switch (pc) {
    case 0x27c18:
        m68k_write16(FOCUS, CPU.d[3]);
        result(CPU.a[2]);
        return resume(30, CPU.z ? 0x27c36 : 0x27c22);
    case 0x27c22: {
        uint32_t flags = CPU.a[2] + OBJECT_FLAGS2;
        m68k_write16(flags, m68k_read16(flags) & 0x5fff);
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(76, 0x4c58, 0x27c36);
    }
    case 0x27c36:
        cmp32(b, m68k_read32(ACTIVE));
        return resume(32, CPU.z ? 0x27cea : 0x27c40);
    case 0x27c40: return call_word(CPU.d[3], 0x4590, 36, 0x27c48);
    case 0x27c48:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? REFOCUS : 0x27c4e);
    case 0x27c4e:
        flags_logic32(m68k_read32(ACTIVE));
        return resume(30, CPU.z ? 0x27c62 : 0x27c56);
    case 0x27c56:
        CPU.a[1] = m68k_read32(ACTIVE);
        change_selection(CPU.a[1], false);
        return resume(40, 0x27c62);
    case 0x27c62:
        m68k_write32(ACTIVE, b);
        change_selection(b, true);
        return call_word(38, 0xa7d8, 80, 0x27c78);
    case 0x27c78:
        compare_owner(b);
        return resume(42, CPU.z ? 0x27c88 : REFOCUS);
    case 0x27c88:
        m68k_write32(LAST_OWNED, b);
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(50, CPU.z ? 0x27c98 : REFOCUS);
    case 0x27c98:
        result(m68k_read16(b + OBJECT_FLAGS2) & 0x6000);
        return resume(46, CPU.z ? 0x27ca6 : REFOCUS);
    case 0x27ca6:
        CPU.d[0] = lsl32(sx8(m68k_read8(b + HOUSE)), 2);
        CPU.a[2] = m68k_read32(0x4a9f2 + CPU.d[0]);
        cmp16(m68k_read16(b + PRODUCT), 11);
        return resume(104, CPU.z ? 0x27cc2 : 0x27cce);
    case 0x27cc2: case 0x27cd8:
        flags_logic8(m68k_read8(CPU.a[2] + (pc == 0x27cc2 ? 11 : 2)));
        if (pc == 0x27cc2) return resume(22, CPU.z ? 0x27cce : 0x27cc8);
        return resume(22, CPU.z ? REFOCUS : 0x27ce0);
    case 0x27cc8: case 0x27ce0:
        m68k_write16(b + PRODUCT, 1);
        flags_logic16(1);
        return pc == 0x27cc8 ? resume(16, 0x27cce) : resume(26, REFOCUS);
    case 0x27cce:
        cmp16(m68k_read16(b + PRODUCT), 2);
        return resume(30, CPU.z ? 0x27cd8 : REFOCUS);
    case 0x27cea:
        test_word_bit(b + OBJECT_FLAGS2, SELECTED);
        return resume(38, CPU.z ? 0x27d42 : 0x27cf6);
    case 0x27cf6:
        cmp8(m68k_read8(b + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0x27cfe : 0x27d38);
    case 0x27cfe:
        test_word_bit(b + OBJECT_FLAGS2, 128);
        return resume(38, CPU.z ? 0x27d38 : 0x27d0a);
    case 0x27d0a:
        flags_logic16(m68k_read16(b + 0x56));
        return resume(22, CPU.z ? 0x27d10 : 0x27d38);
    case 0x27d10:
        flags_logic16(m68k_read16(PALACE_ARMED));
        return resume(26, CPU.z ? 0x27d18 : 0x27d38);
    case 0x27d18:
        test_word_bit(b + OBJECT_FLAGS2, 256);
        return resume(38, CPU.z ? 0x27d24 : 0x27d38);
    case 0x27d24:
        m68k_write16(PALACE_ARMED, 1);
        slot_long(b);
        return call(60, 0x9a2e, 0x27d34);
    case 0x27d34: case 0x27d3e: case 0x27d58: return resume(10, REFOCUS);
    case 0x27d38: return call(28, 0x28f38, 0x27d3e);
    case 0x27d42: return call_word(38, 0xa7d8, 40, 0x27d4c);
    case 0x27d4c:
        change_selection(b, true);
        return call(48, 0x294be, 0x27d58);
    default: abort();
    }
}

/* A completed yard supplies the object and tile for the placement
 * phase at $E26C. An armed palace consumes its target immediately. */
static uint32_t place_or_launch(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[3], tile = CPU.d[3];
    switch (pc) {
    case 0x27d5c:
        flags_logic32(m68k_read32(ACTIVE));
        return resume(30, CPU.z ? TRY_UNIT : 0x27d66);
    case 0x27d66:
        CPU.a[3] = m68k_read32(ACTIVE);
        test_word_bit(CPU.a[3] + OBJECT_FLAGS2, SELECTED);
        return resume(58, CPU.z ? 0x27ed2 : 0x27d7a);
    case 0x27d7a:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x27d84 : 0x27e66);
    case 0x27d84:
        test_word_bit(b + OBJECT_FLAGS2, READY);
        return resume(38, CPU.z ? TRY_UNIT : 0x27d92);
    case 0x27d92:
        m68k_write16(0xffc170, m68k_read16(b + PRODUCT));
        slot_word(m68k_read16(0xffc170));
        push_word(tile);
        return call(82, 0xf0fc, 0x27da8);
    case 0x27da8:
        CPU.a[7] += 2;
        m68k_write16(0xffc180, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(42, CPU.z ? 0x27e58 : 0x27db4);
    case 0x27db4:
        m68k_write16(FOCUS, tile);
        word(0, sx8(m68k_read8(b + LINKED_UNIT)));
        return call_word(CPU.d[0], 0xbafe, 68, 0x27dc8);
    case 0x27dc8:
        m68k_write32(QUEUED, CPU.a[0]);
        m68k_write16(0xffc178, m68k_read16(CPU.a[0]));
        m68k_write16(0xffc188, tile);
        m68k_write8(b + LINKED_UNIT, 255);
        cmp16(m68k_read16(MODE), 2);
        return resume(106, CPU.z ? 0x27df4 : 0x27dea);
    case 0x27dea: return call_word(2, 0x203dc, 40, 0x27df4);
    case 0x27df4:
        change_bit(b + OBJECT_FLAGS2, 64, false);
        m68k_write16(TITLE, 38);
        CPU.d[5] = 1;
        return call_word(20, 0xa7d8, 90, 0x27e0e);
    case 0x27e0e:
        slot_long(m68k_read32(QUEUED));
        return call(56, 0x293c4, 0x27e1a);
    case 0x27e1a:
        slot_long(0x100010);
        return call(48, 0x4b24, 0x27e26);
    case 0x27e26:
        slot_word(-1);
        push_word(0);
        return call(54, 0x4b34, 0x27e34);
    case 0x27e34:
        CPU.a[7] += 2;
        CPU.a[1] = m68k_read32(QUEUED);
        cmp8(m68k_read8(CPU.a[1] + OBJECT_TYPE), 11);
        return resume(66, CPU.z ? 0x27e4e : 0x27e44);
    case 0x27e44:
        cmp8(m68k_read8(CPU.a[1] + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0x27e4e : EXIT);
    case 0x27e4e:
        m68k_write16(b + PRODUCT, 1);
        flags_logic16(1);
        return resume(26, EXIT);
    case 0x27e58: return call_word(47, 0xa7d8, 40, 0x27e62);
    case 0x27e62: return resume(10, EXIT);
    case 0x27e66:
        cmp8(m68k_read8(b + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0x27e6e : TRY_UNIT);
    case 0x27e6e:
        test_word_bit(b + OBJECT_FLAGS2, 128);
        return resume(38, CPU.z ? TRY_UNIT : 0x27e7a);
    case 0x27e7a:
        flags_logic16(m68k_read16(b + 0x56));
        return resume(22, CPU.z ? 0x27e80 : TRY_UNIT);
    case 0x27e80:
        test_word_bit(b + OBJECT_FLAGS2, 256);
        return resume(38, CPU.z ? 0x27e8c : TRY_UNIT);
    case 0x27e8c:
        flags_logic16(m68k_read16(PALACE_ARMED));
        return resume(26, CPU.z ? TRY_UNIT : 0x27e94);
    case 0x27e94:
        m68k_write16(PALACE_TILE, tile);
        slot_long(b);
        return call(56, 0x22cc4, 0x27ea2);
    case 0x27ea2:
        flags_logic8(m68k_read8(b + HOUSE));
        return resume(22, CPU.z ? 0x27ea8 : 0x27eb0);
    case 0x27ea8: return call_word(tile, 0x2313a, 36, 0x27eb0);
    case 0x27eb0:
        result(0);
        m68k_write16(PALACE_ARMED, 0);
        m68k_write16(PALACE_TILE, 0);
        m68k_write8(BUTTON, 0);
        m68k_write8(BUTTON - 1, 0);
        change_bit(b + OBJECT_FLAGS2 + 1, 128, false);
        return resume(104, TRY_UNIT);
    case 0x27ed2: return call_word(tile, 0x1a96e, 36, 0x27eda);
    case 0x27eda:
        cmp32(CPU.a[0], b);
        return resume(16, CPU.z ? 0x27ede : TRY_UNIT);
    case 0x27ede:
        change_selection(b, true);
        return resume(20, TRY_UNIT);
    default: abort();
    }
}

static uint32_t start_marker(uint32_t unit, bool target, unsigned cycles, uint32_t next) {
    change_bit(unit + OBJECT_FLAGS2 + !target, target ? 8 : 128, true);
    slot_word(target ? 36 : 46);
    push_word(target ? 24 : 255);
    push_word(target ? 6 : 8);
    save(unit + POSITION); /* PEA leaves flags unchanged */
    return call(cycles, 0xa74e, next);
}

static uint32_t unit_command(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], target = CPU.a[3], tile = CPU.d[3];
    switch (pc) {
    case 0x27ee4:
        m68k_write16(FOCUS, tile);
        result(unit);
        return resume(30, CPU.z ? 0x2825c : 0x27ef0);
    case 0x27ef0:
        test_word_bit(unit + OBJECT_FLAGS2, SELECTED);
        return resume(38, CPU.z ? 0x2825c : 0x27efe);
    case 0x27efe: return call_word(tile, 0x4590, 36, 0x27f06);
    case 0x27f06:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x27f16 : 0x27f0a);
    case 0x27f0a: return call_word(tile, 0x1a934, 36, 0x27f12);
    case 0x27f12: case 0x27f16:
        CPU.a[3] = pc == 0x27f12 ? CPU.a[0] : 0;
        return resume(pc == 0x27f12 ? 14 : 8, 0x27f18);
    case 0x27f18:
        compare_owner(unit);
        return resume(42, CPU.z ? 0x27f28 : 0x28202);
    case 0x27f28:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? 0x28202 : 0x27f32);
    case 0x27f32:
        m68k_write32(0xffc18c, unit);
        return call_word(tile, 0x57e6, 56, 0x27f40);
    case 0x27f40:
        word(6, CPU.d[0]);
        result(target);
        return resume(18, CPU.z ? 0x27f5a : 0x27f46);
    case 0x27f46:
        cmp32(unit, target);
        return resume(16, CPU.z ? 0x27f5a : 0x27f4a);
    case 0x27f4a:
        compare_owner(target);
        return resume(42, CPU.z ? 0x27f58 : 0x27f5a);
    case 0x27f58:
        CPU.a[3] = 0;
        return resume(8, 0x27f5a);
    /* Harvester orders pick a richer neighbouring spice tile if possible. */
    case 0x27f5a:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x27f62 : 0x27f8e);
    case 0x27f62:
        CPU.d[4] = 1;
        cmp16(CPU.d[6], 8);
        return resume(30, CPU.z ? 0x27f72 : 0x27f6a);
    case 0x27f6a:
        cmp16(CPU.d[6], 9);
        return resume(22, CPU.z ? 0x27f72 : 0x28190);
    case 0x27f72:
        CPU.d[4] = 5;
        change_bit(unit + OBJECT_FLAGS2 + 1, 32, false);
        return call_word(tile, 0x27394, 58, 0x27f7e);
    case 0x27f7e:
        cmp16(CPU.d[0], tile);
        return resume(14, CPU.z ? 0x28190 : 0x27f84);
    case 0x27f84:
        change_bit(unit + OBJECT_FLAGS2, 4, true);
        return resume(30, 0x28190);
    default: abort();
    }
}

/* The MCV temporarily removes itself from the map while checking
 * whether a construction yard can occupy this footprint. */
static uint32_t deploy_command(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2];
    switch (pc) {
    case 0x27f8e:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 17);
        return resume(30, CPU.z ? 0x27f98 : 0x28016);
    case 0x27f98:
        cmp32(unit, CPU.a[3]);
        return resume(16, CPU.z ? 0x27f9c : 0x28010);
    case 0x27f9c:
        CPU.d[4] = 7;
        test_word_bit(unit + OBJECT_FLAGS2, 128);
        return resume(44, CPU.z ? 0x27faa : 0x28178);
    case 0x27faa:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        m68k_write8(CPU.a[1] + CPU.d[0] + 3, 0);
        slot_word(8);
        push_word(CPU.d[3]);
        return call(112, 0xf0fc, 0x27fc8);
    case 0x27fc8:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x27fee : 0x27fce);
    case 0x27fce: return start_marker(unit, false, 112, 0x27fea);
    case 0x27fea:
        CPU.a[7] += 8;
        return resume(26, 0x27ff8);
    case 0x27fee: return call_word(47, 0xa7d8, 40, 0x27ff8);
    case 0x27ff8:
        word(2, m68k_read16(unit));
        byte(2, add8(CPU.d[2], 1));
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        m68k_write8(CPU.a[1] + CPU.d[0] + 3, CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(84, 0x28190);
    case 0x28010:
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(18, 0x28178);
    default: abort();
    }
}

/* Ordinary orders depend on the terrain, occupants, relationship to
 * the target, and whether a building can accept the selected unit. */
static uint32_t choose_order(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], target = CPU.a[3], b = CPU.a[4];
    switch (pc) {
    case 0x28016:
        CPU.d[4] = 3;
        cmp32(unit, target);
        return resume(24, CPU.z ? 0x2813e : 0x2801e);
    case 0x2801e:
        CPU.d[4] = 1;
        result(target);
        return resume(22, CPU.z ? 0x28024 : 0x2802e);
    case 0x28024:
        result(b);
        return resume(14, CPU.z ? 0x28028 : 0x2802e);
    case 0x28028: case 0x2802e:
        if (pc == 0x2802e) CPU.d[4] = 0;
        cmp16(CPU.d[6], 14);
        return resume(pc == 0x28028 ? 22 : 30, CPU.z ? (pc == 0x28028 ? 0x2802e : 0x28036) : 0x2803c);
    case 0x28036:
        change_bit(unit + OBJECT_FLAGS2 + 1, 32, true);
        return resume(20, 0x2803c);
    case 0x2803c:
        result(b);
        return resume(14, CPU.z ? 0x28076 : 0x28040);
    case 0x28040:
        slot_long(b);
        push_long(unit);
        return call(54, 0x556a, 0x2804a);
    case 0x2804a:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x28050 : 0x28070);
    case 0x28050:
        compare_owner(b);
        return resume(42, CPU.z ? 0x28060 : 0x2813e);
    case 0x28060:
        cmp8(m68k_read8(b + OBJECT_TYPE), 13);
        return resume(30, CPU.z ? 0x2806a : 0x2813e);
    case 0x2806a: case 0x28070:
        CPU.d[4] = pc == 0x2806a ? 3 : 1;
        flags_logic32(CPU.d[4]);
        return resume(18, 0x2813e);
    case 0x28076:
        result(target);
        return resume(14, CPU.z ? 0x2812c : 0x2807c);
    case 0x2807c:
        compare_owner(target);
        return resume(42, CPU.z ? 0x2808c : 0x2810c);
    case 0x2808c:
        cmp8(m68k_read8(target + ACTION), 1);
        return resume(30, CPU.z ? 0x28094 : 0x280b6);
    case 0x28094:
        word(0, sx8(m68k_read8(target + ACTION)));
        slot_word(CPU.d[0]);
        push_long(unit);
        return call(66, 0x436a0, 0x280a4);
    case 0x280a4:
        CPU.a[7] += 4;
        slot_word(m68k_read16(target + MOVE_TARGET));
        push_long(unit);
        return call(74, 0x47d18, 0x280b2);
    case 0x280b2:
        CPU.a[7] += 4;
        return resume(26, 0x280fa);
    case 0x280b6:
        slot_word(CPU.d[4]);
        push_long(unit);
        return call(50, 0x436a0, 0x280c0);
    case 0x280c0:
        CPU.a[7] += 4;
        slot_word(1);
        push_word(m68k_read16(target));
        return call(70, 0x2e17c, 0x280ce);
    case 0x280ce:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_long(unit);
        return call(66, 0x47bcc, 0x280da);
    case 0x280da:
        CPU.a[7] += 4;
        return start_marker(target, true, 128, 0x280f8);
    case 0x280f8:
        CPU.a[7] += 8;
        return resume(16, 0x280fa);
    case 0x280fa:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(56, 0x4c58, 0x28108);
    case 0x28108: return resume(10, EXIT);
    case 0x2810c: return start_marker(target, true, 112, 0x28128);
    case 0x28128:
        CPU.a[7] += 8;
        return resume(26, 0x2813e);
    case 0x2812c:
        cmp16(CPU.d[6], 11);
        return resume(22, CPU.z ? 0x28132 : 0x28134);
    case 0x28132:
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(8, 0x28134);
    case 0x28134: return call_word(36, 0xa7d8, 40, 0x2813e);
    default: abort();
    }
}

static void test_d2(uint32_t addr, unsigned mask) {
    CPU.d[2] = m68k_read16(addr);
    flags_logic16(CPU.d[2]);
    CPU.z = !(CPU.d[2] & mask);
}

static void check_movement(uint32_t unit) {
    word(2, lsl16(sx8(m68k_read8(unit + OBJECT_TYPE)), 2));
    CPU.a[0] = m68k_read32(UNIT_TYPES + sx16(CPU.d[2]));
    flags_logic16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS));
}

static uint32_t confirm_order(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], flags = unit + OBJECT_FLAGS2;
    switch (pc) {
    case 0x2813e:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 11);
        return resume(30, CPU.z ? 0x28146 : 0x28190);
    case 0x28146:
        test_d2(flags, 128);
        return resume(38, CPU.z ? 0x28152 : 0x28178);
    case 0x28152:
        cmp16(CPU.d[4], 3);
        return resume(22, CPU.z ? 0x28158 : 0x28190);
    case 0x28158: return start_marker(unit, false, 112, 0x28174);
    case 0x28174:
        CPU.a[7] += 8;
        return resume(26, 0x28190);
    case 0x28178:
        change_bit(flags + 1, 128, false);
        m68k_write8(unit + 15, 0);
        CPU.a[1] = unit + POSITION;
        slot_long(CPU.a[1]);
        return call(94, 0xa786, 0x28190);
    case 0x28190:
        check_movement(unit);
        return resume(90, CPU.z ? 0x281a8 : 0x281ae);
    case 0x281a8: case 0x281ae:
        slot_word(pc == 0x281a8 ? 16 : 18);
        return resume(pc == 0x281a8 ? 22 : 12, 0x281b2);
    case 0x281b2: return call(28, 0xa7d8, 0x281b8);
    case 0x281b8:
        m68k_write16(0xffc190, CPU.d[4]);
        cmp16(m68k_read16(MODE), 1);
        return resume(50, CPU.z ? 0x281d2 : 0x281c8);
    case 0x281c8: return call_word(1, 0x203dc, 40, 0x281d2);
    case 0x281d2:
        CPU.d[5] = 1;
        m68k_write16(flags, m68k_read16(flags) & 0x5fff);
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(84, 0x4c58, 0x281e8);
    case 0x281e8:
        flags_logic32(m68k_read32(ACTIVE));
        return resume(30, CPU.z ? REFOCUS : 0x281f2);
    case 0x281f2:
        CPU.a[1] = m68k_read32(ACTIVE);
        change_selection(CPU.a[1], true);
        return resume(50, REFOCUS);
    default: abort();
    }
}

static uint32_t select_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], target = CPU.a[3];
    switch (pc) {
    case 0x28202:
        cmp32(unit, target);
        return resume(16, CPU.z ? REFOCUS : 0x28208);
    case 0x28208:
        m68k_write16(unit + OBJECT_FLAGS2, m68k_read16(unit + OBJECT_FLAGS2) & 0x5fff);
        m68k_write32(SELECTED_UNIT, target);
        result(target);
        return resume(54, CPU.z ? REFOCUS : 0x2821a);
    case 0x2821a: return call_word(CPU.d[3], 0x4590, 36, 0x28222);
    case 0x28222:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? REFOCUS : 0x28228);
    case 0x28228: return call_word(38, 0xa7d8, 40, 0x28232);
    case 0x28232:
        change_selection(target, true);
        compare_owner(target);
        return resume(62, CPU.z ? 0x28248 : REFOCUS);
    case 0x28248:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? REFOCUS : 0x28252);
    case 0x28252:
        change_bit(target + OBJECT_FLAGS2, 32, true);
        return resume(30, REFOCUS);
    case 0x2825c: return call_word(CPU.d[3], 0x48d24, 36, 0x28264);
    case 0x28264: return call_word(CPU.d[0], 0x1a934, 36, 0x2826c);
    case 0x2826c:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x28310 : 0x28274);
    case 0x28274: {
        uint32_t pos = m68k_read32(unit + POSITION);
        CPU.d[0] = (pos >> 8) & 255;
        CPU.d[2] = add16((pos >> 24) * 64, CPU.d[0]);
        return call_word(CPU.d[2], 0x4590, 160, 0x2829a);
    }
    case 0x2829a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x2830e : 0x2829e);
    case 0x2829e: return call(28, 0x9baa, 0x282a4);
    case 0x282a4: return call(28, 0x4c58, 0x282aa);
    case 0x282aa:
        m68k_write8(0xffbf7e, 1);
        return call_word(38, 0xa7d8, 60, 0x282bc);
    case 0x282bc:
        change_selection(unit, true);
        compare_owner(unit);
        return resume(62, CPU.z ? 0x282d0 : 0x28310);
    case 0x282d0:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? 0x28310 : 0x282d8);
    case 0x282d8:
        change_bit(unit + OBJECT_FLAGS2, 32, true);
        check_movement(unit);
        return resume(110, CPU.z ? 0x282f6 : 0x28302);
    case 0x282f6: case 0x28302:
        return call_word(pc == 0x282f6 ? 17 : 15, 0xa7d8, 40, pc + 10);
    case 0x28300: case 0x2830c: return resume(10, 0x28310);
    case 0x2830e:
        CPU.a[2] = 0;
        return resume(8, 0x28310);
    case 0x28310:
        m68k_write32(SELECTED_UNIT, unit);
        flags_logic32(m68k_read32(ACTIVE));
        return resume(50, CPU.z ? REFOCUS : 0x2831e);
    case 0x2831e:
        result(unit);
        return resume(14, CPU.z ? REFOCUS : 0x28322);
    case 0x28322:
        CPU.a[1] = m68k_read32(ACTIVE);
        change_selection(CPU.a[1], false);
        return resume(40, REFOCUS);
    case 0x2832e: return call_word(CPU.d[3], 0x1a96e, 36, 0x28336);
    case 0x28336:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x2833c : EXIT);
    case 0x2833c:
        flags_logic32(m68k_read32(SELECTED_UNIT));
        return resume(30, CPU.z ? 0x28346 : EXIT);
    case 0x28346:
        CPU.a[2] = m68k_read32(ACTIVE);
        result(CPU.a[2]);
        return resume(34, CPU.z ? EXIT : 0x28352);
    case 0x28352:
        compare_owner(unit);
        return resume(42, CPU.z ? 0x28360 : 0x2836a);
    case 0x28360:
        change_selection(unit, true);
        return resume(30, EXIT);
    case 0x2836a:
        m68k_write32(ACTIVE, m68k_read32(LAST_OWNED));
        flags_logic32(m68k_read32(LAST_OWNED));
        return resume(66, CPU.z ? EXIT : 0x2837e);
    case 0x2837e:
        CPU.a[1] = m68k_read32(LAST_OWNED);
        change_selection(CPU.a[1], true);
        return resume(50, EXIT);
    default: abort();
    }
}

/* B repeats a production order at an idle factory, backs out of a
 * placement or cancels unit targeting. Two yard items bypass the
 * insufficient-funds icon. */
static uint32_t repeat_build(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[3], flags = b + OBJECT_FLAGS2;
    switch (pc) {
    case 0x2838e:
        CPU.a[3] = m68k_read32(ACTIVE);
        CPU.a[2] = m68k_read32(SELECTED_UNIT);
        result(CPU.a[3]);
        return resume(54, CPU.z ? 0x284f0 : 0x283a0);
    case 0x283a0:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x283a6 : 0x284f0);
    case 0x283a6:
        compare_owner(b);
        return resume(42, CPU.z ? 0x283b6 : 0x284ca);
    case 0x283b6:
        word(2, lsl16(sx8(m68k_read8(b + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[2]));
        test_d2(CPU.a[0] + TYPE_FLAGS, 2);
        return resume(106, CPU.z ? 0x284ac : 0x283d6);
    case 0x283d6:
        test_d2(flags, SELECTED);
        return resume(38, CPU.z ? 0x284f0 : 0x283e4);
    case 0x283e4:
        CPU.d[2] = m68k_read16(flags) & 0x6000;
        flags_logic32(CPU.d[2]);
        return resume(46, CPU.z ? 0x28426 : 0x283f0);
    case 0x283f0:
        test_d2(flags, READY);
        return resume(38, CPU.z ? 0x284f0 : 0x283fe);
    case 0x283fe:
        byte(0, m68k_read8(b + OBJECT_TYPE));
        cmp8(CPU.d[0], 8);
        return resume(34, CPU.z ? 0x2840a : 0x28408);
    case 0x28408: return resume(10, 0x28418);
    case 0x2840a:
        change_selection(b, false);
        result(0);
        m68k_write32(ACTIVE, 0);
        return resume(48, 0x28418);
    case 0x28418:
        flags_logic32(m68k_read32(ACTIVE));
        return resume(30, CPU.z ? EXIT : 0x28422);
    case 0x28422: return resume(10, 0x284f0);
    case 0x28426:
        test_d2(b + OBJECT_FLAGS, 0x2000);
        return resume(38, CPU.z ? 0x28434 : 0x284f0);
    case 0x28434:
        test_d2(flags, 2);
        return resume(38, CPU.z ? 0x28442 : 0x284f0);
    case 0x28442:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x2844a : 0x2845a);
    case 0x2844a: case 0x28452:
        cmp16(m68k_read16(b + PRODUCT), pc == 0x2844a ? 1 : 14);
        return resume(30, CPU.z ? 0x28462 : pc + 8);
    case 0x2845a:
        flags_logic16(m68k_read16(0xffc724));
        return resume(26, CPU.z ? 0x28462 : 0x284a0);
    case 0x28462:
        slot_word(m68k_read16(b + PRODUCT));
        push_long(b);
        return call(58, 0xfa84, 0x2846e);
    case 0x2846e:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x2848e : 0x28474);
    case 0x28474:
        change_bit(flags, 64, true);
        m68k_write16(TITLE, 41);
        return call_word(13, 0xa7d8, 80, 0x2848c);
    case 0x2848c: case 0x2849e: case 0x284aa: return resume(10, 0x284f0);
    case 0x2848e: return call(28, 0x9cf0, 0x28494);
    case 0x28494: case 0x284a0: return call_word(47, 0xa7d8, 40, pc + 10);
    case 0x284ac:
        cmp8(m68k_read8(b + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0x284b4 : 0x284f0);
    case 0x284b4:
        test_d2(flags, 128);
        return resume(38, CPU.z ? 0x284f0 : 0x284c0);
    case 0x284c0:
        m68k_write16(PALACE_ARMED, 0);
        flags_logic16(0);
        return resume(30, 0x284f0);
    case 0x284ca:
        change_selection(b, false);
        CPU.a[3] = m68k_read32(LAST_OWNED);
        m68k_write32(ACTIVE, CPU.a[3]);
        result(CPU.a[3]);
        return resume(74, CPU.z ? 0x284f0 : 0x284e0);
    case 0x284e0: return call_word(38, 0xa7d8, 40, 0x284ea);
    case 0x284ea:
        change_selection(b, true);
        return resume(20, 0x284f0);
    default: abort();
    }
}

static uint32_t cancel_or_pause(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], b = CPU.a[3];
    switch (pc) {
    case 0x284f0:
        result(unit);
        return resume(14, CPU.z ? EXIT : 0x284f6);
    case 0x284f6:
        test_d2(unit + OBJECT_FLAGS2, 128);
        return resume(38, CPU.z ? 0x28518 : 0x28502);
    case 0x28502:
        m68k_write8(unit + 15, 0);
        CPU.a[2] += POSITION;
        slot_long(CPU.a[2]);
        return call(72, 0xa786, 0x28514);
    case 0x28514: return resume(10, EXIT);
    case 0x28518:
        change_selection(unit, false);
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(76, 0x4c58, 0x2852c);
    case 0x2852c: case 0x2854c:
        result(b);
        return resume(14, CPU.z ? EXIT : pc + 6);
    case 0x28532:
        compare_owner(b);
        return resume(42, CPU.z ? 0x2854c : 0x28540);
    case 0x28540:
        CPU.a[3] = m68k_read32(LAST_OWNED);
        m68k_write32(ACTIVE, CPU.a[3]);
        flags_logic32(CPU.a[3]);
        return resume(40, 0x2854c);
    case 0x28552:
        change_selection(b, true);
        return resume(30, EXIT);
    case 0x2855c: return call_word(1, 0x20da2, 40, 0x28566);
    case 0x28566:
        m68k_write16(0xffc14c, CPU.d[0]);
        cmp16(m68k_read16(0xffc14c), 3);
        return resume(50, CPU.z ? 0x28576 : 0x28588);
    case 0x28576: return call(28, 0x215bc, 0x2857c);
    case 0x2857c:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x28588 : 0x28580);
    case 0x28580:
        /* A valid campaign password leaves the stand-alone match. */
        if (skirmish.active) skirmish = (struct skirmish_config){0};
        m68k_write16(0xffc14c, 1);
        flags_logic16(1);
        return resume(20, 0x28588);
    case 0x28588:
        cmp16(m68k_read16(0xffc14c), 3);
        return resume(34, CPU.z ? 0x28594 : EXIT);
    case 0x28594: return resume(10, 0x2855c);
    default: abort();
    }
}

static void building_outline(uint32_t b) {
    word(2, lsl16(sx8(m68k_read8(b + OBJECT_TYPE)), 2));
    CPU.a[0] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[2]));
    CPU.a[1] = 0xc7efe;
    uint16_t footprint = m68k_read16(CPU.a[0] + FOOTPRINT);
    word(2, add16(footprint, footprint));
    word(4, m68k_read16(CPU.a[1] + sx16(CPU.d[2])));
}

/* The idle path chooses an outline for the current object. Negative
 * cursor IDs select the alternate descriptor set at $4B34. */
static uint32_t idle_outline(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], b = CPU.a[3];
    switch (pc) {
    case 0x28596:
        CPU.d[3] = 0;
        CPU.a[3] = m68k_read32(ACTIVE);
        CPU.a[2] = m68k_read32(SELECTED_UNIT);
        cmp32(CPU.a[3], 0);
        return resume(64, CPU.z ? 0x286fe : 0x285aa);
    case 0x285aa:
        cmp32(unit, CPU.d[3]);
        return resume(16, CPU.z ? 0x285b0 : 0x286fe);
    case 0x285b0:
        compare_owner(b);
        return resume(42, CPU.z ? 0x285c0 : 0x286fe);
    case 0x285c0: case 0x285d8:
        CPU.d[2] = CPU.d[3];
        move_word(2, m68k_read16(b + OBJECT_FLAGS2));
        CPU.z = !(CPU.d[2] & (pc == 0x285c0 ? SELECTED : READY));
        if (pc == 0x285c0) return resume(34, CPU.z ? 0x286fe : 0x285ce);
        return resume(34, CPU.z ? 0x28672 : 0x285e6);
    case 0x285ce:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x285d8 : 0x28672);
    case 0x285e6:
        word(2, lsl16(m68k_read16(b + PRODUCT), 2));
        CPU.a[0] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[2]));
        word(3, m68k_read16(CPU.a[0] + FOOTPRINT));
        CPU.a[0] = 0xc7ea2;
        word(2, lsl16(CPU.d[3], 2));
        slot_word(m68k_read16(CPU.a[0] + sx16(CPU.d[2])));
        CPU.a[0] = 0xc7ea0;
        word(2, lsl16(CPU.d[3], 2));
        push_word(m68k_read16(CPU.a[0] + sx16(CPU.d[2])));
        result(0);
        push_word(0);
        push_word(0);
        return call(246, 0x4da8, 0x28622);
    case 0x28622:
        CPU.a[7] += 6;
        slot_word(m68k_read16(b + PRODUCT));
        push_word(m68k_read16(CELL));
        return call(82, 0xf0fc, 0x28634);
    case 0x28634:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x2863a : 0x2863c);
    case 0x2863a:
        word(3, add16(CPU.d[3], 7));
        return resume(8, 0x2863c);
    case 0x2863c:
        CPU.a[1] = 0xc7ee2;
        word(3, add16(CPU.d[3], CPU.d[3]));
        move_word(3, m68k_read16(CPU.a[1] + sx16(CPU.d[3])));
        return call(66, 0x4cbe, 0x2864e);
    case 0x2864e:
        flags_logic16(m68k_read16(0xffc258));
        return resume(26, CPU.n ? 0x28664 : 0x28656);
    case 0x28656:
        word(2, add16(m68k_read16(0xffc258), 1));
        word(2, sub16(0, CPU.d[2]));
        move_word(3, CPU.d[2]);
        return resume(42, 0x28666);
    case 0x28664:
        move_word(4, CPU.d[3]);
        return resume(4, 0x28666);
    case 0x28666: return call(28, 0x4c58, 0x2866c);
    case 0x2866c:
        slot_word(CPU.d[4]);
        return resume(18, 0x287c4);
    case 0x28672: case 0x286fe: return call(28, 0x4d16, pc + 6);
    case 0x28678: case 0x28704:
        slot_word(200);
        push_word(296);
        result(24);
        push_word(24);
        push_word(24);
        return call(82, 0x4da8, pc + 20);
    case 0x2868c:
        CPU.a[7] += 6;
        building_outline(b);
        cmp8(m68k_read8(b + OBJECT_TYPE), 2);
        return resume(164, CPU.z ? 0x286b8 : 0x286da);
    case 0x286b8:
        test_d2(b + OBJECT_FLAGS2, 128);
        return resume(38, CPU.z ? 0x286da : 0x286c4);
    case 0x286c4:
        flags_logic16(m68k_read16(PALACE_ARMED));
        return resume(26, CPU.z ? 0x286da : 0x286cc);
    case 0x286cc:
        test_d2(b + OBJECT_FLAGS2, 256);
        return resume(38, CPU.z ? 0x286d8 : 0x286da);
    case 0x286d8:
        CPU.d[3] = 5;
        flags_logic32(5);
        return resume(8, 0x286da);
    case 0x286da: return call(28, 0x4c58, 0x286e0);
    case 0x286e0:
        m68k_write32(0xffbf5a, m68k_read32(b + POSITION));
        slot_word(CPU.d[4]);
        push_word(CPU.d[3]);
        return call(78, 0x4b34, 0x286f2);
    case 0x286f2:
        CPU.a[7] += 2;
        return call(44, 0x4de4, 0x286fa);
    case 0x286fa: return resume(10, EXIT);
    default: abort();
    }
}

static uint32_t idle_cursor(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], b = CPU.a[3];
    switch (pc) {
    case 0x28718:
        CPU.a[7] += 6;
        result(unit);
        return resume(30, CPU.z ? 0x2876c : 0x2871e);
    case 0x2871e:
        CPU.d[4] = 6;
        test_d2(unit + OBJECT_FLAGS2, SELECTED);
        return resume(46, CPU.z ? EXIT : 0x2872e);
    case 0x2872e:
        compare_owner(unit);
        return resume(42, CPU.z ? 0x2873c : 0x28748);
    case 0x2873c:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? 0x28748 : 0x28744);
    case 0x28744:
        CPU.d[3] = 5;
        flags_logic32(5);
        return resume(18, 0x2874a);
    case 0x28748:
        CPU.d[4] = 29;
        flags_logic32(29);
        return resume(8, 0x2874a);
    case 0x2874a: case 0x2876c: case 0x287ba: return call(28, 0x4c58, pc + 6);
    case 0x28750:
        slot_word(CPU.d[4]);
        push_word(CPU.d[3]);
        return call(46, 0x4b34, 0x2875a);
    case 0x2875a: case 0x287a8: {
        CPU.a[7] += 2;
        uint32_t pos = m68k_read32((pc == 0x2875a ? unit : b) + POSITION);
        m68k_write32(0xffbf5a, pos);
        flags_logic32(pos);
        return call(76, 0x4de4, pc + 16);
    }
    case 0x2876a: case 0x287b8: return resume(10, EXIT);
    case 0x28772:
        result(b);
        return resume(14, CPU.z ? 0x287ba : 0x28776);
    case 0x28776:
        change_selection(b, true);
        building_outline(b);
        slot_word(CPU.d[4]);
        push_word(CPU.d[3]);
        return call(184, 0x4b34, 0x287a8);
    case 0x287c0:
        slot_word(-1);
        return resume(12, 0x287c4);
    case 0x287c4:
        push_word(CPU.d[3]);
        return call(38, 0x4b34, 0x287cc);
    case 0x287cc:
        CPU.a[7] += 2;
        return resume(16, EXIT);
    case 0x287ce:
        move_word(0, CPU.d[5]);
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(104);
    default: abort();
    }
}

native_fn mission_command_lookup(uint32_t pc) {
    if (pc < 0x27b4c || pc > EXIT) return NULL;
    if (pc < 0x27c18) return command_start;
    if (pc < 0x27d5c) return select_building;
    if (pc < TRY_UNIT) return place_or_launch;
    if (pc < 0x27f8e) return unit_command;
    if (pc < 0x28016) return deploy_command;
    if (pc < 0x2813e) return choose_order;
    if (pc < 0x28202) return confirm_order;
    if (pc < 0x2838e) return select_unit;
    if (pc < 0x284f0) return repeat_build;
    if (pc < 0x28596) return cancel_or_pause;
    if (pc < 0x28718) return idle_outline;
    return idle_cursor;
}
