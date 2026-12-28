/* Ground effects from an impact. A spice bloom restores the underlying
 * tile, removes the unit standing on it and scatters spice around it.
 * The harvester loss path calls the scatter loop with a smaller radius. */
#include "unit_internal.h"

enum { CACHE = 0xff6c98, FOG = 0xffc224, REVEAL = 0xffc148, CLASS = 0x57e6, SPICE = 0x1a518 };

/* Restore only the nine ground bits, leaving any overlay in place. */
static void restore_ground(unsigned tile_reg, unsigned map_reg) {
    uint32_t tile = sx16(CPU.d[tile_reg]);
    CPU.a[map_reg ^ 1] = CACHE + tile;
    CPU.d[0] = lsl32(tile, 2);
    CPU.a[map_reg] = m68k_read32(TILE_MAP) + CPU.d[0];
    word(2, m68k_read8(CPU.a[map_reg ^ 1]));
    word(0, add16(m68k_read16(CPU.a[map_reg]) & 0xfe00, CPU.d[2]));
    m68k_write16(CPU.a[map_reg], CPU.d[0]);
}

static uint32_t bloom(void) {
    switch (m68k_cur_block) {
    case 0x1ac18:
        save(CPU.d[3]);
        word(3, m68k_read16(CPU.a[7] + 8));
        flags_logic16(m68k_read16(REVEAL));
        return resume(52, CPU.z ? 0x1ac26 : 0x1ac9a);
    case 0x1ac26:
        push_word(CPU.d[3]);
        return call(34, 0x1a934, 0x1ac2c);
    case 0x1ac2c:
        CPU.a[7] += 2;
        push_long(CPU.a[0]);
        return call(58, 0x4706a, 0x1ac36);
    case 0x1ac36:
        CPU.a[7] += 4;
        restore_ground(3, 1);
        push_word(0);
        push_word(0);
        CPU.d[0] = CPU.d[3] & 63;
        CPU.d[2] = add32(((CPU.d[3] & 0xfc0) << 18) | (CPU.d[0] << 8), 0x800080);
        push_long(CPU.d[2]);
        push_word(19);
        return call(368, 0xa934, 0x1ac96);
    case 0x1ac96:
        CPU.a[7] += 10;
        return resume(16, 0x1ac9a);
    case 0x1ac9a:
        word(0, m68k_read16(CPU.a[7] + 10));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(38, CPU.z ? 0x1aca6 : 0x1acb2);
    case 0x1aca6:
        push_word(36);
        return call(42, 0xa8de, 0x1acb0);
    case 0x1acb0:
        CPU.a[7] += 2;
        return resume(16, 0x1acb2);
    case 0x1acb2:
        push_word(5);
        push_word(CPU.d[3]);
        return call(52, 0x1acc4, 0x1acbe);
    case 0x1acbe:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(44);
    default: abort();
    }
}

/* The square scan is filtered by distance. Consume a random value
 * only on the perimeter. The center gets a second change after the
 * scan, even when its original terrain was already normal spice. */
static uint32_t scatter(void) {
    switch (m68k_cur_block) {
    case 0x1acc4:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[7] + 44));
        move_word(4, m68k_read16(CPU.a[7] + 46));
        return resume(134, CPU.z ? 0x1ad64 : 0x1acd6);
    case 0x1acd6:
        CPU.a[2] = CPU.d[3] & 63;
        word(0, asr16(CPU.d[3] & 0xfc0, 6));
        CPU.a[4] = sx16(CPU.d[0]);
        word(7, sub16(0, CPU.d[4]));
        return resume(76, 0x1ad54);
    case 0x1acf0:
        word(6, sub16(0, CPU.d[4]));
        CPU.d[7] = sx16(CPU.d[7]);
        CPU.d[0] = lsl32(add32(sx16(CPU.a[4]), CPU.d[7]), 6);
        CPU.a[5] = CPU.d[0];
        return resume(58, 0x1ad4e);
    case 0x1ad02:
        word(0, add16(CPU.a[2], CPU.d[6]));
        word(2, add16(CPU.a[5], CPU.d[0]));
        word(5, CPU.d[2]);
        slot_word(CPU.d[5]);
        push_word(CPU.d[3]);
        return call(66, 0x114ec, 0x1ad16);
    case 0x1ad16:
        CPU.a[7] += 2;
        CPU.a[3] = sx16(CPU.d[0]);
        cmp16(CPU.d[0], CPU.d[4]);
        return resume(38, cond_lt() ? 0x1ad32 : 0x1ad20);
    case 0x1ad20:
        word(0, CPU.a[3]);
        cmp16(CPU.d[0], CPU.d[4]);
        return resume(18, CPU.z ? 0x1ad26 : 0x1ad4c);
    case 0x1ad26:
        return call(28, 0x4396, 0x1ad2c);
    case 0x1ad2c:
        CPU.z = !(CPU.d[0] & 1);
        return resume(18, CPU.z ? 0x1ad4c : 0x1ad32);
    case 0x1ad32:
        slot_word(CPU.d[5]);
        return call(36, CLASS, 0x1ad3a);
    case 0x1ad3a:
        cmp16(CPU.d[0], 8);
        return resume(22, CPU.z ? 0x1ad4c : 0x1ad40);
    case 0x1ad40: case 0x1ad58:
        slot_word(1);
        push_word(CPU.d[m68k_cur_block == 0x1ad40 ? 5 : 3]);
        return call(46, SPICE, m68k_cur_block + 10);
    case 0x1ad4a: case 0x1ad62:
        CPU.a[7] += 2;
        return resume(16, m68k_cur_block + 2);
    case 0x1ad4c:
        word(6, add16(CPU.d[6], 1));
        return resume(8, 0x1ad4e);
    case 0x1ad4e:
        cmp16(CPU.d[6], CPU.d[4]);
        return resume(14, cond_le() ? 0x1ad02 : 0x1ad52);
    case 0x1ad52:
        word(7, add16(CPU.d[7], 1));
        return resume(8, 0x1ad54);
    case 0x1ad54:
        cmp16(CPU.d[7], CPU.d[4]);
        return resume(14, cond_le() ? 0x1acf0 : 0x1ad58);
    case 0x1ad64:
        CPU.a[7] += 4;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}
/* Both impact paths preserve D3..D5. The main entry has eight extra
 * bytes reserved for calls. Keep the table jumps in guest space. */
static uint32_t finish(unsigned locals, unsigned cycles) {
    CPU.a[7] += locals;
    for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
    return return_to_caller(cycles);
}

static uint32_t branch(uint32_t table) {
    CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
    move_word(0, m68k_read16(table + CPU.d[0]));
    return resume(40, table + sx16(CPU.d[0]));
}

static void adjacent(int offset) {
    uint32_t tile = sx16(CPU.d[4]);
    CPU.d[2] = offset < 0 ? sub32(tile, -offset) : add32(tile, offset);
}

/* A hit on normal spice thins any thick neighbors first. D3 holds
 * the overlay number, not the terrain class, at the final test. */
static uint32_t thin(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2750c: case 0x27538: case 0x27564: case 0x27598: {
        int delta = pc == 0x2750c ? 1 : pc == 0x27538 ? -1 : pc == 0x27564 ? 64 : -64;
        adjacent(delta);
        slot_word(CPU.d[2]);
        return call(pc < 0x27564 ? 60 : 68, CLASS, pc + (pc < 0x27564 ? 14 : 18));
    }
    case 0x2751a: case 0x27546: case 0x27576: case 0x275aa:
        cmp16(CPU.d[0], 9);
        return resume(22, pc + (CPU.z ? 6 : pc < 0x27576 ? 30 : 34));
    case 0x27520: case 0x2754c: case 0x2757c: case 0x275b0: {
        int delta = pc == 0x27520 ? 1 : pc == 0x2754c ? -1 : pc == 0x2757c ? 64 : -64;
        slot_word(0xffff);
        adjacent(delta);
        push_word(CPU.d[2]);
        return call(pc < 0x2757c ? 74 : 82, SPICE, pc + (pc < 0x2757c ? 18 : 22));
    }
    case 0x27532: case 0x2755e: case 0x27592: case 0x275c6:
        CPU.a[7] += 2;
        cmp16(CPU.d[3], 9);
        return resume(28, pc + 6);
    case 0x275cc:
        cmp16(CPU.d[3], 9);
        return resume(22, CPU.z ? 0x27600 : 0x275d2);
    case 0x275d2:
        slot_word(0xffff);
        push_word(CPU.d[4]);
        return call(50, SPICE, 0x275de);
    case 0x275de:
        CPU.a[7] += 2;
        return resume(26, 0x27600);
    default: abort();
    }
}

static uint32_t impact(void) {
    switch (m68k_cur_block) {
    case 0x273ea:
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        CPU.d[4] = position_tile(m68k_read32(CPU.a[7] + 24));
        word(0, CPU.d[4] & 0xfff);
        cmp16(CPU.d[4], CPU.d[0]);
        return resume(202, CPU.z ? 0x2741c : 0x27418);
    case 0x27418: case 0x274f4: case 0x275f6:
        return resume(10, 0x27600);
    case 0x2741c:
        slot_word(CPU.d[4]);
        return call(36, 0x1afe6, 0x27424);
    case 0x27424:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x27600 : 0x2742a);
    case 0x2742a:
        slot_word(CPU.d[4]);
        return call(36, CLASS, 0x27432);
    case 0x27432:
        word(5, CPU.d[0]);
        CPU.a[0] = TERRAIN_INFO + 16;
        word(2, lsl16(CPU.d[0], 2));
        word(0, sub16(lsl16(CPU.d[2], 3), CPU.d[2]));
        CPU.a[1] = 0xc7edc;
        word(0, m68k_read16(CPU.a[0] + sx16(CPU.d[0])));
        word(0, add16(CPU.d[0], CPU.d[0]));
        word(3, m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        cmp16(CPU.d[3], 0xffff);
        return resume(138, CPU.z ? 0x27600 : 0x2745c);
    case 0x2745c:
        CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.d[2] = 9;
        CPU.d[3] = m68k_read16(CPU.a[1] + sx16(CPU.d[4])*4) >> 9;
        CPU.d[0] = sub32(m68k_read16(FOG), 16);
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(172, cond_le() ? 0x27498 : 0x2748e);
    case 0x2748e:
        cmp16(CPU.d[3], m68k_read16(FOG));
        return resume(26, cond_ls() ? 0x27600 : 0x27498);
    case 0x27498:
        CPU.d[0] = sub32(sx16(CPU.d[5]), 8);
        return resume(34, CPU.n ? 0x275e2 : 0x274a2);
    case 0x274a2:
        cmp32(CPU.d[0], 6);
        return resume(32, cond_gt() ? 0x275e2 : 0x274ac);
    case 0x274ac:
        return branch(0x274b6);
    case 0x274c4:
        restore_ground(4, 0);
        slot_word(CPU.d[4]);
        return call(172, 0x5ede, 0x274f4);
    case 0x274f8:
        slot_word(m68k_read16(PLAYER_HOUSE));
        push_word(CPU.d[4]);
        return call(58, 0x1ac18, 0x27506);
    case 0x27506:
        CPU.a[7] += 2;
        return resume(26, 0x27600);
    case 0x275e2:
        CPU.d[2] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[1] + CPU.d[2] + 2) & 32);
        return resume(72, CPU.z ? 0x275f8 : 0x275f6);
    case 0x275f8:
        slot_word(CPU.d[4]);
        return call(36, 0x27608, 0x27600);
    case 0x27600:
        return finish(8, 68);
    default: abort();
    }
}

static uint32_t crater(void) {
    switch (m68k_cur_block) {
    case 0x27608:
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        word(3, m68k_read16(CPU.a[7] + 16));
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.d[2] = 9;
        word(4, m68k_read16(CPU.a[0] + sx16(CPU.d[3])*4) >> 9);
        CPU.d[0] = sub32((uint16_t)CPU.d[4], 1);
        return resume(182, CPU.n ? 0x27660 : 0x27632);
    case 0x27632:
        cmp32(CPU.d[0], 11);
        return resume(32, cond_gt() ? 0x27660 : 0x2763a);
    case 0x2763a:
        return branch(0x27644);
    case 0x2765c:
        word(4, add16(CPU.d[4], 2));
        return resume(18, 0x2768a);
    case 0x27660:
        CPU.d[4] = 7;
        push_word(CPU.d[3]);
        return call(46, CLASS, 0x2766a);
    case 0x2766a:
        CPU.a[7] += 2;
        word(5, CPU.d[0]);
        cmp16(CPU.d[5], 4);
        return resume(42, CPU.z ? 0x2767a : 0x27674);
    case 0x27674:
        cmp16(CPU.d[5], 5);
        return resume(22, CPU.z ? 0x2767a : 0x2767c);
    case 0x2767a:
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(8, 0x2767c);
    case 0x2767c:
        return call(28, 0x4396, 0x27682);
    case 0x27682:
        word(0, CPU.d[0] & 1);
        word(4, add16(CPU.d[4], CPU.d[0]));
        return resume(20, 0x2768a);
    case 0x2768a:
        CPU.a[0] = m68k_read32(TILE_MAP) + lsl32(sx16(CPU.d[3]), 2);
        word(4, lsl16(CPU.d[4] & 127, 9));
        CPU.d[0] = add16(m68k_read16(CPU.a[0]) & 511, CPU.d[4]);
        m68k_write16(CPU.a[0], CPU.d[0]);
        push_word(CPU.d[3]);
        return call(156, 0x5ede, 0x276b2);
    case 0x276b2:
        CPU.a[7] += 2;
        return resume(16, 0x276b4);
    case 0x276b4:
        return finish(0, 52);
    default: abort();
    }
}

native_fn impact_lookup(uint32_t pc) {
    if (pc >= 0x1ac18 && pc <= 0x1acbe) return bloom;
    if (pc >= 0x1acc4 && pc <= 0x1ad64) return scatter;
    if (pc >= 0x2750c && pc <= 0x275de) return thin;
    if (pc >= 0x273ea && pc <= 0x27600) return impact;
    if (pc >= 0x27608 && pc <= 0x276b4) return crater;
    return NULL;
}
