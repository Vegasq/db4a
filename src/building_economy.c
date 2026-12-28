/* $01048C totals power demand, production and storage for the house.
 * $0235DE refreshes storage from signed counts after a building loss. */
#include "unit_internal.h"

enum {
    CAPACITY = 0x38, POWER = 0x3a, PRODUCTION = 0x1a, CONSUMPTION = 0x1c,
    BUILDING_COUNTS = 0x4a9f2, OWNED_TYPES = 0x0e, STARTING_STORAGE = 0xffc054
};

static uint32_t swap_halves(uint32_t value) {
    return (value << 16) | (value >> 16);
}

/* The compiler splits each signed multiply across three blocks.
 * First form the unsigned product, then fix its upper word when
 * the byte count is negative. D0 stays swapped between steps. */
static void capacity_product(uint32_t type, unsigned index) {
    CPU.d[1] = m68k_read16(type + CAPACITY);
    word(2, sx8(m68k_read8(CPU.a[2] + index)));
    CPU.d[0] = swap_halves(CPU.d[1] * (uint16_t)CPU.d[2]);
    flags_logic16(CPU.d[2]);
}

static void finish_product(void) {
    CPU.d[1] = sx16(CPU.d[1] >> 16) * sx16(CPU.d[2]);
    word(0, add16(CPU.d[0], CPU.d[1]));
    CPU.d[0] = swap_halves(CPU.d[0]);
}

static uint32_t refresh_storage(void) {
    switch (m68k_cur_block) {
    case 0x235de:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.d[0] = lsl32(sx16(m68k_read16(CPU.a[7] + 12)), 2);
        CPU.a[1] = CPU.a[2] = m68k_read32(BUILDING_COUNTS + CPU.d[0]);
        CPU.a[0] = m68k_read32(BUILDING_TYPES + 12 * 4);
        capacity_product(CPU.a[0], 12);
        return resume(250, CPU.n ? 0x23612 : 0x23614);
    case 0x23612: case 0x2363a:
        word(0, sub16(CPU.d[0], CPU.d[1]));
        return resume(4, m68k_cur_block + 2);
    case 0x23614:
        finish_product();
        CPU.d[3] = CPU.d[0];
        CPU.a[1] = m68k_read32(BUILDING_TYPES + 17 * 4);
        capacity_product(CPU.a[1], 17);
        return resume(234, CPU.n ? 0x2363a : 0x2363c);
    case 0x2363c:
        finish_product();
        CPU.d[3] = add32(CPU.d[3], CPU.d[0]);
        push_word(m68k_read16(CPU.a[7] + 12));
        return call(136, 0x2291e, 0x23650);
    case 0x23650:
        CPU.a[7] += 2;
        m68k_write32(CPU.a[0] + HOUSE_STORAGE, CPU.d[3]);
        flags_logic32(CPU.d[3]);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

static uint32_t tally(void) {
    uint32_t house = CPU.a[4], record = CPU.a[3], building = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x1048c: {
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        CPU.a[7] -= 32;
        uint32_t out = CPU.a[6] - 28;
        for (int i = 3; i <= 5; ++i, out += 4) m68k_write32(out, CPU.d[i]);
        for (int i = 2; i <= 5; ++i, out += 4) m68k_write32(out, CPU.a[i]);
        slot_word(m68k_read16(CPU.a[6] + 8));
        return call(132, 0x2291e, 0x104a0);
    }
    case 0x104a0:
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(18, CPU.z ? 0x104a6 : 0x104aa);
    case 0x104a6:
        return resume(10, 0x1058a);
    case 0x104aa:
        CPU.d[0] = CPU.d[3] = CPU.d[4] = 0;
        m68k_write32(house + HOUSE_STORAGE, 0);
        slot_word(0xffff);
        push_word(m68k_read16(CPU.a[6] + 8));
        push_long(0);
        return call(104, 0xb850, 0x104c4);
    case 0x104c4:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        CPU.a[5] = BUILDING_TYPES;
        return resume(50, 0x1055c);
    case 0x104d2:
        word(0, lsl16(sx8(m68k_read8(building + OBJECT_TYPE)), 2));
        CPU.a[3] = m68k_read32(CPU.a[5] + sx16(CPU.d[0]));
        CPU.d[0] = m68k_read16(CPU.a[3] + CAPACITY);
        m68k_write32(house + HOUSE_STORAGE, add32(m68k_read32(house + HOUSE_STORAGE), CPU.d[0]));
        flags_logic16(m68k_read16(CPU.a[3] + POWER));
        return resume(110, CPU.n ? 0x104ee : 0x1054c);
    case 0x104ee:
        word(0, m68k_read16(building + HIT_POINTS));
        cmp16(CPU.d[0], m68k_read16(record + MAX_HIT_POINTS));
        return resume(34, cond_ge() ? 0x10542 : 0x104f8);
    case 0x104f8:
        slot_word(m68k_read16(building + HIT_POINTS));
        push_word(m68k_read16(record + MAX_HIT_POINTS));
        return call(62, 0x199f6, 0x10506);
    case 0x10506:
        CPU.a[7] += 2;
        word(5, CPU.d[0]);
        cmp16(CPU.d[5], 128);
        return resume(42, cond_ls() ? 0x10516 : 0x10510);
    case 0x10510: case 0x10522:
        CPU.d[0] = (uint16_t)CPU.d[5];
        flags_logic16(CPU.d[0]);
        return resume(22, m68k_cur_block + 10);
    case 0x10516: case 0x10528:
        move_word(0, m68k_cur_block == 0x10516 ? 128 : 255);
        return resume(8, m68k_cur_block + 4);
    case 0x1051a:
        word(5, CPU.d[0]);
        cmp16(CPU.d[5], 255);
        return resume(26, CPU.c ? 0x10522 : 0x10528);
    case 0x1052c:
        slot_word(CPU.d[0]);
        word(0, sub16(0, m68k_read16(record + POWER)));
        push_word(CPU.d[0]);
        return call(62, 0x199d8, 0x1053c);
    case 0x1053c: case 0x10542:
        if (m68k_cur_block == 0x1053c) CPU.a[7] += 2;
        else word(0, sub16(0, m68k_read16(record + POWER)));
        word(3, add16(CPU.d[3], CPU.d[0]));
        return resume(30, 0x10550);
    case 0x1054c:
        word(4, add16(CPU.d[4], m68k_read16(record + POWER)));
        return resume(12, 0x10550);
    case 0x10550:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0xb87a, 0x1055a);
    case 0x1055a:
        CPU.a[2] = CPU.a[0];
        return resume(4, 0x1055c);
    case 0x1055c:
        result(building);
        return resume(14, CPU.z ? 0x10562 : 0x104d2);
    case 0x10562:
        m68k_write16(house + PRODUCTION, CPU.d[3]);
        m68k_write16(house + CONSUMPTION, CPU.d[4]);
        word(0, m68k_read16(house));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(58, CPU.z ? 0x10574 : 0x1058a);
    case 0x10574:
        flags_logic32(m68k_read32(house + OWNED_TYPES));
        return resume(26, CPU.z ? 0x1057a : 0x1058a);
    case 0x1057a:
        flags_logic16(m68k_read16(0xffc148));
        return resume(26, CPU.z ? 0x10582 : 0x1058a);
    case 0x10582:
        result(0);
        m68k_write32(STARTING_STORAGE, 0);
        return resume(28, 0x1058a);
    case 0x1058a: {
        uint32_t in = CPU.a[6] - 28;
        for (int i = 3; i <= 5; ++i, in += 4) CPU.d[i] = m68k_read32(in);
        for (int i = 2; i <= 5; ++i, in += 4) CPU.a[i] = m68k_read32(in);
        CPU.a[7] = CPU.a[6];
        CPU.a[6] = restore();
        return return_to_caller(96);
    }
    default: abort();
    }
}

native_fn building_economy_lookup(uint32_t pc) {
    if (pc >= 0x1048c && pc <= 0x1058a) return tally;
    if (pc >= 0x235de && pc <= 0x23650) return refresh_storage;
    return NULL;
}
