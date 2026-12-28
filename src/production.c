/* $00FA84. Negative requests clear the paid amount (-3), select
 * the first available product (-2), or refresh the menu (-1).
 * Other values request construction or starport delivery. */
#include "unit_internal.h"

enum {
    YARD = 8, STARPORT = 11, FACTION = 0x4c, PRODUCT = 0x52, TIME = 0x56, PAID = 0x5a,
    PRICE = 0x16, BUILD_TIME = 0x18, OUTPOST = 1 << 18,
    MENU = 0xffc344, UNIT_CHOICES = 0xffc620, BUILDING_CHOICES = 0xffc63c,
    CART = 0xffc2d8, STOCK = 0xffc2a0, HOUSE_INFO = 0x6c752,
    OVERRIDE = 0xffc148, ORDERS = 0xffc348
};

static uint32_t request(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2], type = CPU.a[3];
    switch (pc) {
    case 0xfa84:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 24;
        CPU.a[2] = m68k_read32(CPU.a[7] + 60);
        word(3, m68k_read16(CPU.a[7] + 64));
        result(CPU.a[2]);
        return resume(134, CPU.z ? 0xfa98 : 0xfa9c);
    case 0xfa98:
        return resume(10, 0xfe4c);
    case 0xfa9c:
        word(4, sx8(m68k_read8(b + HOUSE)));
        CPU.a[3] = building_type(b);
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(136, 0x2291e, 0xfac2);
    case 0xfac2:
        CPU.a[4] = CPU.a[0];
        test_word_bit(type + TYPE_FLAGS, 2);
        return resume(42, CPU.z ? 0xfe4c : 0xfad2);
    case 0xfad2:
        cmp16(CPU.d[3], 0xfffd);
        return resume(22, CPU.z ? 0xfad8 : 0xfae2);
    case 0xfad8:
        result(0);
        m68k_write16(b + PAID, 0);
        return resume(30, 0xfe4e);
    case 0xfae2:
        cmp16(CPU.d[3], 0xffff);
        return resume(22, CPU.z ? 0xfaf0 : 0xfae8);
    case 0xfae8:
        cmp16(CPU.d[3], 0xfffe);
        return resume(22, CPU.z ? 0xfaf0 : 0xfc38);
    case 0xfaf0:
        CPU.d[5] = 0;
        cmp8(m68k_read8(b + OBJECT_TYPE), STARPORT);
        return resume(38, CPU.z ? 0xfb32 : 0xfafa);
    case 0xfafa:
        cmp16(m68k_read16(b + FACTION), 4);
        return resume(30, CPU.z ? 0xfb32 : 0xfb02);
    case 0xfb02:
        slot_long(b);
        return call(40, 0x10ba2, 0xfb0a);
    case 0xfb0a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0xfb32 : 0xfb0e);
    case 0xfb0e:
        word(0, m68k_read16(type + MAX_HIT_POINTS));
        cmp16(CPU.d[0], m68k_read16(b + HIT_POINTS));
        return resume(34, cond_lt() ? 0xfb32 : 0xfb18);
    case 0xfb18:
        move_word(5, m68k_read16(type + PRICE));
        return resume(22, CPU.n ? 0xfb1e : 0xfb20);
    case 0xfb1e:
        word(5, add16(CPU.d[5], 1));
        return resume(8, 0xfb20);
    case 0xfb20:
        word(5, asr16(CPU.d[5], 1));
        cmp8(m68k_read8(b + OBJECT_TYPE), 5);
        return resume(44, CPU.z ? 0xfb2a : 0xfb32);
    case 0xfb2a:
        flags_logic8(m68k_read8(b + HOUSE));
        return resume(22, CPU.z ? 0xfb30 : 0xfb32);
    case 0xfb30:
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(8, 0xfb32);
    case 0xfb32:
        slot_long(b);
        return call(40, 0xfe58, 0xfb3a);
    case 0xfb3a:
        CPU.d[6] = CPU.d[0];
        flags_logic32(CPU.d[6]);
        return resume(14, CPU.z ? 0xfb3e : 0xfb48);
    case 0xfb3e:
        result(0);
        m68k_write16(b + PRODUCT, 0);
        return resume(30, 0xfe4e);
    default: abort();
    }
}

static void begin_list(bool yard) {
    CPU.d[4] = 0;
    CPU.a[3] = yard ? BUILDING_CHOICES : UNIT_CHOICES;
    CPU.a[1] = yard ? 19 : 27;
    CPU.d[1] = UINT32_MAX;
    flags_logic32(CPU.d[1]);
    CPU.a[0] = 0xfffffffe;
}

static uint32_t refresh(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0xfb48:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0xfb50 : 0xfbb0);
    case 0xfb50:
        m68k_write8(MENU, 1);
        begin_list(true);
        return resume(72, 0xfb6a);
    case 0xfbb0:
        m68k_write8(MENU, 0);
        cmp8(m68k_read8(b + OBJECT_TYPE), STARPORT);
        return resume(50, CPU.z ? 0xfc28 : 0xfbc0);
    case 0xfbc0:
        begin_list(false);
        return resume(52, 0xfbd2);
    case 0xfb6a: case 0xfbd2:
        result(lsl32(1, CPU.d[4] & 63) & CPU.d[6]);
        return resume(42, pc + (CPU.z ? 24 : 8));
    case 0xfb72: case 0xfbda:
        m68k_write8(CPU.a[3], CPU.d[4]);
        cmp16(CPU.d[3], CPU.a[0]);
        return resume(22, pc + (CPU.z ? 6 : 18));
    case 0xfb78: case 0xfbe0:
        m68k_write16(b + PRODUCT, CPU.d[4]);
        result(0);
        return resume(30, 0xfe4e);
    case 0xfb82: case 0xfbea:
        m68k_write8(CPU.a[3], CPU.d[1]);
        flags_logic8(CPU.d[1]);
        return resume(8, pc + 2);
    case 0xfb84: case 0xfbec:
        CPU.a[3]++;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], CPU.a[1]);
        return resume(38, cond_lt() ? pc - 26 : pc + 8);
    case 0xfb8c: case 0xfbf4:
        m68k_write8(pc == 0xfb8c ? BUILDING_CHOICES + 19 : UNIT_CHOICES + 27, 255);
        flags_logic16(CPU.d[5]);
        return resume(34, CPU.z ? 0xfc28 : pc == 0xfb8c ? 0xfb9a : 0xfc00);
    case 0xfb9a: case 0xfc00:
        result(m68k_read32(CPU.a[4] + 14));
        CPU.z = !(CPU.d[0] & OUTPOST);
        return resume(34, CPU.z ? 0xfc28 : pc == 0xfb9a ? 0xfba6 : 0xfc0a);
    case 0xfba6:
        m68k_write8(BUILDING_CHOICES + 19, 16);
        flags_logic8(16);
        return resume(30, 0xfc28);
    case 0xfc0a:
        slot_long(b);
        return call(40, 0x10d9e, 0xfc12);
    case 0xfc12:
        word(4, CPU.d[0]);
        CPU.a[0] = UNIT_CHOICES;
        cmp8(m68k_read8(UNIT_CHOICES + sx16(CPU.d[4])), 255);
        return resume(56, CPU.z ? 0xfc22 : 0xfc28);
    case 0xfc22:
        m68k_write8(UNIT_CHOICES + 27, CPU.d[4]);
        flags_logic8(CPU.d[4]);
        return resume(16, 0xfc28);
    case 0xfc28:
        cmp16(CPU.d[3], 0xffff);
        return resume(22, CPU.z ? 0xfc32 : 0xfc2e);
    case 0xfc2e:
        m68k_write16(b + PRODUCT, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(12, 0xfc32);
    case 0xfc32:
        result(0);
        return resume(18, 0xfe4e);
    default: abort();
    }
}
static void submit_unit(void) {
    slot_word(0);
    save(UINT32_MAX);
    push_word(CPU.d[4]);
    push_word(CPU.d[3]);
    push_word(0xffff);
}

/* Cart entries are 12 bytes apart. On success the ROM revisits the
 * same slot until the quantity reaches zero. Failure refunds one
 * item using the player's purchase price or the AI's base price. */
static uint32_t cart_offset(void) {
    CPU.d[2] = lsl32(sx16(CPU.d[5]), 2);
    CPU.d[0] = add32(2 * CPU.d[2], CPU.d[2]);
    return CPU.d[0];
}

static uint32_t starport(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2], unit = CPU.a[3], house = CPU.a[4];
    switch (pc) {
    case 0xfc82:
        cmp16(CPU.d[3], 1);
        return resume(22, CPU.z ? 0xfc8a : 0xfdaa);
    case 0xfc8a:
        CPU.d[5] = 0;
        CPU.a[5] = CART;
        m68k_write32(CPU.a[7] + 20, HOUSE_INFO);
        m68k_write32(CPU.a[7] + 16, STOCK);
        m68k_write32(CPU.a[7] + 12, UNIT_TYPES);
        flags_logic32(UNIT_TYPES);
        return resume(100, 0xfcaa);
    case 0xfcaa:
        flags_logic8(m68k_read8(CPU.a[5] + cart_offset() + 2));
        return resume(68, cond_le() ? 0xfda0 : 0xfcbe);
    case 0xfcbe:
        word(3, m68k_read16(CPU.a[5] + cart_offset()));
        m68k_write16(OVERRIDE, add16(m68k_read16(OVERRIDE), 1));
        submit_unit();
        return call(176, 0x468b2, 0xfcea);
    case 0xfcea:
        CPU.a[7] += 10;
        CPU.a[3] = CPU.a[0];
        m68k_write16(OVERRIDE, sub16(m68k_read16(OVERRIDE), 1));
        result(CPU.a[3]);
        return resume(54, CPU.z ? 0xfd72 : 0xfcfa);
    case 0xfcfa:
        m68k_write16(b + BUILDING_STATE, 1);
        m68k_write16(0xffc17c, m68k_read16(b));
        flags_logic16(m68k_read16(house + 0x2e));
        return resume(58, CPU.z ? 0xfd0c : 0xfd20);
    case 0xfd0c: {
        uint16_t id = m68k_read16(house);
        word(2, add16(id, id));
        word(0, sub16(lsl16(CPU.d[2], 4), CPU.d[2]));
        CPU.a[1] = m68k_read32(CPU.a[7] + 20);
        uint16_t delay = m68k_read16(CPU.a[1] + sx16(CPU.d[0]) + 14);
        m68k_write16(house + 0x2e, delay);
        flags_logic16(delay);
        return resume(72, 0xfd20);
    }
    case 0xfd20:
        m68k_write8(unit + LINKED_UNIT, m68k_read16(house + 0x30));
        m68k_write16(house + 0x30, m68k_read16(unit));
        word(0, add16(CPU.d[3], CPU.d[3]));
        CPU.a[1] = m68k_read32(CPU.a[7] + 16);
        flags_logic16(m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        return resume(88, CPU.z ? 0xfd40 : 0xfd3a);
    case 0xfd3a: {
        word(3, add16(CPU.d[3], CPU.d[3]));
        uint32_t addr = CPU.a[1] + sx16(CPU.d[3]);
        m68k_write16(addr, sub16(m68k_read16(addr), 1));
        return resume(22, 0xfd40);
    }
    case 0xfd40: {
        uint32_t qty = CPU.a[5] + cart_offset() + 2;
        m68k_write8(qty, m68k_read8(qty) - 1);
        flags_logic8(m68k_read8(qty));
        return resume(130, CPU.z ? 0xfd64 : 0xfd62);
    }
    case 0xfd62:
        word(5, sub16(CPU.d[5], 1));
        return resume(8, 0xfd64);
    case 0xfd64:
        CPU.d[0] = 1;
        m68k_write8(unit + OBJECT_FLAGS2, m68k_read8(unit + OBJECT_FLAGS2) | 2);
        m68k_write16(ORDERS, add16(m68k_read16(ORDERS), 1));
        return resume(54, 0xfda0);
    case 0xfd72:
        cmp16(CPU.d[4], m68k_read16(PLAYER_HOUSE));
        return resume(26, CPU.z ? 0xfd7a : 0xfd8c);
    case 0xfd7a: {
        uint32_t addr = CPU.a[5] + cart_offset() + 4;
        move_word(0, m68k_read16(addr));
        return resume(68, 0xfd9a);
    }
    case 0xfd8c:
        word(3, lsl16(CPU.d[3], 2));
        CPU.a[1] = m68k_read32(CPU.a[7] + 12);
        CPU.a[1] = m68k_read32(CPU.a[1] + sx16(CPU.d[3]));
        move_word(0, m68k_read16(CPU.a[1] + PRICE));
        return resume(60, 0xfd9a);
    case 0xfd9a:
        CPU.d[0] = sx16(CPU.d[0]);
        m68k_write32(house + HOUSE_CREDITS, add32(m68k_read32(house + HOUSE_CREDITS), CPU.d[0]));
        return resume(24, 0xfda0);
    case 0xfda0:
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], 9);
        return resume(30, cond_lt() ? 0xfcaa : 0xfdaa);
    case 0xfdaa:
        result(1);
        return resume(18, 0xfe4e);
    default: abort();
    }
}

static uint32_t order(void) {
    uint32_t b = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case 0xfc38:
        cmp8(m68k_read8(b + OBJECT_TYPE), STARPORT);
        return resume(30, CPU.z ? 0xfc82 : 0xfc40);
    case 0xfc40:
        cmp16(CPU.d[3], m68k_read16(b + PRODUCT));
        return resume(22, CPU.z ? 0xfc4e : 0xfc46);
    case 0xfc46:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0xfc76 : 0xfc4e);
    case 0xfc4e:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0xfc68 : 0xfc56);
    case 0xfc56:
        test_word_bit(b + OBJECT_FLAGS2, 1 << 13);
        return resume(38, CPU.z ? 0xfc62 : 0xfc68);
    case 0xfc62:
        cmp16(CPU.d[3], m68k_read16(b + PRODUCT));
        return resume(22, CPU.z ? 0xfc68 : 0xfc76);
    case 0xfc68:
        test_word_bit(b + OBJECT_FLAGS2, 2);
        return resume(38, CPU.z ? 0xfdb0 : 0xfc76);
    case 0xfc76:
        slot_long(b);
        return call(40, 0x103a6, 0xfc7e);
    case 0xfc7e:
        return resume(10, 0xfdb0);
    case 0xfdb0:
        cmp8(m68k_read8(b + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0xfdba : 0xfe4c);
    case 0xfdba:
        cmp16(CPU.d[3], 0xffff);
        return resume(22, CPU.z ? 0xfe4c : 0xfdc2);
    case 0xfdc2:
        cmp8(m68k_read8(b + OBJECT_TYPE), YARD);
        return resume(30, CPU.z ? 0xfdf4 : 0xfdca);
    case 0xfdca:
        word(0, lsl16(CPU.d[3], 2));
        CPU.a[4] = m68k_read32(UNIT_TYPES + sx16(CPU.d[0]));
        submit_unit();
        return call(154, 0x468b2, 0xfdee);
    case 0xfdee:
        CPU.a[7] += 10;
        return resume(26, 0xfe14);
    case 0xfdf4:
        word(0, lsl16(CPU.d[3], 2));
        CPU.a[4] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        slot_word(0xffff);
        push_word(CPU.d[4]);
        push_word(CPU.d[3]);
        push_word(0xffff);
        return call(126, 0xe580, 0xfe12);
    case 0xfe12:
        CPU.a[7] += 6;
        return resume(16, 0xfe14);
    case 0xfe14:
        CPU.a[3] = CPU.a[0];
        m68k_write8(b + OBJECT_FLAGS, m68k_read8(b + OBJECT_FLAGS) & ~64);
        result(CPU.a[3]);
        return resume(40, CPU.z ? 0xfe4c : 0xfe20);
    case 0xfe20:
        word(0, m68k_read16(CPU.a[3]));
        m68k_write8(b + LINKED_UNIT, CPU.d[0]);
        m68k_write16(b + PRODUCT, CPU.d[3]);
        word(0, lsl16(m68k_read16(CPU.a[4] + BUILD_TIME), 8));
        m68k_write16(b + TIME, CPU.d[0]);
        m68k_write16(b + PAID, 0);
        slot_word(1);
        push_long(b);
        return call(136, 0xfa0e, 0xfe44);
    case 0xfe44:
        CPU.a[7] += 28;
        result(1);
        return resume(34, 0xfe52);
    case 0xfe4c:
        result(0);
        return resume(8, 0xfe4e);
    case 0xfe4e:
        CPU.a[7] += 24;
        return resume(16, 0xfe52);
    case 0xfe52:
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

native_fn production_lookup(uint32_t pc) {
    if (pc >= 0xfa84 && pc <= 0xfb3e) return request;
    if (pc >= 0xfb48 && pc <= 0xfc32) return refresh;
    if (pc >= 0xfc82 && pc <= 0xfdaa) return starport;
    if ((pc >= 0xfc38 && pc <= 0xfc7e) || (pc >= 0xfdb0 && pc <= 0xfe52)) return order;
    return NULL;
}
