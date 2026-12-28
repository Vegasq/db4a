/* $00E580 initializes a building before either returning it for the
 * production queue (tile -1) or attempting immediate placement.
 * A failed placement releases the record and its candidate node. */
#include "unit_internal.h"

enum { LEVEL = 0x54, UPGRADE = 0x55, CANDIDATE = 0x60, COUNTS = 0x4a9f2, ICONS = 0x4aa24 };

static uint32_t create(void) {
    uint32_t pc = m68k_cur_block, frame = CPU.a[6], b = CPU.a[3], type = CPU.a[4];
    switch (pc) {
    case 0xe580:
        save(frame);
        frame = CPU.a[6] = CPU.a[7];
        CPU.a[7] -= 24;
        m68k_write32(frame - 20, CPU.d[3]);
        m68k_write32(frame - 16, CPU.d[4]);
        for (int i = 2; i <= 4; ++i) m68k_write32(frame - 12 + 4*(i - 2), CPU.a[i]);
        word(3, m68k_read16(frame + 10));
        word(4, m68k_read16(frame + 12));
        word(0, lsl16(CPU.d[3], 2));
        CPU.a[4] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        slot_word(CPU.d[3]);
        push_word(m68k_read16(frame + 8));
        return call(206, 0xb906, 0xe5ac);
    case 0xe5ac:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0xe5b4 : 0xe5ba);
    case 0xe5b4:
        CPU.a[0] = 0;
        return resume(18, 0xe6c2);
    case 0xe5ba: {
        CPU.d[0] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[2] = m68k_read32(COUNTS + CPU.d[0]);
        uint32_t addr = CPU.a[2] + sx16(CPU.d[3]);
        m68k_write8(addr, add8(m68k_read8(addr), 1));
        m68k_write8(b + HOUSE, CPU.d[4]);
        m68k_write16(b + 0x4c, CPU.d[4]);
        m68k_write8(b + 5, m68k_read8(b + 5) | 4);
        CPU.d[0] = 0;
        m68k_write32(b + POSITION, 0);
        m68k_write8(b + LINKED_UNIT, 255);
        m68k_write16(b + BUILDING_STATE, 0xffff);
        slot_long(b);
        return call(220, 0x204e4, 0xe5f6);
    }
    case 0xe5f6:
        m68k_write16(b + CANDIDATE, CPU.d[0]);
        cmp16(CPU.d[3], 15);
        return resume(34, CPU.z ? 0xe600 : 0xe614);
    case 0xe600: case 0xe61a: {
        unsigned reg = pc == 0xe600 ? 0 : 1;
        uint32_t icons = CPU.a[reg] = m68k_read32(ICONS);
        uint16_t group = m68k_read16(icons + (reg ? 48 : 46));
        CPU.d[0] = add32(group, group);
        uint16_t tile = m68k_read16(icons + CPU.d[0] + 2);
        m68k_write16(b + 0x4e, tile);
        flags_logic16(tile);
        return resume(70, reg ? 0xe62e : 0xe614);
    }
    case 0xe614:
        cmp16(CPU.d[3], 16);
        return resume(22, CPU.z ? 0xe61a : 0xe62e);
    case 0xe62e:
        m68k_write16(b + HIT_POINTS, m68k_read16(type + MAX_HIT_POINTS));
        m68k_write16(b + 0x5e, m68k_read16(type + MAX_HIT_POINTS));
        flags_logic16(CPU.d[4]);
        return resume(54, CPU.z ? 0xe63e : 0xe64a);
    case 0xe63e:
        cmp16(CPU.d[3], 3);
        return resume(22, CPU.z ? 0xe644 : 0xe64a);
    case 0xe644:
        m68k_write8(b + LEVEL, 1);
        flags_logic8(1);
        return resume(16, 0xe64a);
    case 0xe64a:
        test_word_bit(type + TYPE_FLAGS, 2);
        return resume(38, CPU.z ? 0xe66c : 0xe656);
    case 0xe656:
        slot_long(b);
        return call(40, 0x10ba2, 0xe65e);
    case 0xe65e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0xe666 : 0xe662);
    case 0xe662: case 0xe666:
        result(pc == 0xe662 ? 100 : 0);
        return resume(pc == 0xe662 ? 18 : 8, 0xe668);
    case 0xe668:
        m68k_write8(b + UPGRADE, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(12, 0xe66c);
    case 0xe66c:
        m68k_write16(b + 0x52, 0xffff);
        slot_word(0xfffe);
        push_long(b);
        return call(70, 0xfa84, 0xe67e);
    case 0xe67e:
        CPU.a[7] += 4;
        m68k_write16(b + 0x56, 0);
        cmp16(CPU.d[4], m68k_read16(PLAYER_HOUSE));
        return resume(58, CPU.z ? 0xe69c : 0xe68e);
    case 0xe68e:
        slot_long(b);
        return call(40, 0x10a98, 0xe696);
    case 0xe696:
        m68k_write8(b + UPGRADE, 0);
        flags_logic8(0);
        return resume(16, 0xe69c);
    case 0xe69c:
        cmp16(m68k_read16(frame + 14), 0xffff);
        return resume(30, CPU.z ? 0xe6c0 : 0xe6a4);
    case 0xe6a4:
        slot_word(m68k_read16(frame + 14));
        push_long(b);
        return call(58, 0xe6cc, 0xe6b0);
    case 0xe6b0:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xe6b6 : 0xe6c0);
    case 0xe6b6:
        slot_long(b);
        return call(40, 0xba52, 0xe6be);
    case 0xe6be:
        CPU.a[3] = 0;
        return resume(8, 0xe6c0);
    case 0xe6c0:
        CPU.a[0] = b;
        return resume(4, 0xe6c2);
    case 0xe6c2:
        CPU.d[3] = m68k_read32(frame - 20);
        CPU.d[4] = m68k_read32(frame - 16);
        for (int i = 2; i <= 4; ++i) CPU.a[i] = m68k_read32(frame - 12 + 4*(i - 2));
        CPU.a[7] = frame;
        CPU.a[6] = restore();
        return return_to_caller(80);
    default: abort();
    }
}

native_fn building_create_lookup(uint32_t pc) {
    if (pc >= 0xe580 && pc <= 0xe6c2) return create;
    return NULL;
}
