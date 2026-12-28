/* $234FC. AI construction yards use the first legal item in a five-entry
 * house list. Other factories draw once per available unit and retain
 * the best signed priority seen before an early random selection. */
#include "unit_internal.h"

static uint32_t choose_product(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x234fc:
        save(CPU.a[3]);
        save(b);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        CPU.d[3] = UINT32_MAX;
        result(CPU.a[2]);
        return resume(90, CPU.z ? 0x235d6 : 0x2350c);
    case 0x2350c:
        word(0, sx8(m68k_read8(b + HOUSE)));
        push_word(CPU.d[0]);
        return call(54, 0x2291e, 0x2351a);
    case 0x2351a:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        push_long(b);
        return call(62, 0xfe58, 0x23526);
    case 0x23526:
        CPU.a[7] += 4;
        CPU.d[4] = CPU.d[0];
        cmp8(m68k_read8(b + OBJECT_TYPE), 5);
        return resume(50, CPU.z ? 0x23532 : 0x23552);
    case 0x23532:
        push_word(0);
        push_word(sx8(m68k_read8(b + HOUSE)));
        CPU.d[0] = 0;
        push_long(0);
        return call(90, 0x4321c, 0x23548);
    case 0x23548:
        CPU.a[7] += 8;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x23552 : 0x2354e);
    case 0x2354e:
        CPU.z = !(CPU.d[4] & 1);
        CPU.d[4] &= ~1u;
        return resume(14, 0x23552);
    case 0x23552:
        cmp8(m68k_read8(b + OBJECT_TYPE), 4);
        return resume(30, CPU.z ? 0x2355a : 0x23560);
    case 0x2355a:
        CPU.d[4] &= 0xfffcffff;
        flags_logic32(CPU.d[4]);
        return resume(24, 0x23560);
    case 0x23560:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x23568 : 0x2358e);
    case 0x23568:
        CPU.d[3] = 0;
        CPU.a[2] = CPU.a[3] + 50;
        CPU.a[0] = 5;
        flags_logic32(0);
        return resume(32, 0x23572);
    case 0x23572:
        move_word(5, m68k_read16(b));
        return resume(18, CPU.z ? 0x23582 : 0x23576);
    case 0x23576: case 0x23598:
        result(lsl32(1, CPU.d[5] & 63) & CPU.d[4]);
        if (pc == 0x23576) return resume(42, CPU.z ? 0x23582 : 0x2357e);
        return resume(42, CPU.z ? 0x235cc : 0x235a0);
    case 0x2357e:
        move_word(0, CPU.d[5]);
        return resume(14, 0x235d8);
    case 0x23582:
        CPU.a[2] += 4;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], CPU.a[0]);
        return resume(38, cond_lt() ? 0x23572 : 0x2358a);
    case 0x2358a:
        result(UINT32_MAX);
        return resume(18, 0x235d8);
    case 0x2358e:
        CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[2] = CPU.a[3] = UNIT_TYPES;
        return resume(32, 0x23598);
    case 0x235a0: return call(28, 0x4396, 0x235a6);
    case 0x235a6:
        byte(0, CPU.d[0] & 3);
        flags_logic8(CPU.d[0]);
        return resume(22, CPU.z ? 0x235ac : 0x235b0);
    case 0x235ac: case 0x235ca:
        move_word(3, CPU.d[5]);
        return pc == 0x235ac ? resume(14, 0x235d6) : resume(4, 0x235cc);
    case 0x235b0:
        cmp16(CPU.d[3], 0xffff);
        return resume(22, CPU.z ? 0x235ca : 0x235b6);
    case 0x235b6:
        CPU.a[1] = m68k_read32(b);
        word(0, lsl16(CPU.d[3], 2));
        CPU.a[0] = m68k_read32(CPU.a[3] + sx16(CPU.d[0]));
        word(0, m68k_read16(CPU.a[1] + 46));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0] + 46));
        return resume(82, cond_le() ? 0x235cc : 0x235ca);
    case 0x235cc:
        CPU.a[2] += 4;
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], 32);
        return resume(46, cond_lt() ? 0x23598 : 0x235d6);
    case 0x235d6:
        move_word(0, CPU.d[3]);
        return resume(4, 0x235d8);
    case 0x235d8:
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* The link from a yard names a building under construction. */
static uint32_t linked_building(void) {
    switch (m68k_cur_block) {
    case 0x48eda:
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[1]);
        return resume(30, CPU.z ? 0x48efc : 0x48ee2);
    case 0x48ee2:
        cmp8(m68k_read8(CPU.a[1] + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x48efc : 0x48eea);
    case 0x48eea:
        word(0, sx8(m68k_read8(CPU.a[1] + LINKED_UNIT)));
        push_word(CPU.d[0]);
        return call(54, 0xbafe, 0x48ef8);
    case 0x48ef8:
        CPU.a[7] += 2;
        return return_to_caller(32);
    case 0x48efc:
        CPU.a[0] = 0;
        return return_to_caller(24);
    default: abort();
    }
}

native_fn ai_orders_lookup(uint32_t pc) {
    if (pc >= 0x234fc && pc <= 0x235d8) return choose_product;
    if (pc >= 0x48eda && pc <= 0x48efc) return linked_building;
    return NULL;
}
