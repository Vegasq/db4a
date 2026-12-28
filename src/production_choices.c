/* $00FE58. Return a bit set of available products. The menu also
 * consumes a parallel byte array. The construction yard consults
 * 19 records, vehicle and air factories have campaign-specific
 * branches, and the remaining factories use a ten-entry product list. */
#include "unit_internal.h"

enum {
    STAGE = 0xffc050, FACTION = 0x4c, LEVEL = 0x54, UPGRADING = 0x55,
    MIN_STAGE = 0x1a, REQUIRED = 0x1c, MIN_LEVEL = 0x21, ALLOWED = 0x32,
    PRODUCTS = 0x4c, STRUCTURES = 0xffc63c, UNITS = 0xffc620, COUNTS = 0x4a9f2
};

static uint32_t jump(uint32_t table) {
    CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
    move_word(0, m68k_read16(table + CPU.d[0]));
    return resume(40, table + sx16(CPU.d[0]));
}

static void mark(unsigned bit) {
    CPU.z = !(CPU.d[3] & (1u << bit));
    CPU.d[3] |= 1u << bit;
}

static void unmark(unsigned bit) {
    CPU.z = !(CPU.d[3] & (1u << bit));
    CPU.d[3] &= ~(1u << bit);
}

static void owner_test(void) {
    word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
    cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
}

static uint32_t choices(void) {
    uint32_t b = CPU.a[2];
    switch (m68k_cur_block) {
    case 0xfe58:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 12;
        CPU.a[2] = m68k_read32(CPU.a[7] + 52);
        CPU.d[0] = CPU.d[3] = 0;
        cmp32(CPU.a[2], 0);
        return resume(144, CPU.z ? 0xfe6c : 0xfe70);
    case 0xfe6c:
        return resume(10, 0x1039c);
    case 0xfe70:
        CPU.a[3] = building_type(b);
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(120, 0x2291e, 0xfe90);
    case 0xfe90:
        CPU.d[5] = m68k_read32(CPU.a[0] + 14);
        CPU.d[0] = sub32(sx8(m68k_read8(b + OBJECT_TYPE)), 3);
        return resume(62, CPU.n ? 0x10398 : 0xfea2);
    case 0xfea2:
        cmp32(CPU.d[0], 8);
        return resume(32, cond_gt() ? 0x10398 : 0xfeac);
    case 0xfeac:
        return jump(0xfeb6);
    case 0x10394: case 0x10398:
        CPU.d[3] = m68k_cur_block == 0x10394 ? UINT32_MAX : 0;
        flags_logic32(CPU.d[3]);
        return resume(m68k_cur_block == 0x10394 ? 18 : 8, 0x1039a);
    case 0x1039a:
        result(CPU.d[3]);
        return resume(4, 0x1039c);
    case 0x1039c:
        CPU.a[7] += 12;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

static uint32_t yard(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2], type = CPU.a[3];
    switch (pc) {
    case 0xfec8:
        CPU.d[6] = 1;
        CPU.a[3] = m68k_read32(BUILDING_TYPES);
        CPU.d[4] = 0;
        flags_logic32(0);
        CPU.a[4] = STRUCTURES;
        return resume(56, 0xfed8);
    case 0xfed8:
        m68k_write8(CPU.a[4], 0);
        CPU.a[5] = sx16(m68k_read16(type + MIN_STAGE));
        CPU.d[7] = m68k_read32(type + REQUIRED);
        cmp16(CPU.d[4], 7);
        return resume(62, CPU.z ? 0xfeea : 0xff02);
    case 0xfeea:
        flags_logic8(m68k_read8(b + HOUSE));
        return resume(22, CPU.z ? 0xfef0 : 0xff02);
    case 0xfef0:
        cmp16(m68k_read16(STAGE), 1);
        return resume(34, cond_lt() ? 0xff02 : 0xfefa);
    case 0xfefa:
        CPU.z = !(CPU.d[7] & 1024);
        CPU.d[7] &= ~1024u;
        CPU.a[5] = 2;
        return resume(22, 0xff02);
    case 0xff02:
        CPU.d[0] = CPU.d[5] & CPU.d[7];
        cmp32(CPU.d[0], CPU.d[7]);
        return resume(28, CPU.z ? 0xff1a : 0xff0a);
    case 0xff0a:
        owner_test();
        return resume(42, CPU.z ? 0xffb6 : 0xff1a);
    case 0xff1a:
        flags_logic8(m68k_read8(b + HOUSE));
        return resume(22, CPU.z ? 0xff2a : 0xff20);
    case 0xff20:
        cmp16(CPU.d[4], 3);
        return resume(22, CPU.z ? 0xff26 : 0xff2a);
    case 0xff26:
        CPU.a[5] = 2;
        return resume(8, 0xff2a);
    case 0xff2a: case 0xff32:
        cmp16(CPU.d[4], pc == 0xff2a ? 4 : 6);
        return resume(22, CPU.z ? 0xffb6 : pc == 0xff2a ? 0xff32 : 0xff38);
    case 0xff38:
        cmp16(CPU.d[4], 7);
        return resume(22, CPU.z ? 0xff3e : 0xff48);
    case 0xff3e:
        cmp16(m68k_read16(PLAYER_HOUSE), 2);
        return resume(34, CPU.z ? 0xffb6 : 0xff48);
    case 0xff48:
        CPU.d[0] = sub32(sx16(CPU.a[5]), 1);
        CPU.d[2] = sx16(m68k_read16(STAGE));
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(60, cond_lt() ? 0xffb6 : 0xff5a);
    case 0xff5a:
        CPU.d[0] = lsl32(1, m68k_read8(b + HOUSE) & 63);
        CPU.d[2] = m68k_read8(type + ALLOWED);
        result(CPU.d[0] & CPU.d[2]);
        return resume(82, CPU.z ? 0xffb6 : 0xff70);
    case 0xff70:
        CPU.a[5] = sx8(m68k_read8(type + MIN_LEVEL));
        word(0, m68k_read8(b + LEVEL));
        cmp32(CPU.a[5], sx16(CPU.d[0]));
        return resume(52, cond_le() ? 0xff90 : 0xff82);
    case 0xff82:
        owner_test();
        return resume(42, CPU.z ? 0xff98 : 0xff90);
    case 0xff90:
        m68k_write8(CPU.a[4], 1);
        CPU.d[3] |= CPU.d[6];
        flags_logic32(CPU.d[3]);
        return resume(30, 0xffb6);
    case 0xff98:
        flags_logic8(m68k_read8(b + UPGRADING));
        return resume(22, CPU.z ? 0xffb6 : 0xff9e);
    case 0xff9e:
        CPU.d[0] = add32(m68k_read8(b + LEVEL), 1);
        CPU.d[2] = sx8(m68k_read8(type + MIN_LEVEL));
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(72, cond_gt() ? 0xffb6 : 0xffb2);
    case 0xffb2:
        m68k_write8(CPU.a[4], 255);
        flags_logic8(255);
        return resume(12, 0xffb6);
    case 0xffb6:
        CPU.d[6] += CPU.d[6];
        CPU.a[3] += 102;
        CPU.a[4]++;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 19);
        return resume(70, cond_lt() ? 0xfed8 : 0xffc8);
    case 0xffc8:
        mark(1);
        test_word_bit(b + OBJECT_FLAGS2, 0x100);
        return resume(50, CPU.z ? 0xffe2 : 0xffd8);
    case 0xffd8:
        CPU.d[3] &= 0x4002;
        flags_logic32(CPU.d[3]);
        return resume(34, 0x1039a);
    case 0xffe2:
        move_word(0, CPU.d[3] & 0x804);
        return resume(26, CPU.z ? 0x1039a : 0xffec);
    case 0xffec:
        CPU.a[1] = COUNTS;
        CPU.d[0] = lsl32(sx8(m68k_read8(b + HOUSE)), 2);
        CPU.a[2] = m68k_read32(COUNTS + CPU.d[0]);
        return resume(74, 0x10000);
    case 0x10000:
        flags_logic8(m68k_read8(CPU.a[2] + 2));
        return resume(22, CPU.z ? 0x1000a : 0x10006);
    case 0x10006: case 0x10012:
        unmark(pc == 0x10006 ? 2 : 11);
        if (pc == 0x10006) return resume(14, 0x1000a);
        return resume(24, 0x1039a);
    case 0x1000a:
        flags_logic8(m68k_read8(CPU.a[2] + 11));
        return resume(22, CPU.z ? 0x1039a : 0x10012);
    default: abort();
    }
}
/* Type 4 enters the type 3 code with a partially populated mask.
 * The campaign jump tables deliberately fall through between tiers.
 * Keep BSET's zero flag separate from the flags of a full OR.L. */
static uint32_t vehicles(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x1001a:
        CPU.d[0] = sub32(sx16(m68k_read16(STAGE)), 3);
        return resume(46, CPU.n ? 0x100d2 : 0x10028);
    case 0x10028:
        cmp32(CPU.d[0], 5);
        return resume(32, cond_gt() ? 0x100d2 : 0x10032);
    case 0x10032:
        return jump(0x1003c);
    case 0x10048:
        mark(10);
        CPU.z = !(CPU.d[5] & 32);
        return resume(30, CPU.z ? 0x1009e : 0x10052);
    case 0x10052:
        move_word(0, m68k_read16(b + FACTION));
        return resume(22, CPU.z ? 0x1009a : 0x10058);
    case 0x10058: case 0x1005e: case 0x10064:
        cmp16(CPU.d[0], pc == 0x10058 ? 1 : pc == 0x1005e ? 2 : 4);
        return resume(22, CPU.z ? pc + 22 : pc + 6);
    case 0x1006a: case 0x1008e:
        return resume(10, 0x1009e);
    case 0x1006e: case 0x10074: case 0x10090:
        mark(pc == 0x10074 ? 8 : 12);
        return resume(22, 0x1009e);
    case 0x1007a:
        move_word(0, m68k_read16(PLAYER_HOUSE));
        return resume(26, CPU.z ? 0x10090 : 0x10082);
    case 0x10082:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x1009a : 0x10088);
    case 0x10088:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x10096 : 0x1008e);
    case 0x10096: case 0x1009a: case 0x100a6: case 0x100ba: case 0x100c6:
        mark(pc == 0x10096 ? 12 : pc == 0x1009a ? 11 : pc == 0x100a6 ? 10 :
             pc == 0x100ba ? 7 : 17);
        return resume(12, pc + 4);
    case 0x1009e:
        cmp8(m68k_read8(b + LEVEL), 3);
        return resume(30, CPU.c ? 0x100aa : 0x100a6);
    case 0x100aa:
        cmp8(m68k_read8(b + LEVEL), 2);
        return resume(30, CPU.c ? 0x100be : 0x100b2);
    case 0x100b2:
        cmp16(m68k_read16(b + FACTION), 2);
        return resume(30, CPU.z ? 0x100be : 0x100ba);
    case 0x100be:
        cmp8(m68k_read8(b + LEVEL), 1);
        return resume(30, CPU.c ? 0x100ca : 0x100c6);
    case 0x100ca:
        mark(16);
        mark(9);
        return resume(24, 0x100d2);
    case 0x100d2:
        mark(15);
        return resume(12, 0x100d6);
    case 0x100d6:
        CPU.d[0] = sub32(sx16(m68k_read16(STAGE)), 1);
        return resume(46, CPU.n ? 0x10132 : 0x100e2);
    case 0x100e2:
        cmp32(CPU.d[0], 7);
        return resume(32, cond_gt() ? 0x10132 : 0x100ea);
    case 0x100ea:
        return jump(0x100f4);
    case 0x10104:
        cmp8(m68k_read8(b + LEVEL), 1);
        return resume(30, CPU.c ? 0x10110 : 0x1010c);
    case 0x1010c:
        mark(15);
        return resume(12, 0x10110);
    case 0x10110:
        word(0, m68k_read16(b + FACTION));
        cmp16(CPU.d[0], 1);
        return resume(34, CPU.z ? 0x10128 : 0x1011a);
    case 0x1011a: case 0x10120:
        cmp16(CPU.d[0], pc == 0x1011a ? 2 : 4);
        return resume(22, CPU.z ? (pc == 0x1011a ? 0x1012e : 0x10128) : pc + 6);
    case 0x10126:
        return resume(10, 0x10132);
    case 0x10128: case 0x1012e:
        mark(pc == 0x10128 ? 13 : 14);
        return resume(pc == 0x10128 ? 22 : 12, 0x10132);
    case 0x10132:
        CPU.d[5] &= 1 << 18;
        cmp32(CPU.d[5], 1 << 18);
        return resume(56, CPU.z ? 0x10146 : 0x10140);
    case 0x10140:
        CPU.d[3] &= 0xfffdf97f;
        flags_logic32(CPU.d[3]);
        return resume(24, 0x10146);
    case 0x10170:
        CPU.d[0] = sub32(sx16(m68k_read16(STAGE)), 4);
        return resume(46, CPU.n ? 0x101a6 : 0x1017c);
    case 0x1017c:
        cmp32(CPU.d[0], 4);
        return resume(32, cond_gt() ? 0x101a6 : 0x10184);
    case 0x10184:
        return jump(0x1018e);
    case 0x10198:
        flags_logic8(m68k_read8(b + LEVEL));
        return resume(22, CPU.z ? 0x101a2 : 0x1019e);
    case 0x1019e: case 0x101a2:
        mark(pc == 0x1019e ? 1 : 0);
        return resume(12, pc + 4);

    /* Expand the unit mask into 27 status bytes, -1 or +1. */
    case 0x10146: case 0x101a6:
        CPU.d[4] = 0;
        CPU.a[2] = UNITS;
        CPU.a[0] = 27;
        CPU.d[2] = 1;
        CPU.d[1] = UINT32_MAX;
        flags_logic32(CPU.d[1]);
        return resume(52, pc + 16);
    case 0x10156: case 0x101b6:
        m68k_write8(CPU.a[2], CPU.d[1]);
        result(lsl32(1, CPU.d[4] & 63) & CPU.d[3]);
        return resume(50, pc + (CPU.z ? 12 : 10));
    case 0x10160: case 0x101c0:
        m68k_write8(CPU.a[2], CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(8, pc + 2);
    case 0x10162: case 0x101c2:
        CPU.a[2]++;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], CPU.a[0]);
        return resume(38, cond_lt() ? pc - 12 : pc + 8);
    case 0x1016a: case 0x101ca:
        result(CPU.d[3]);
        return resume(14, 0x1039c);
    default: abort();
    }
}
/* The table path has ten slots, not one slot per unit ID. Its
 * +1 and -1 entries distinguish a current and a pending choice.
 * Some special cases for factories 3..5 are bypassed by the
 * cartridge's main jump table. Preserve their continuations too. */
static uint32_t product_list(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2], type = CPU.a[3];
    switch (pc) {
    case 0x101d0:
        CPU.d[4] = 0;
        CPU.a[4] = UNITS;
        CPU.a[0] = 27;
        result(0);
        return resume(44, 0x101de);
    case 0x101de:
        m68k_write8(CPU.a[4]++, CPU.d[0]);
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], CPU.a[0]);
        return resume(30, cond_lt() ? 0x101de : 0x101e6);
    case 0x101e6:
        CPU.d[4] = 0;
        CPU.a[4] = type + PRODUCTS;
        CPU.a[5] = UNIT_TYPES;
        m68k_write32(CPU.a[7] + 8, UNITS);
        flags_logic32(UNITS);
        return resume(68, 0x101fa);
    case 0x101fa:
        word(6, m68k_read16(CPU.a[4]));
        cmp16(CPU.d[6], 0xffff);
        return resume(30, CPU.z ? 0x10300 : 0x10204);
    case 0x10204:
        cmp16(CPU.d[6], 13);
        return resume(22, CPU.z ? 0x1020a : 0x10214);
    case 0x1020a:
        cmp16(m68k_read16(b + FACTION), 2);
        return resume(30, CPU.z ? 0x10212 : 0x10214);
    case 0x10212:
        CPU.d[6] = 14;
        flags_logic32(14);
        return resume(8, 0x10214);
    case 0x10214: {
        word(0, lsl16(CPU.d[6], 2));
        CPU.a[3] = type = m68k_read32(CPU.a[5] + sx16(CPU.d[0]));
        word(7, sx8(m68k_read8(type + MIN_LEVEL)));
        uint32_t needed = m68k_read32(type + REQUIRED);
        CPU.d[0] = CPU.d[5] & needed;
        cmp32(CPU.d[0], needed);
        return resume(104, CPU.z ? 0x10230 : 0x10300);
    }
    case 0x10230:
        CPU.d[0] = lsl32(1, m68k_read16(b + FACTION) & 63);
        CPU.d[2] = m68k_read8(type + ALLOWED);
        result(CPU.d[0] & CPU.d[2]);
        return resume(78, CPU.z ? 0x10300 : 0x10246);
    case 0x10246:
        cmp8(m68k_read8(b + HOUSE), 2);
        return resume(30, CPU.z ? 0x1024e : 0x10270);
    case 0x1024e:
        cmp8(m68k_read8(b + OBJECT_TYPE), 10);
        return resume(30, CPU.z ? 0x10256 : 0x10260);
    case 0x10256:
        cmp16(CPU.d[6], 5);
        return resume(22, CPU.z ? 0x1025c : 0x10270);
    case 0x1025c: case 0x1026e: case 0x1027e: case 0x102b6:
        CPU.d[7] = pc == 0x1026e ? 0 : pc == 0x1027e ? 2 : 9;
        flags_logic32(CPU.d[7]);
        if (pc == 0x1025c) return resume(18, 0x10270);
        return resume(8, pc + 2);
    case 0x10260:
        cmp8(m68k_read8(b + OBJECT_TYPE), 7);
        return resume(30, CPU.z ? 0x10268 : 0x10270);
    case 0x10268:
        cmp16(CPU.d[6], 2);
        return resume(22, CPU.z ? 0x1026e : 0x10270);
    case 0x10270:
        cmp8(m68k_read8(b + OBJECT_TYPE), 3);
        return resume(30, CPU.z ? 0x10278 : 0x10280);
    case 0x10278:
        cmp16(CPU.d[6], 16);
        return resume(22, CPU.z ? 0x1027e : 0x10280);
    case 0x10280:
        cmp8(m68k_read8(b + OBJECT_TYPE), 4);
        return resume(30, CPU.z ? 0x10288 : 0x102cc);
    case 0x10288:
        cmp16(CPU.d[6], 15);
        return resume(22, CPU.z ? 0x1028e : 0x1029a);
    case 0x1028e: case 0x102d6:
        CPU.a[0] = m68k_read32(CPU.a[7] + 8);
        m68k_write8(CPU.a[0], 1);
        CPU.d[0] = lsl32(1, CPU.d[6] & 63);
        CPU.d[3] |= CPU.d[0];
        flags_logic32(CPU.d[3]);
        if (pc == 0x1028e) return resume(56, 0x1029a);
        return resume(66, 0x10300);
    case 0x1029a: case 0x102a0:
        cmp16(CPU.d[6], pc == 0x1029a ? 11 : 12);
        return resume(22, CPU.z ? 0x102ac : pc + 6);
    case 0x102a6:
        cmp16(CPU.d[6], 8);
        return resume(22, CPU.z ? 0x102ac : 0x102b8);
    case 0x102ac:
        cmp16(m68k_read16(STAGE), 6);
        return resume(34, cond_ge() ? 0x102b8 : 0x102b6);
    case 0x102b8:
        cmp16(CPU.d[6], 10);
        return resume(22, CPU.z ? 0x102be : 0x102cc);
    case 0x102be:
        cmp16(m68k_read16(STAGE), 7);
        return resume(34, cond_lt() ? 0x102cc : 0x102c8);
    case 0x102c8:
        mark(10);
        return resume(12, 0x102cc);
    case 0x102cc:
        word(0, m68k_read8(b + LEVEL));
        cmp16(CPU.d[7], CPU.d[0]);
        return resume(30, cond_gt() ? 0x102e4 : 0x102d6);
    case 0x102e4:
        flags_logic8(m68k_read8(b + UPGRADING));
        return resume(22, CPU.z ? 0x10300 : 0x102ea);
    case 0x102ea:
        CPU.d[0] = add32(m68k_read8(b + LEVEL), 1);
        CPU.d[7] = sx16(CPU.d[7]);
        cmp32(CPU.d[7], CPU.d[0]);
        return resume(56, cond_gt() ? 0x10300 : 0x102f8);
    case 0x102f8:
        CPU.a[0] = m68k_read32(CPU.a[7] + 8);
        m68k_write8(CPU.a[0], 255);
        flags_logic8(255);
        return resume(28, 0x10300);
    case 0x10300:
        CPU.a[4] += 2;
        m68k_write32(CPU.a[7] + 8, m68k_read32(CPU.a[7] + 8) + 1);
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 10);
        return resume(74, cond_lt() ? 0x101fa : 0x10310);
    default: abort();
    }
}
static uint32_t restrict_products(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x10310:
        cmp8(m68k_read8(b + OBJECT_TYPE), 4);
        return resume(30, CPU.z ? 0x10318 : 0x1037e);
    case 0x10318:
        CPU.d[5] &= 1 << 18;
        cmp32(CPU.d[5], 1 << 18);
        return resume(56, CPU.z ? 0x10326 : 0x10350);
    case 0x10326:
        cmp16(m68k_read16(b + FACTION), 2);
        return resume(30, CPU.z ? 0x1032e : 0x10342);
    case 0x1032e: case 0x10342:
        if (pc == 0x1032e) unmark(7);
        cmp16(m68k_read16(STAGE), 5);
        if (pc == 0x1032e) return resume(48, cond_le() ? 0x10350 : 0x1033c);
        return resume(34, cond_le() ? 0x10350 : 0x1034c);
    case 0x1033c: case 0x1034c:
        mark(pc == 0x1033c ? 10 : 7);
        return resume(pc == 0x1033c ? 22 : 12, 0x10350);
    case 0x10350:
        cmp8(m68k_read8(b + HOUSE), 4);
        return resume(30, CPU.z ? 0x10358 : 0x1037e);
    case 0x10358:
        move_word(0, m68k_read16(PLAYER_HOUSE));
        return resume(26, CPU.z ? 0x1036e : 0x10360);
    case 0x10360: case 0x10366:
        cmp16(CPU.d[0], pc == 0x10360 ? 1 : 2);
        return resume(22, CPU.z ? pc + 20 : pc + 6);
    case 0x1036c:
        return resume(10, 0x1037e);
    case 0x1036e: case 0x10374: case 0x1037a:
        unmark(pc == 0x1036e ? 11 : pc == 0x10374 ? 12 : 8);
        return resume(pc == 0x1037a ? 14 : 24, 0x1037e);
    case 0x1037e:
        cmp8(m68k_read8(b + OBJECT_TYPE), 5);
        return resume(30, CPU.z ? 0x10386 : 0x1039a);
    case 0x10386:
        cmp16(m68k_read16(b + FACTION), 4);
        return resume(30, CPU.z ? 0x1038e : 0x1039a);
    case 0x1038e:
        mark(1);
        return resume(22, 0x1039a);
    default: abort();
    }
}

native_fn choices_lookup(uint32_t pc) {
    if ((pc >= 0xfe58 && pc <= 0xfeac) || (pc >= 0x10394 && pc <= 0x1039c)) return choices;
    if (pc >= 0xfec8 && pc <= 0x10012) return yard;
    if (pc >= 0x1001a && pc <= 0x101ca) return vehicles;
    if (pc >= 0x101d0 && pc <= 0x10300) return product_list;
    if (pc >= 0x10310 && pc <= 0x1038e) return restrict_products;
    return NULL;
}
