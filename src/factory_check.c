/* $DEA0 revalidates a construction yard or heavy factory after a
 * prerequisite disappears. There are two products to check: the live
 * linked record, and the next type saved at +$52. */
#include "unit_internal.h"

enum { NEXT_TYPE = 0x52, CANCEL = 0x103a6, DONE = 0xe256 };

static uint32_t dependency(unsigned bit, uint32_t missing, uint32_t present) {
    CPU.z = !(CPU.d[3] & (1u << bit));
    return resume(18, CPU.z ? missing : present);
}

static uint32_t linked(uint32_t table, uint32_t none) {
    uint32_t index = sx8(m68k_read8(CPU.a[2] + LINKED_UNIT));
    CPU.a[3] = m68k_read32(table + lsl32(index, 2));
    result(CPU.a[3]);
    return resume(88, CPU.z ? none : m68k_cur_block + 24);
}

static uint32_t check_active(uint32_t skip) {
    CPU.d[0] = m68k_read16(CPU.a[2] + OBJECT_FLAGS2);
    flags_logic16(CPU.d[0]);
    CPU.z = !(CPU.d[0] & 0x4000);
    return resume(38, CPU.z ? skip : m68k_cur_block + 12);
}

static uint32_t branch_table(void) {
    uint32_t table = m68k_cur_block + 10;
    uint32_t offset = add32(CPU.d[0], CPU.d[0]);
    move_word(0, m68k_read16(table + offset));
    return resume(40, table + sx16(CPU.d[0]));
}

static uint32_t select_type(uint16_t type, unsigned cycles, uint32_t next) {
    m68k_write16(CPU.a[2] + NEXT_TYPE, type);
    flags_logic16(type);
    return resume(cycles, next);
}

static uint32_t check_factory(void) {
    uint32_t pc = m68k_cur_block, factory = CPU.a[2];
    switch (pc) {
    case 0xdea0:
        save(CPU.a[3]);
        save(factory);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        flags_logic8(m68k_read8(CPU.a[2] + LINKED_UNIT));
        return resume(90, CPU.n ? 0xdeb0 : 0xdebc);
    case 0xdeb0: {
        m68k_write8(factory + LINKED_UNIT, 255);
        uint16_t flags = m68k_read16(factory + OBJECT_FLAGS2) & 0x9fff;
        m68k_write16(factory + OBJECT_FLAGS2, flags);
        flags_logic16(flags);
        return resume(36, 0xdebc);
    }
    case 0xdebc:
        word(0, sx8(m68k_read8(factory + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0xdeca);
    case 0xdeca:
        CPU.d[3] = m68k_read32(CPU.a[0] + 14);
        byte(0, m68k_read8(factory + OBJECT_TYPE));
        cmp8(CPU.d[0], 4);
        return resume(50, CPU.z ? 0xe11c : 0xdeda);
    case 0xdeda:
        cmp8(CPU.d[0], 8);
        return resume(22, CPU.z ? 0xdee4 : 0xdee0);
    case 0xdee0: return resume(10, DONE);

    /* Construction yard. The first two missing prerequisites dispatch
     * through separate ROM tables for live and queued products. */
    case 0xdee4: return dependency(9, 0xdeec, 0xdfb0);
    case 0xdeec: return linked(BUILDING_TABLE, 0xdf5e);
    case 0xdf04: case 0xdfd0:
        CPU.d[0] = sub32(sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE)), pc == 0xdf04 ? 2 : 4);
        if (pc == 0xdf04) return resume(46, CPU.n ? 0xdf5e : 0xdf10);
        return resume(46, CPU.n ? 0xe022 : 0xdfdc);
    case 0xdf10: case 0xdf68: case 0xdfdc: case 0xe02e:
        cmp32(CPU.d[0], pc == 0xe02e ? 11 : pc == 0xdfdc ? 12 : 16);
        if (!cond_gt()) return resume(32, pc == 0xe02e ? 0xe038 : pc + 8);
        if (pc == 0xdf10) return resume(32, 0xdf5e);
        if (pc == 0xdf68) return resume(32, 0xdfa6);
        return resume(32, pc == 0xdfdc ? 0xe022 : DONE);
    case 0xdf18: case 0xdf70: case 0xdfe4: case 0xe038: return branch_table();
    case 0xdf44: return check_active(0xdf5e);
    case 0xdf50: case 0xe014: case 0xe0a0: case 0xe0fa: case 0xe170: case 0xe208:
        slot_long(factory);
        return call(40, CANCEL, pc + 8);
    case 0xdf58: case 0xe01c: case 0xe0a8: case 0xe102: case 0xe178: case 0xe210: {
        uint8_t flags = m68k_read8(factory + OBJECT_FLAGS2);
        CPU.z = !(flags & 64);
        m68k_write8(factory + OBJECT_FLAGS2, flags & ~64);
        return resume(22, pc + 6);
    }
    case 0xdf5e: case 0xe022:
        CPU.d[0] = sub32(sx16(m68k_read16(factory + NEXT_TYPE)), pc == 0xdf5e ? 2 : 5);
        if (pc == 0xdf5e) return resume(42, CPU.n ? 0xdfa6 : 0xdf68);
        return resume(42, CPU.n ? DONE : 0xe02e);
    case 0xdf9c: return select_type(9, 26, DONE);
    case 0xdfa6: return select_type(1, 26, DONE);
    case 0xdfb0: return dependency(18, 0xdfb8, 0xe064);
    case 0xdfb8: return linked(BUILDING_TABLE, 0xe022);
    case 0xe008: return check_active(0xe022);
    case 0xe05a: return select_type(18, 26, DONE);
    case 0xe064: return dependency(4, 0xe06a, 0xe0c6);
    case 0xe06a: return linked(BUILDING_TABLE, 0xe0ae);
    case 0xe082:
        byte(0, m68k_read8(CPU.a[3] + OBJECT_TYPE));
        cmp8(CPU.d[0], 5);
        return resume(34, CPU.z ? 0xe094 : 0xe08c);
    case 0xe08c:
        cmp8(CPU.d[0], 13);
        return resume(22, CPU.z ? 0xe094 : 0xe092);
    case 0xe092: return resume(10, 0xe0ae);
    case 0xe094: return check_active(0xe0ae);
    case 0xe0ae:
        word(0, m68k_read16(factory + NEXT_TYPE));
        cmp16(CPU.d[0], 5);
        return resume(34, CPU.z ? 0xe0c0 : 0xe0b8);
    case 0xe0b8:
        cmp16(CPU.d[0], 13);
        return resume(22, CPU.z ? 0xe0c0 : 0xe0be);
    case 0xe0be: return resume(10, 0xe0c6);
    case 0xe0c0: return select_type(4, 16, 0xe0c6);
    case 0xe0c6: return dependency(11, 0xe0ce, DONE);
    case 0xe0ce: return linked(BUILDING_TABLE, 0xe108);
    case 0xe0e6:
        cmp8(m68k_read8(CPU.a[3] + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0xe0ee : 0xe108);
    case 0xe0ee: return check_active(0xe108);
    case 0xe108:
        cmp16(m68k_read16(factory + NEXT_TYPE), 2);
        return resume(30, CPU.z ? 0xe112 : DONE);
    case 0xe112: return select_type(11, 26, DONE);

    /* Heavy factory. Without prerequisite 18, test the pending type.
     * Without 5, reread the linked record (even after cancellation). */
    case 0xe11c:
        CPU.d[0] = CPU.d[3] & 0x40000;
        cmp32(CPU.d[0], 0x40000);
        return resume(60, CPU.z ? 0xe1c4 : 0xe12e);
    case 0xe12e: return linked(UNIT_TABLE, 0xe17e);
    case 0xe146:
        byte(0, m68k_read8(CPU.a[3] + OBJECT_TYPE));
        cmp8(CPU.d[0], 7);
        return resume(34, CPU.z ? 0xe164 : 0xe150);
    case 0xe150: case 0xe156: case 0xe15c:
        cmp8(CPU.d[0], pc == 0xe150 ? 9 : pc == 0xe156 ? 10 : 17);
        return resume(22, CPU.z ? 0xe164 : pc + 6);
    case 0xe162: return resume(10, 0xe17e);
    case 0xe164: return check_active(0xe17e);
    case 0xe17e:
        word(0, m68k_read16(factory + NEXT_TYPE));
        cmp16(CPU.d[0], 7);
        return resume(34, CPU.z ? 0xe19c : 0xe188);
    case 0xe188: case 0xe18e: case 0xe194:
        cmp16(CPU.d[0], pc == 0xe188 ? 9 : pc == 0xe18e ? 10 : 17);
        return resume(22, CPU.z ? 0xe19c : pc + 6);
    case 0xe19a: return resume(10, 0xe1c4);
    case 0xe19c: case 0xe22e:
        byte(0, m68k_read8(factory + HOUSE));
        cmp8(CPU.d[0], 1);
        return resume(34, pc + (CPU.z ? 18 : 10));
    case 0xe1a6: case 0xe238:
        cmp8(CPU.d[0], 2);
        return resume(22, pc + (CPU.z ? 16 : 6));
    case 0xe1ac: return resume(10, 0xe1be);
    case 0xe1ae: return select_type(13, 26, 0xe1c4);
    case 0xe1b6: return select_type(14, 26, 0xe1c4);
    case 0xe1be: return select_type(15, 16, 0xe1c4);
    case 0xe1c4: return dependency(5, 0xe1cc, DONE);
    case 0xe1cc: return linked(UNIT_TABLE, 0xe216);
    case 0xe1e4: case 0xe216:
        /* An idle heavy factory can reach $E216 with a null link.
         * The original read at $000002 returns $FF from the reset SSP.
         * There is no unit type to cancel, nor a vector in linked data. */
        byte(0, CPU.a[3] ? m68k_read8(CPU.a[3] + OBJECT_TYPE) : 0xff);
        cmp8(CPU.d[0], 8);
        return resume(34, pc + (CPU.z ? 24 : 10));
    case 0xe1ee: case 0xe1f4: case 0xe220: case 0xe226:
        cmp8(CPU.d[0], (pc == 0xe1ee || pc == 0xe220) ? 11 : 12);
        return resume(22, CPU.z ? (pc < 0xe200 ? 0xe1fc : 0xe22e) : pc + 6);
    case 0xe1fa: return resume(10, 0xe216);
    case 0xe1fc: return check_active(0xe216);
    case 0xe22c: return resume(10, DONE);
    case 0xe23e: return resume(10, 0xe250);
    case 0xe240: return select_type(13, 26, DONE);
    case 0xe248: return select_type(14, 26, DONE);
    case 0xe250: return select_type(15, 16, DONE);
    case DONE:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

native_fn factory_check_lookup(uint32_t pc) {
    if (pc >= 0xdea0 && pc <= DONE) return check_factory;
    return NULL;
}
