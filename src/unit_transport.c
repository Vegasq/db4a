/* UNIT[47]. Test the carried unit against a requested tile or building.
 * A clear tile returns zero and leaves the unit at the proposed position.
 * A blocked one resets its position to -1. */
#include "unit_internal.h"

static uint32_t check_drop(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x45b6a:
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        word(3, unit_argument(CPU.a[2]));
        slot_word(CPU.d[3]);
        return call(138, 0x2e3b2, 0x45b88);
    case 0x45b88:
        word(4, CPU.d[0]);
        compare_kind(CPU.d[3], 2);
        return resume(88, CPU.z ? 0x45bf4 : 0x45ba2);
    case 0x45ba2:
        cmp32(CPU.d[0], 3);
        return resume(32, CPU.z ? 0x45bae : 0x45baa);
    case 0x45baa: case 0x45bba:
        return resume(10, 0x45c3e);
    case 0x45bae:
        slot_word(CPU.d[4]);
        return call(36, 0x5798, 0x45bb6);
    case 0x45bb6:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x45bba : 0x45bbe);
    case 0x45bbe: case 0x45c10:
        slot_long(m68k_read32(CURRENT_UNIT));
        return call(56, 0x48eb4, pc + 12);
    case 0x45bca: case 0x45c1c:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x45c3e : pc + 6);
    case 0x45bd0:
        slot_word(CPU.d[3]);
        return call(36, 0x2e256, 0x45bd8);
    case 0x45bd8:
        m68k_write32(CPU.a[2] + POSITION, CPU.d[0]);
        slot_long(CPU.a[2]);
        return call(56, 0x46f68, 0x45be4);
    case 0x45be4:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x45be8 : 0x45bec);
    case 0x45be8: case 0x45c0c: case 0x45c3a:
        result(0);
        return resume(18, 0x45c40);
    case 0x45bec:
        result(UINT32_MAX);
        m68k_write32(CPU.a[2] + POSITION, CPU.d[0]);
        return resume(34, 0x45c3e);
    case 0x45bf4: case 0x45c22:
        slot_word(CPU.d[4]);
        return call(36, 0xbafe, pc + 8);
    case 0x45bfc:
        CPU.a[1] = m68k_read32(CURRENT_UNIT);
        byte(0, m68k_read8(CPU.a[0] + HOUSE));
        cmp8(CPU.d[0], m68k_read8(CPU.a[1] + HOUSE));
        return resume(54, CPU.z ? 0x45c0c : 0x45c10);
    case 0x45c2a:
        slot_long(CPU.a[0]);
        push_long(CPU.a[2]);
        return call(54, 0x556a, 0x45c34);
    case 0x45c34:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x45c3a : 0x45c3e);
    case 0x45c3e:
        result(1);
        return resume(8, 0x45c40);
    case 0x45c40:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* $046F68. Reject impassable terrain before testing occupants.
 * Class 4 and type 25 bypass occupancy. Class 1 can share a cell
 * with a hostile class 0 unit, provided there is no building. */
static uint32_t blocked(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x46f68:
        save(CPU.a[4]);
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        result(CPU.a[2]);
        return resume(74, CPU.z ? 0x46f74 : 0x46f7a);
    case 0x46f74: case 0x46fe4: case 0x4704c: case 0x47062:
        result(1);
        return resume(pc == 0x47062 ? 8 : 18, 0x47064);
    case 0x46f7a:
        CPU.a[4] = type_record(CPU.a[2]);
        CPU.d[3] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[3]);
        return call(230, 0x57e6, 0x46fb2);
    case 0x46fb2: {
        CPU.a[7] += 2;
        uint32_t type = sx8(m68k_read8(CPU.a[2] + OBJECT_TYPE));
        uint32_t info = m68k_read32(UNIT_TYPES + sx16(type * 4));
        CPU.d[2] = sx16(m68k_read16(info + MOVEMENT_CLASS));
        CPU.d[0] = add32(sx16(CPU.d[0] * 28), CPU.d[2]);
        CPU.a[0] = TERRAIN_INFO;
        flags_logic8(m68k_read8(CPU.a[0] + CPU.d[0]));
        return resume(192, CPU.z ? 0x46fe4 : 0x46fe8);
    }
    case 0x46fe8:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x46ff8 : 0x46ff0);
    case 0x46ff0:
        cmp16(m68k_read16(CPU.a[4] + MOVEMENT_CLASS), 4);
        return resume(30, CPU.z ? 0x46ff8 : 0x46ffc);
    case 0x46ff8: case 0x4705e:
        result(0);
        return resume(18, 0x47064);
    case 0x46ffc: case 0x47050:
        push_word(CPU.d[3]);
        return call(38, pc == 0x46ffc ? 0x1a934 : 0x1a96e, pc + 8);
    case 0x47004:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x47050 : 0x4700c);
    case 0x4700c:
        cmp32(CPU.a[3], CPU.a[2]);
        return resume(16, CPU.z ? 0x47050 : 0x47010);
    case 0x47010:
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        push_word(CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        push_word(CPU.d[0]);
        return call(80, 0x23720, 0x47026);
    case 0x47026:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x4702c : 0x4704c);
    case 0x4702c:
        cmp16(m68k_read16(CPU.a[4] + MOVEMENT_CLASS), 1);
        return resume(30, CPU.z ? 0x47034 : 0x4704c);
    case 0x47034:
        CPU.a[0] = type_record(CPU.a[3]);
        flags_logic16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS));
        return resume(90, CPU.z ? 0x47050 : 0x4704c);
    case 0x47058:
        CPU.a[7] += 2;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x4705e : 0x47062);
    case 0x47064:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[4] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn transport_lookup(uint32_t pc) {
    if (pc >= 0x45b6a && pc <= 0x45c40) return check_drop;
    if (pc >= 0x46f68 && pc <= 0x47064) return blocked;
    return NULL;
}
