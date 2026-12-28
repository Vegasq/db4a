/* Target scores used when UNIT[28] compares the best unit with the
 * best building. D3 holds the score and D4 the rounded distance.
 * Both routines cap the unsigned result at 32,000. */
#include "unit_internal.h"

enum { SCORE_LIMIT = 32000, BUILDING_DONE = 0x10726, UNIT_DONE = 0x47306 };

/* A2 is the attacker and A3 is the candidate. */
static void save_pair(unsigned last_address_reg) {
    uint32_t sp = CPU.a[7];
    for (unsigned i = last_address_reg; i >= 2; i--) save(CPU.a[i]);
    save(CPU.d[4]);
    save(CPU.d[3]);
    CPU.a[2] = m68k_read32(sp + 4);
    CPU.a[3] = m68k_read32(sp + 8);
    result(CPU.a[2]);
}

static uint32_t restore_pair(unsigned last_address_reg, unsigned cycles) {
    CPU.d[3] = restore();
    CPU.d[4] = restore();
    for (unsigned i = 2; i <= last_address_reg; i++) CPU.a[i] = restore();
    return return_to_caller(cycles);
}

static void push_house(uint32_t object) {
    word(0, sx8(m68k_read8(object + HOUSE)));
    push_word(CPU.d[0]);
}

static void check_visibility(void) {
    uint32_t mask = lsl32(1, sx8(m68k_read8(CPU.a[2] + HOUSE)) & 63);
    CPU.d[2] = m68k_read8(CPU.a[3] + VISIBILITY);
    result(mask & CPU.d[2]);
}

static void push_positions(void) {
    push_long(m68k_read32(CPU.a[3] + POSITION));
    push_long(m68k_read32(CPU.a[2] + POSITION));
}

static uint32_t score_building(void) {
    switch (m68k_cur_block) {
    case 0x10688:
        save_pair(4);
        return resume(98, CPU.z ? 0x1069c : 0x10698);
    case 0x10698:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x1069c : 0x106a2);
    case 0x1069c: case 0x106be: case 0x106d8:
        result(0);
        return resume(18, BUILDING_DONE);
    case 0x106a2:
        push_house(CPU.a[3]);
        push_house(CPU.a[2]);
        return call(80, 0x23720, 0x106b8);
    case 0x106b8:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x106c2 : 0x106be);
    case 0x106c2:
        check_visibility();
        return resume(82, CPU.z ? 0x106d8 : 0x106dc);
    case 0x106dc:
        word(0, sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE)) << 2);
        CPU.a[4] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        word(3, target_value(CPU.a[4]));
        push_positions();
        return call(172, 0x115c2, 0x10704);
    case 0x10704:
        CPU.a[7] += 8;
        move_word(4, CPU.d[0]);
        return resume(30, CPU.z ? 0x10716 : 0x1070a);
    case 0x1070a:
        word(1, CPU.d[3]);
        move_word(0, CPU.d[4]);
        return call(36, 0x49bd8, 0x10714);
    case 0x10714:
        move_word(3, CPU.d[1]);
        return resume(4, 0x10716);
    case 0x10716:
        cmp16(CPU.d[3], SCORE_LIMIT);
        return resume(22, cond_ls() ? 0x10722 : 0x1071c);
    case 0x1071c:
        move_word(0, SCORE_LIMIT);
        return resume(18, BUILDING_DONE);
    case 0x10722:
        result((uint16_t)CPU.d[3]);
        return resume(12, BUILDING_DONE);
    case BUILDING_DONE:
        return restore_pair(4, 68);
    default: abort();
    }
}

/* Class 4 requires the attacker's capability bit. A player-owned
 * class-4 target must also pass the tile exposure test. */
static uint32_t score_unit(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x47166:
        save_pair(5);
        return resume(106, CPU.z ? 0x4717a : 0x47176);
    case 0x47176:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x4717a : 0x47180);
    case 0x4717a: case 0x4718c: case 0x471a8: case 0x471b2:
    case 0x471d4: case 0x4720a: case 0x47224: case 0x47264:
    case 0x47296: case 0x472d8:
        result(0);
        return resume(18, UNIT_DONE);
    case 0x47180:
        test_word_bit(CPU.a[3] + OBJECT_FLAGS, 2);
        return resume(38, CPU.z ? 0x4718c : 0x47192);
    case 0x47192:
        check_visibility();
        return resume(82, CPU.z ? 0x471a8 : 0x471ae);
    case 0x471ae:
        cmp32(CPU.a[3], CPU.a[2]);
        return resume(16, CPU.z ? 0x471b2 : 0x471b8);
    case 0x471b8:
        push_house(CPU.a[2]);
        push_house(CPU.a[3]);
        return call(80, 0x23720, 0x471ce);
    case 0x471ce:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x471da : 0x471d4);
    case 0x471da:
        CPU.a[4] = type_record(CPU.a[3]);
        CPU.a[5] = type_record(CPU.a[2]);
        test_word_bit(CPU.a[4] + TYPE_FLAGS, 0x2000);
        return resume(174, CPU.z ? 0x4720a : 0x47210);
    case 0x47210:
        cmp16(m68k_read16(CPU.a[4] + MOVEMENT_CLASS), 4);
        return resume(30, CPU.z ? 0x47218 : 0x4726a);
    case 0x47218:
        test_word_bit(CPU.a[5] + TYPE_FLAGS, 0x1000);
        return resume(38, CPU.z ? 0x47224 : 0x4722a);
    case 0x4722a: case 0x4726a:
        CPU.d[0] = position_tile(m68k_read32(CPU.a[3] + POSITION));
        push_word(CPU.d[0]);
        return call(162, pc == 0x4722a ? 0x1afe6 : 0x5798, pc + 38);
    case 0x47250:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x47256 : 0x4726a);
    case 0x47256:
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x47264 : 0x4726a);
    case 0x47290:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x47296 : 0x4729a);
    case 0x4729a:
        push_positions();
        return call(80, 0x115c2, 0x472a8);
    case 0x472a8:
        CPU.a[7] += 8;
        word(4, CPU.d[0]);
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[0]);
        return call(182, 0x5798, 0x472d2);
    case 0x472d2:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x472d8 : 0x472dc);
    case 0x472dc:
        word(3, target_value(CPU.a[4]));
        flags_logic16(CPU.d[4]);
        return resume(38, CPU.z ? 0x472f6 : 0x472e8);
    case 0x472e8:
        word(1, CPU.d[3]);
        move_word(0, CPU.d[4]);
        return call(36, 0x49bd8, 0x472f2);
    case 0x472f2:
        word(3, add16(CPU.d[1], 1));
        return resume(12, 0x472f6);
    case 0x472f6:
        cmp16(CPU.d[3], SCORE_LIMIT);
        return resume(22, cond_ls() ? 0x47302 : 0x472fc);
    case 0x472fc:
        move_word(0, SCORE_LIMIT);
        return resume(18, UNIT_DONE);
    case 0x47302:
        result((uint16_t)CPU.d[3]);
        return resume(12, UNIT_DONE);
    case UNIT_DONE:
        return restore_pair(5, 76);
    default: abort();
    }
}

native_fn score_lookup(uint32_t pc) {
    if (pc >= 0x10688 && pc <= BUILDING_DONE) return score_building;
    if (pc >= 0x47166 && pc <= UNIT_DONE) return score_unit;
    return NULL;
}
