/* $00E6CC. A wall or slab is a temporary production record. Placement
 * turns it into terrain and releases the record. Other structures retain
 * it, attach their script and occupy every cell of their footprint. */
#include "unit_internal.h"

enum {
    SLAB_TILE = 0xffc230, WALL_BASE = 0xffc234, OVERRIDE = 0xffc148,
    SCRIPT = 0x16, SCRIPT_INFO = 0xffc1c8, WINDTRAPS = 0x1e, BUILT = 14
};

/* The inlined expression uses the tile center. Keep the final ADD.L's
 * extend bit and the extracted X coordinate in the source register. */
static void center(uint16_t cell, unsigned reg) {
    uint32_t x = cell & 63;
    CPU.d[0] = 10;
    CPU.d[reg] = x;
    CPU.d[2] = add32(((cell & 0xfc0u) << 18) | (x << 8), 0x800080);
}

static void footprint(unsigned count, unsigned offsets) {
    uint16_t layout = m68k_read16(CPU.a[2] + FOOTPRINT);
    if (count) {
        CPU.a[0] = FOOTPRINT_SIZES;
        word(count, m68k_read16(FOOTPRINT_SIZES + sx16(layout * 2)));
    }
    word(0, layout * 2);
    word(2, add16(layout * 16, layout * 2));
    CPU.a[offsets] = FOOTPRINT_CELLS + sx16(CPU.d[2]);
}

static void paint(uint16_t cell, bool wall, unsigned reg) {
    uint32_t offset = sx16(cell) << 2;
    if (!wall) CPU.d[2] = offset;
    uint32_t tile = m68k_read32(TILE_MAP) + offset;
    uint16_t ground = wall ? m68k_read16(WALL_BASE) + 1 : m68k_read16(SLAB_TILE);
    word(2, (ground & 511) | (m68k_read16(tile) & ~511));
    m68k_write16(tile, CPU.d[2]);
    tile = m68k_read32(TILE_MAP) + offset;
    m68k_write8(tile + 2, m68k_read8(tile + 2) & 0xf8);
    byte(2, m68k_read8(CPU.a[3] + HOUSE));
    CPU.d[0] = lsl32(sx16(cell), 2);
    CPU.a[reg] = m68k_read32(TILE_MAP);
    tile = CPU.a[reg] + CPU.d[0];
    m68k_write8(tile + 2, m68k_read8(tile + 2) | CPU.d[2]);
    word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
    cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
}

static uint32_t construct(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[3], type = CPU.a[2];
    switch (pc) {
    case 0xe6cc:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.a[3] = m68k_read32(CPU.a[7] + 40);
        word(4, m68k_read16(CPU.a[7] + 44));
        result(CPU.a[3]);
        return resume(134, CPU.z ? 0xe6de : 0xe6e4);
    case 0xe6de: case 0xe6ea: case 0xe822: case 0xe868: case 0xe81c:
        result(pc == 0xe81c);
        return resume(18, 0xeda6);
    case 0xe6e4:
        cmp16(CPU.d[4], 0xffff);
        return resume(22, CPU.z ? 0xe6ea : 0xe6f0);
    case 0xe6f0:
        CPU.a[2] = building_type(b);
        cmp8(m68k_read8(b + OBJECT_TYPE), 14);
        return resume(98, CPU.z ? 0xe70c : 0xe828);
    case 0xe70c:
        slot_word(14);
        push_word(CPU.d[4]);
        return call(50, 0xf0fc, 0xe718);
    case 0xe718: case 0xe8ba: case 0xe9ec:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        if (!CPU.z) return resume(30, pc + 8);
        return resume(30, pc == 0xe718 ? 0xe822 : pc == 0xe8ba ? 0xe9b0 : 0xead6);
    case 0xe720:
        paint(CPU.d[4], true, 1);
        return resume(298, CPU.z ? 0xe778 : 0xe7aa);
    case 0xe8c2: case 0xe9f4:
        paint(CPU.d[5], false, pc == 0xe9f4);
        if (pc == 0xe8c2) return resume(290, CPU.z ? 0xe918 : 0xe94a);
        return resume(290, CPU.z ? 0xea4a : 0xea8e);
    case 0xe778: case 0xe918: case 0xea4a:
        slot_word(1);
        center(CPU.d[pc == 0xe778 ? 4 : 5], 0);
        push_long(CPU.d[2]);
        return call(186, 0x19ffe, pc + 0x30);
    case 0xe7a8: case 0xe948: case 0xebee:
        CPU.a[7] += 4;
        return resume(16, pc + 2);
    case 0xe7aa: case 0xe94a:
        slot_word(CPU.d[pc == 0xe7aa ? 4 : 5]);
        return call(36, 0x1afe6, pc + 8);
    case 0xe7b2: case 0xe952:
        flags_logic16(CPU.d[0]);
        return resume(14, pc + (CPU.z ? 22 : 4));
    case 0xe7b6: case 0xe956: case 0xea7a: {
        if (pc == 0xea7a) CPU.a[7] += 4;
        CPU.d[2] = lsl32(sx16(CPU.d[pc == 0xe7b6 ? 4 : 5]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        uint32_t tile = CPU.a[1] + CPU.d[2];
        uint16_t ground = m68k_read16(tile) & 511;
        m68k_write16(tile, ground);
        flags_logic16(ground);
        return pc == 0xea7a ? resume(82, 0xea8e) : resume(66, pc + 18);
    }
    case 0xe7c8: case 0xe968: case 0xea8e: case 0xec2c: {
        unsigned reg = pc == 0xe7c8 ? 4 : pc == 0xec2c ? 6 : 5;
        CPU.d[reg] = sx16(CPU.d[reg]);
        slot_long(CPU.d[reg]);
        return call(44, 0xb2ba, pc + 10);
    }
    case 0xe7d2: case 0xe972: case 0xea98:
        center(CPU.d[pc == 0xe7d2 ? 4 : 5], 0);
        slot_long(CPU.d[2]);
        return call(172, 0xb750, pc + 44);
    case 0xe7fe:
        slot_word(1);
        push_word(CPU.d[4]);
        return call(50, 0xedae, 0xe80a);
    case 0xe80a:
        CPU.a[7] += 2;
        slot_word(CPU.d[4]);
        return call(52, 0x5ede, 0xe814);
    case 0xe814: case 0xeae2:
        slot_long(b);
        return call(40, 0xba52, pc + 8);
    case 0xe828:
        word(0, sx8(m68k_read8(b + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0xe848 : 0xe836);
    case 0xe836: case 0xe848:
        word(0, sx8(m68k_read8(b + OBJECT_TYPE)));
        slot_word(CPU.d[0]);
        push_word(CPU.d[4]);
        return call(62, pc == 0xe836 ? 0xf4be : 0xf0fc, pc + 16);
    case 0xe846:
        return resume(10, 0xe858);
    case 0xe858:
        CPU.a[7] += 2;
        move_word(3, CPU.d[0]);
        return resume(34, CPU.z ? 0xe860 : 0xe86e);
    case 0xe860:
        flags_logic16(m68k_read16(OVERRIDE));
        return resume(26, CPU.z ? 0xe868 : 0xe86e);
    case 0xe86e:
        flags_logic8(m68k_read8(b + OBJECT_TYPE));
        return resume(22, CPU.z ? 0xe87e : 0xe874);
    case 0xe874:
        cmp8(m68k_read8(b + OBJECT_TYPE), 1);
        return resume(30, CPU.z ? 0xe87e : 0xeaf0);
    case 0xe87e:
        CPU.d[6] = 0;
        footprint(7, 4);
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(138, 0xe9b2);
    case 0xe8aa: case 0xe9dc: {
        unsigned reg = pc == 0xe8aa ? 4 : 2;
        word(5, add16(CPU.d[4], m68k_read16(CPU.a[reg])));
        CPU.a[reg] += 2;
        slot_word(0);
        push_word(CPU.d[5]);
        return call(62, 0xf0fc, pc + 16);
    }
    case 0xe99e: case 0xeac4:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        push_word(CPU.d[5]);
        return call(64, 0x19a8c, pc + 14);
    case 0xe9ac: case 0xead2:
        CPU.a[7] += 4;
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(24, pc + 4);
    case 0xe9b0: case 0xead6: case 0xec60: case 0xed2e: {
        unsigned reg = pc < 0xec60 ? 3 : pc == 0xec60 ? 5 : 6;
        word(reg, add16(CPU.d[reg], 1));
        return resume(8, pc + 2);
    }
    case 0xe9b2: case 0xead8:
        cmp16(CPU.d[3], CPU.d[7]);
        return resume(14, cond_lt() ? (pc == 0xe9b2 ? 0xe8aa : 0xe9dc) : pc + 6);
    case 0xe9b8:
        cmp8(m68k_read8(b + OBJECT_TYPE), 1);
        return resume(30, CPU.z ? 0xe9c2 : 0xeade);
    case 0xe9c2:
        /* One more sweep for cells made accessible by the first pass. */
        footprint(0, 2);
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(84, 0xead8);
    case 0xeade:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0xeaea : 0xeae2);
    case 0xeaea:
        move_word(0, CPU.d[6]);
        return resume(14, 0xeda6);
case 0xeaf0:
        m68k_write8(b + 5, m68k_read8(b + 5) & ~4);
        center(CPU.d[4], 0);
        m68k_write32(b + POSITION, CPU.d[2] & 0xff00ff00);
        m68k_write16(b + 0x4e, 0);
        m68k_write16(b + HIT_POINTS, m68k_read16(type + MAX_HIT_POINTS));
        word(0, sx8(m68k_read8(b + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(284, CPU.z ? 0xeb40 : 0xeb48);
    case 0xeb40:
        m68k_write8(b + VISIBILITY, 255);
        flags_logic8(255);
        return resume(30, 0xeb58);
    case 0xeb48: {
        CPU.d[0] = sx8(m68k_read8(b + HOUSE));
        CPU.d[2] = lsl32(1, CPU.d[0] & 63);
        uint8_t mask = CPU.d[2] | m68k_read8(b + VISIBILITY);
        m68k_write8(b + VISIBILITY, mask);
        flags_logic8(mask);
        return resume(56, 0xeb58);
    }
    case 0xeb58:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.n ? 0xeb5c : 0xeb96);
    case 0xeb5c: {
        word(3, -CPU.d[3]);
        slot_word(CPU.d[3]);
        CPU.a[0] = FOOTPRINT_SIZES;
        uint16_t layout = m68k_read16(type + FOOTPRINT);
        word(2, add16(layout, layout));
        push_word(m68k_read16(CPU.a[0] + sx16(CPU.d[2])));
        return call(96, 0x199f6, 0xeb76);
    }
    case 0xeb76:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        word(2, asr16(m68k_read16(type + MAX_HIT_POINTS), 1));
        push_word(CPU.d[2]);
        return call(88, 0x199d8, 0xeb88);
    case 0xeb88: {
        CPU.a[7] += 2;
        m68k_write16(b + HIT_POINTS, sub16(m68k_read16(b + HIT_POINTS), CPU.d[0]));
        uint8_t flags = m68k_read8(b + OBJECT_FLAGS);
        CPU.z = !(flags & 4);
        m68k_write8(b + OBJECT_FLAGS, flags | 4);
        return resume(58, 0xeb9c);
    }
    case 0xeb96: {
        uint16_t hp = m68k_read16(type + MAX_HIT_POINTS);
        m68k_write16(b + HIT_POINTS, hp);
        flags_logic16(hp);
        return resume(20, 0xeb9c);
    }
    case 0xeb9c:
        m68k_write16(b + 0x5e, m68k_read16(type + MAX_HIT_POINTS));
        slot_long(SCRIPT_INFO);
        save(b + SCRIPT);
        return call(92, 0x16e78, 0xebb2);
    case 0xebb2:
        CPU.a[7] += 4;
        m68k_write16(b + 0x22, 0);
        m68k_write16(b + OBJECT_LINK, 0);
        cmp16(CPU.d[4], 0xffff);
        return resume(70, CPU.z ? 0xebf0 : 0xebc6);
    case 0xebc6:
        m68k_write16(b + 0x14, 0);
        slot_long(m68k_read32(b + 0x1a));
        save(b + SCRIPT);
        return call(92, 0x16e78, 0xebda);
    case 0xebda:
        CPU.a[7] += 4;
        word(2, sx8(m68k_read8(b + OBJECT_TYPE)));
        slot_word(CPU.d[2]);
        save(b + SCRIPT);
        return call(92, 0x16e9c, 0xebee);
    case 0xebf0: case 0xecce: {
        bool first = pc == 0xebf0;
        footprint(first ? 3 : 5, 4);
        CPU.d[first ? 5 : 6] = 0;
        flags_logic32(0);
        return resume(134, first ? 0xec62 : 0xed30);
    }
    case 0xec18:
        word(6, add16(CPU.d[4], m68k_read16(CPU.a[4])));
        CPU.a[4] += 2;
        slot_word(CPU.d[6]);
        return call(48, 0x1a934, 0xec24);
    case 0xec24:
        slot_long(CPU.a[0]);
        return call(40, 0x4706a, 0xec2c);
    case 0xec36: case 0xed04: {
        unsigned reg = pc == 0xec36 ? 6 : 3;
        center(CPU.d[reg], reg);
        slot_long(CPU.d[2]);
        return call(168, 0xb750, pc + 42);
    }
    case 0xec62:
        cmp16(CPU.d[5], CPU.d[3]);
        return resume(14, cond_lt() ? 0xec18 : 0xec66);
    case 0xec66:
        cmp8(m68k_read8(b + OBJECT_TYPE), 9);
        return resume(30, CPU.z ? 0xec6e : 0xec80);
    case 0xec6e: case 0xec88:
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, pc == 0xec6e ? 0x2291e : 0x1048c, pc + 14);
    case 0xec7c: {
        uint32_t count = CPU.a[0] + WINDTRAPS;
        m68k_write16(count, add16(m68k_read16(count), 1));
        return resume(16, 0xec80);
    }
    case 0xec80:
        flags_logic16(m68k_read16(OVERRIDE));
        return resume(26, CPU.z ? 0xec88 : 0xec96);
    case 0xec96:
        cmp8(m68k_read8(b + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0xec9e : 0xecce);
    case 0xec9e:
        byte(0, m68k_read8(b + HOUSE));
        flags_logic8(CPU.d[0]);
        return resume(22, CPU.z ? 0xecb8 : 0xeca4);
    case 0xeca4: case 0xecaa: case 0xecb0:
        cmp8(CPU.d[0], pc == 0xeca4 ? 1 : pc == 0xecaa ? 2 : 4);
        return resume(22, !CPU.z ? pc + 6 : pc == 0xeca4 ? 0xecc0 : pc == 0xecaa ? 0xecc8 : 0xecb8);
    case 0xecb6:
        return resume(10, 0xecce);
    case 0xecb8: case 0xecc0: case 0xecc8: {
        uint16_t power = pc == 0xecb8 ? 18 : pc == 0xecc0 ? 3 : 6;
        m68k_write16(b + 0x52, power);
        flags_logic16(power);
        return resume(pc == 0xecc8 ? 16 : 26, 0xecce);
    }
    case 0xecf6:
        CPU.d[3] = sx16(add16(CPU.d[4], m68k_read16(CPU.a[4])));
        CPU.a[4] += 2;
        slot_long(CPU.d[3]);
        return call(56, 0xb2ba, 0xed04);
    case 0xed30:
        cmp16(CPU.d[6], CPU.d[5]);
        return resume(14, cond_lt() ? 0xecf6 : 0xed34);
    case 0xed34: {
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        push_word(m68k_read16(type + FOOTPRINT));
        uint32_t pos = m68k_read32(b + POSITION);
        CPU.d[0] = (pos >> 8) & 255;
        CPU.d[2] = add16((pos >> 24) * 64, CPU.d[0]);
        push_word(CPU.d[2]);
        push_word(0);
        push_word(m68k_read16(type + 0x3e));
        return call(236, 0xae58, 0xed6e);
    }
    case 0xed6e:
        CPU.a[7] += 8;
        slot_long(b);
        return call(56, 0x1086c, 0xed78);
    case 0xed78:
        slot_long(b);
        return call(40, 0xef22, 0xed80);
    case 0xed80:
        CPU.d[2] = sx8(m68k_read8(b + OBJECT_TYPE));
        CPU.d[0] = lsl32(1, CPU.d[2] & 63);
        push_long(CPU.d[0]);
        word(0, sx8(m68k_read8(b + HOUSE)));
        push_word(CPU.d[0]);
        return call(112, 0x2291e, 0xed9c);
    case 0xed9c:
        CPU.a[7] += 2;
        CPU.d[0] = restore();
        m68k_write32(CPU.a[0] + BUILT, m68k_read32(CPU.a[0] + BUILT) | CPU.d[0]);
        result(1);
        return resume(56, 0xeda6);
    case 0xeda6:
        CPU.a[7] += 4;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

native_fn building_place_lookup(uint32_t pc) {
    if (pc >= 0xe6cc && pc <= 0xeda6) return construct;
    return NULL;
}
