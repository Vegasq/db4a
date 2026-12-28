/* Object geometry used by UNIT callbacks. Guest positions pack Y in the
 * high word and X in the low word. Each axis is in 1/256 tile units.
 * Preserve the intermediate PCs for interrupts, including table scans. */
#include "unit_internal.h"

/* $0115CE: max(|dx|, |dy|) + floor(min(|dx|, |dy|) / 2).
 * The signed word conditions also preserve overflow for extreme inputs. */
static uint32_t map_distance(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x115ce:
        word(0, sub16(m68k_read16(sp + 4), m68k_read16(sp + 8)));
        return resume(34, cond_ge() ? 0x115da : 0x115d8);
    case 0x115d8:
        word(0, sub16(0, CPU.d[0]));
        return resume(4, 0x115da);
    case 0x115da:
        word(1, sub16(m68k_read16(sp + 6), m68k_read16(sp + 10)));
        return resume(34, cond_ge() ? 0x115e6 : 0x115e4);
    case 0x115e4:
        word(1, sub16(0, CPU.d[1]));
        return resume(4, 0x115e6);
    case 0x115e6:
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(14, cond_ge() ? 0x115ee : 0x115ea);
    case 0x115ea:
        word(0, lsr16(CPU.d[0], 1));
        return resume(24, 0x115f0);
    case 0x115ee:
        word(1, lsr16(CPU.d[1], 1));
        return resume(14, 0x115f0);
    case 0x115f0:
        word(0, add16(CPU.d[0], CPU.d[1]));
        return return_to_caller(20);
    default: abort();
    }
}

static uint32_t swap_axes(uint32_t position) {
    return (position >> 16) | (position << 16);
}

/* $0115F4 adapts packed coordinates to the X,Y arguments at $019940.
 * D7 holds the quadrant. Normalize the slope to one octant and compare
 * it to the cartridge's 32 thresholds. One full turn is 256 units. */
static uint32_t bearing(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x115f4:
        CPU.d[0] = swap_axes(m68k_read32(sp + 4));
        CPU.d[1] = swap_axes(m68k_read32(sp + 8));
        flags_logic32(CPU.d[1]);
        save(CPU.d[1]);
        save(CPU.d[0]);
        return call(116, 0x19940, 0x11612);
    case 0x11612:
        CPU.a[7] += 8;
        return return_to_caller(32);
    case 0x19940:
        word(0, m68k_read16(sp + 8) - m68k_read16(sp + 4));
        word(1, sub16(m68k_read16(sp + 10), m68k_read16(sp + 6)));
        for (int r = 7; r >= 3; r--) save(CPU.d[r]);
        CPU.d[7] = 0;
        flags_logic16(CPU.d[1]);
        return resume(122, cond_gt() ? 0x1995e : 0x1995a);
    case 0x1995a:
        word(7, CPU.d[7] + 2);
        word(1, sub16(0, CPU.d[1]));
        return resume(12, 0x1995e);
    case 0x1995e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.n ? 0x19962 : 0x19966);
    case 0x19962:
        word(7, CPU.d[7] + 1);
        word(0, sub16(0, CPU.d[0]));
        return resume(12, 0x19966);
    case 0x19966:
        CPU.a[0] = sx16(CPU.d[7]) * 2;
        word(3, m68k_read16(0x19938 + sx16(CPU.a[0])));
        CPU.d[4] = 0;
        CPU.d[5] = 0x7fff;
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(60, cond_lt() ? 0x19988 : 0x1997a);
    case 0x1997a:
        flags_logic16(CPU.d[1]);
        return resume(14, CPU.z ? 0x1999c : 0x1997e);
    case 0x1997e: {
        uint32_t divisor = sx16(CPU.d[1]);
        CPU.d[1] = lsl32(sx16(CPU.d[0]), 8);
        CPU.d[0] = divisor;
        return resume(40, 0x19994);
    }
    case 0x19988:
        CPU.d[4] = 1;
        flags_logic16(CPU.d[0]);
        return resume(22, CPU.z ? 0x1999c : 0x1998e);
    case 0x1998e:
        CPU.d[0] = sx16(CPU.d[0]);
        CPU.d[1] = lsl32(sx16(CPU.d[1]), 8);
        return resume(24, 0x19994);
    case 0x19994:
        return call(28, 0x49b42, 0x1999a);
    case 0x1999a:
        CPU.d[5] = CPU.d[1];
        flags_logic32(CPU.d[5]);
        return resume(4, 0x1999c);
    case 0x1999c:
        result(31);
        CPU.d[1] = 31;
        CPU.a[0] = 0x198b8;
        return resume(28, 0x199a4);
    case 0x199a4:
        cmp32(CPU.d[5], m68k_read32(CPU.a[0]));
        CPU.a[0] += 4;
        if (!CPU.c) return resume(24, 0x199aa);
        word(0, CPU.d[0] - 1);
        return resume(24, (uint16_t)CPU.d[0] == 0xffff ? 0x199aa : 0x199a4);
    case 0x199aa:
        word(0, add16(-CPU.d[0], CPU.d[1]));
        flags_logic16(CPU.d[4]);
        return resume(22, CPU.z ? 0x199b2 : 0x199b8);
    case 0x199b2:
        CPU.d[1] = 64;
        word(1, sub16(64, CPU.d[0]));
        move_word(0, CPU.d[1]);
        return resume(16, 0x199b8);
    case 0x199b8:
        byte(7, m68k_read8(0x199d4 + sx16(CPU.d[7])));
        flags_logic8(CPU.d[7]);
        return resume(24, CPU.z ? 0x199be : 0x199c6);
    case 0x199be:
        word(3, add16(CPU.d[3] - CPU.d[0], 64));
        return resume(26, 0x199c8);
    case 0x199c6:
        word(3, add16(CPU.d[3], CPU.d[0]));
        return resume(4, 0x199c8);
    case 0x199c8:
        move_word(0, CPU.d[3] & 0xff);
        for (int r = 3; r <= 7; r++) CPU.d[r] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

/* $047E1C writes a signed turning rate, desired heading and (for an
 * immediate change) current heading. Both half-turn ties turn forward. */
static uint32_t set_heading(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x47e1c:
        CPU.d[2] = CPU.a[2];
        CPU.a[1] = m68k_read32(sp + 4);
        word(1, m68k_read16(sp + 8));
        result(CPU.a[1]);
        return resume(46, CPU.z ? 0x47e2a : 0x47e2c);
    case 0x47e2a: return resume(10, 0x47e90);
    case 0x47e2c:
        CPU.a[2] = CPU.a[1] + BODY_TURN;
        flags_logic16(m68k_read16(sp + 12));
        return resume(38, CPU.z ? 0x47e3a : 0x47e36);
    case 0x47e36:
        CPU.a[2] = CPU.a[1] + TURRET_TURN;
        return resume(16, 0x47e3a);
    case 0x47e3a:
        m68k_write8(CPU.a[2], 0);
        m68k_write8(CPU.a[2] + 1, CPU.d[1]);
        flags_logic16(m68k_read16(sp + 10));
        return resume(46, CPU.z ? 0x47e4e : 0x47e48);
    case 0x47e48:
        m68k_write8(CPU.a[2] + 2, CPU.d[1]);
        flags_logic8(CPU.d[1]);
        return resume(22, 0x47e90);
    case 0x47e4e:
        word(0, m68k_read8(CPU.a[2] + 2));
        cmp16(CPU.d[1], CPU.d[0]);
        return resume(30, CPU.z ? 0x47e90 : 0x47e58);
    case 0x47e58: {
        uint32_t type = sx8(m68k_read8(CPU.a[1] + OBJECT_TYPE));
        CPU.a[0] = m68k_read32(0x6c5b4 + type * 4);
        uint16_t rate = m68k_read16(CPU.a[0] + 0x44);
        m68k_write8(CPU.a[2], rate * 4);
        word(0, m68k_read8(CPU.a[2] + 2));
        word(1, sub16(CPU.d[1], CPU.d[0]));
        cmp16(CPU.d[1], 0xff80);
        return resume(144, cond_le() ? 0x47e84 : 0x47e80);
    }
    case 0x47e80:
        flags_logic16(CPU.d[1]);
        return resume(14, CPU.n ? 0x47e8a : 0x47e84);
    case 0x47e84:
        cmp16(CPU.d[1], 128);
        return resume(22, cond_le() ? 0x47e90 : 0x47e8a);
    case 0x47e8a:
        byte(0, sub8(0, m68k_read8(CPU.a[2])));
        m68k_write8(CPU.a[2], CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(20, 0x47e90);
    case 0x47e90:
        CPU.a[2] = CPU.d[2];
        return return_to_caller(20);
    default: abort();
    }
}

/* $02E0A8. Measure to the nearest facing edge of a building, or directly
 * to the position of any other handle. The cartridge uses the bearing
 * from the caller to the centre, rounded to an octant and reversed. */
static uint32_t target_distance(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x2e0a8:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(sp + 4);
        move_word(3, m68k_read16(sp + 8));
        m68k_write16(CPU.a[7], CPU.d[3]);
        return call(124, 0x2e1d0, 0x2e0be);
    case 0x2e0be:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x2e15a : 0x2e0c6);
    case 0x2e0c6: {
        uint32_t position = m68k_read32(CPU.a[3] + POSITION);
        CPU.d[0] = add16((position >> 24) * 64, (position >> 8) & 255);
        CPU.d[4] = CPU.d[0];
        m68k_write16(sp, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return call(152, 0x2e256, 0x2e0ec);
    }
    case 0x2e0ec:
        m68k_write32(sp, CPU.d[0]);
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(66, 0x115f4, 0x2e0f8);
    case 0x2e0f8: {
        CPU.a[7] += 4;
        CPU.d[3] = (((CPU.d[0] + 16) >> 5) + 4) & 7;
        uint32_t type = sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE));
        uint32_t info = m68k_read32(BUILDING_TYPES + type * 4);
        uint32_t row = sx16(m68k_read16(info + 0x3c) << 3);
        CPU.a[0] = 0x6b7b6;
        uint16_t tile = CPU.d[4] + m68k_read16(CPU.a[0] + 2 * (row + CPU.d[3]));
        CPU.d[2] = 10;
        CPU.d[4] = tile & 63;
        uint32_t position = ((tile & 0xfc0u) << 18) | (CPU.d[4] << 8);
        CPU.d[0] = add32(position, 0x00800080);
        return resume(368, 0x2e162);
    }
    case 0x2e15a:
        m68k_write16(sp, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return call(36, 0x2e256, 0x2e162);
    case 0x2e162:
        CPU.d[3] = CPU.d[0];
        m68k_write32(sp, CPU.d[3]);
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(70, 0x115ce, 0x2e170);
    case 0x2e170:
        CPU.a[7] += 12;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn geometry_lookup(uint32_t pc) {
    if (pc >= 0x115ce && pc <= 0x115f0) return map_distance;
    if ((pc >= 0x115f4 && pc <= 0x11612) || (pc >= 0x19940 && pc <= 0x199c8))
        return bearing;
    if (pc >= 0x47e1c && pc <= 0x47e90) return set_heading;
    if (pc >= 0x2e0a8 && pc <= 0x2e170) return target_distance;
    return NULL;
}
