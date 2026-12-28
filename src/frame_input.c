/* The two in-mission VBlank callbacks. $608E handles the building
 * outline, $6D0C ordinary play. Both publish the previous sprite list
 * first, then poll the pad, move the camera and prepare the next list. */
#include "unit_internal.h"

enum {
    CURSOR = 0xffbf12, DELTA = 0xffbf34, FRACTION = 0xffbf3c,
    CURSOR_SPEED = 0xffbf40, LAST = 0xffbf48, HOLD = 0xffbf4a, CLOCKS = 0xffc58c,
    PHASE = 0xffbf68, VIEW = 0xffe3be, X_MIN = 0xffe3d2, Y_MIN = 0xffe3ce,
    ONE = 0x10000, MAX_SPEED = 3 * ONE
};

static uint32_t swap(uint32_t v) { return (v >> 16) | (v << 16); }

static uint32_t start_frame(void) {
    uint32_t pc = m68k_cur_block;
    bool place = pc < 0x6d0c;
    switch (pc) {
    case 0x608e: case 0x6d0c: return call(18, 0x6712, pc + 4);
    case 0x6092: case 0x6d10: {
        uint8_t tick = add8(m68k_read8(PHASE + 1), 1);
        m68k_write8(PHASE + 1, tick);
        m68k_write8(PHASE + 1, tick & 7);
        flags_logic8(tick & 7);
        return resume(54, CPU.z ? pc + 18 : (place ? 0x612c : 0x6da8));
    }
    case 0x60a4: case 0x6d22: {
        uint8_t frame = m68k_read8(PHASE) & 7;
        m68k_write8(PHASE, frame);
        m68k_write8(PHASE, frame + 1);
        CPU.d[0] = asl16(frame, 7);
        CPU.a[0] = 0x690c + CPU.d[0];
        return call(place ? 128 : 124, 0x14b0, place ? 0x60c8 : 0x6d44);
    }
    case 0x612c: case 0x6da8:
        CPU.a[0] = CLOCKS;
        result(m68k_read32(CLOCKS));
        return resume(42, cond_le() ? pc + 12 : pc + 10);
    case 0x6136: case 0x6db2:
        CPU.d[0] = sub32(CPU.d[0], 1);
        return resume(16, pc + 2);
    case 0x6138: case 0x6db4: {
        uint32_t base = CPU.a[0];
        m68k_write32(base, CPU.d[0]);
        m68k_write32(base + 4, m68k_read32(0xffe01a));
        CPU.d[0] = m68k_read32(base + 8);
        CPU.d[1] = m68k_read32(base + 12);
        CPU.a[0] += 16;
        CPU.a[1] = CPU.a[0] + 1;
        flags_logic8(m68k_read8(CPU.a[0]));
        return resume(82, CPU.z ? pc + 18 : pc + 16);
    }
    case 0x6148: case 0x6dc4:
        CPU.d[0] = add32(CPU.d[0], 1);
        return resume(16, pc + 2);
    case 0x614a: case 0x6dc6:
        flags_logic8(m68k_read8(CPU.a[1]));
        return resume(18, CPU.z ? pc + 6 : pc + 4);
    case 0x614e: case 0x6dca:
        CPU.d[1] = add32(CPU.d[1], 1);
        return resume(16, pc + 2);
    case 0x6150: case 0x6dcc:
        CPU.a[0] -= 8;
        m68k_write32(CPU.a[0] + 4, CPU.d[1]);
        m68k_write32(CPU.a[0], CPU.d[0]);
        flags_logic32(CPU.d[0]);
        CPU.a[3] = CURSOR;
        return call(66, 0x5e26, pc + 14);
    case 0x615e: case 0x6dda:
        return resume(10, CPU.z ? pc + 4 : (place ? 0x66f4 : 0x71f2));
    case 0x6162: case 0x6dde:
        flags_logic8(m68k_read8(0xffbf7f));
        return resume(26, CPU.z ? pc + 10 : (place ? 0x66f4 : 0x7202));
    case 0x6de8:
        flags_logic16(m68k_read16(CPU.a[3] + 32));
        return resume(22, cond_ge() ? 0x6df8 : 0x6df0);
    case 0x6df0: return call(18, 0x5980, 0x6df4);
    case 0x6df4: return resume(10, 0x706c);
    case 0x616c: case 0x6df8: {
        uint8_t mask = m68k_read8(0xffe41e) & 0xdf;
        m68k_write8(0xffe41e, mask);
        flags_logic8(mask);
        return call(44, 0xec0, pc + 10);
    }
    case 0x6176:
        word(5, CPU.d[0]);
        CPU.d[5] = swap(CPU.d[5]);  /* remember buttons before grid alignment */
        flags_logic32(CPU.d[5]);
        return resume(8, 0x617a);
    default: abort();
    }
}

/* Accelerate by 1/16 pixel, up to three pixels. Holding C uses
 * seven pixels for sixty ticks and fourteen after that. */
static uint32_t accelerate(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x617a: case 0x6e02:
        word(5, CPU.d[0]);
        CPU.d[2] = CPU.d[3] = 0;
        CPU.d[6] = add32(m68k_read32(CURSOR_SPEED), 4096);
        cmp32(CPU.d[6], MAX_SPEED);
        return resume(96, CPU.c ? pc + 32 : pc + 26);
    case 0x6194: case 0x6e1c:
        CPU.d[6] = MAX_SPEED;
        flags_logic32(MAX_SPEED);
        return resume(12, pc + 6);
    case 0x619a: case 0x6e22:
        m68k_write32(CURSOR_SPEED, CPU.d[6]);
        CPU.d[7] = sub32(0, CPU.d[6]);
        move_word(1, CPU.d[5] & 15);
        return resume(56, CPU.z ? pc + 24 : pc + 18);
    case 0x61ac: case 0x6e34:
        CPU.z = !(CPU.d[5] & 32);
        return resume(18, CPU.z ? pc + 6 : pc + 14);
    case 0x61b2: case 0x6e3a:
        m68k_write16(HOLD, 60);
        flags_logic16(60);
        return resume(20, pc + 8);
    case 0x61ba: case 0x6e42:
        CPU.z = !(CPU.d[5] & 32);
        return resume(18, CPU.z ? pc + 44 : pc + 6);
    case 0x61c0: case 0x6e48:
        CPU.d[6] = 14 * ONE;
        CPU.d[7] = -14 * ONE;
        flags_logic16(m68k_read16(HOLD));
        return resume(50, CPU.z ? pc + 38 : pc + 20);
    case 0x61d4: case 0x6e5c:
        m68k_write16(HOLD, sub16(m68k_read16(HOLD), 1));
        CPU.d[6] = 7 * ONE;
        CPU.d[7] = -7 * ONE;
        flags_logic32(CPU.d[7]);
        return resume(44, pc + 18);
    case 0x61e6: case 0x6e6e:
        word(0, lsl16(CPU.d[0] & 15, 2));
        return resume(44, pc + 10 + (uint16_t)CPU.d[0]);
    default: abort();
    }
}

/* Each table entry is itself a four-byte BRA.W. Opposing directions
 * skip movement and go straight to the appropriate scroll routine. */
static uint32_t branch(void) {
    static const uint16_t play[16] = {
        0x6eb8, 0x6ec6, 0x6ede, 0x7066, 0x6ecc, 0x6eca, 0x6ed0, 0x7066,
        0x6ed8, 0x6ed6, 0x6edc, 0x7066, 0x7066, 0x7066, 0x7066, 0x7066
    };
    static const uint16_t place[16] = {
        0x6230, 0x6276, 0x62fc, 0x64d2, 0x62b0, 0x62aa, 0x62e6, 0x64d2,
        0x62f2, 0x62ec, 0x62f6, 0x64d2, 0x64d2, 0x64d2, 0x64d2, 0x64d2
    };
    uint32_t pc = m68k_cur_block;
    return resume(10, pc < 0x6d0c ? place[(pc - 0x61f0) / 4] : play[(pc - 0x6e78) / 4]);
}

static void set_motion(unsigned axis, uint32_t speed) {
    CPU.d[axis + 2] = speed;
    flags_logic32(speed);
}

static uint32_t choose_motion(void) {
    switch (m68k_cur_block) {
    case 0x6eb8:
        m68k_write32(CURSOR_SPEED, ONE);
        flags_logic32(ONE);
        return resume(38, 0x6ffe);
    case 0x6ec6: set_motion(1, CPU.d[7]); return resume(14, 0x6ee0);
    case 0x6eca: set_motion(1, CPU.d[7]); return resume(4, 0x6ecc);
    case 0x6ecc: set_motion(0, CPU.d[7]); return resume(14, 0x6ee0);
    case 0x6ed0:
        set_motion(0, CPU.d[7]);
        set_motion(1, CPU.d[6]);
        return resume(18, 0x6ee0);
    case 0x6ed6: set_motion(1, CPU.d[7]); return resume(4, 0x6ed8);
    case 0x6ed8: set_motion(0, CPU.d[6]); return resume(14, 0x6ee0);
    case 0x6edc: set_motion(0, CPU.d[6]); return resume(4, 0x6ede);
    case 0x6ede: set_motion(1, CPU.d[6]); return resume(4, 0x6ee0);
    case 0x6302: case 0x6ee0: {
        bool place = m68k_cur_block == 0x6302;
        if (place) m68k_write16(LAST, CPU.d[5]);
        CPU.d[6] = CPU.d[2];
        CPU.d[7] = CPU.d[3];
        flags_logic32(CPU.d[7]);
        CPU.z = !(CPU.d[5] & 32);
        if (place) return resume(42, CPU.z ? 0x6410 : 0x6314);
        return resume(26, CPU.z ? 0x6f90 : 0x6eec);
    }
    default: abort();
    }
}
/* Keep moving along the old axis until the outline lies on the grid,
 * including after a direction change or release. */
static uint32_t align_outline(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x6230:
        m68k_write32(CURSOR_SPEED, ONE);
        move_word(7, m68k_read16(LAST));
        return resume(54, CPU.z ? 0x6462 : 0x6244);
    case 0x6244:
        CPU.d[0] = 0;
        move_word(6, add16(m68k_read16(VIEW), m68k_read16(CPU.a[3])) & 31);
        return resume(50, CPU.z ? 0x6258 : 0x6252);
    case 0x6252:
        move_word(0, CPU.d[7] & 12);
        return resume(16, 0x6258);
    case 0x6258:
        word(7, CPU.d[7] & 3);
        move_word(6, add16(m68k_read16(VIEW + 2), m68k_read16(CPU.a[3] + 2)) & 31);
        return resume(58, CPU.z ? 0x626c : 0x626a);
    case 0x626a:
        move_word(0, CPU.d[0] | CPU.d[7]);
        return resume(4, 0x626c);
    case 0x626c:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x6272 : 0x617a);
    case 0x6272: return resume(10, 0x6462);
    case 0x6276: set_motion(1, CPU.d[7]); return resume(4, 0x6278);
    case 0x62b0: set_motion(0, CPU.d[7]); return resume(4, 0x62b2);
    case 0x62f2: set_motion(0, CPU.d[6]); return resume(14, 0x62b2);
    case 0x62fc: set_motion(1, CPU.d[6]); return resume(14, 0x6278);
    case 0x6278: case 0x62b2: {
        unsigned axis = pc == 0x6278 ? 0 : 2;
        move_word(0, add16(m68k_read16(VIEW + axis), m68k_read16(CPU.a[3] + axis)) & 31);
        return resume(axis ? 46 : 42, CPU.z ? 0x6302 : pc + (axis ? 16 : 14));
    }
    case 0x6286: case 0x62c2: {
        bool y = pc == 0x62c2;
        word(0, m68k_read16(LAST) & (y ? 3 : 12));
        word(5, CPU.d[5] | CPU.d[0]);
        set_motion(y, ONE);
        CPU.z = !(CPU.d[0] & (y ? 2 : 8));
        return resume(62, CPU.z ? pc + 24 : pc + 34);
    }
    case 0x629e: case 0x62da:
        CPU.d[5] |= pc == 0x629e ? 4 : 1;
        set_motion(pc == 0x62da, -ONE);
        return resume(24, pc + 10);
    case 0x62a8: case 0x62e4: return resume(10, 0x6302);
    case 0x62aa: case 0x62e6: case 0x62ec: case 0x62f6: {
        bool right = pc == 0x62ec || pc == 0x62f6;
        bool down = pc == 0x62e6 || pc == 0x62f6;
        if (pc == 0x62ec || pc == 0x62aa) {
            set_motion(1, CPU.d[7]);
            set_motion(0, CPU.d[right ? 6 : 7]);
        } else {
            set_motion(0, CPU.d[right ? 6 : 7]);
            set_motion(1, CPU.d[down ? 6 : 7]);
        }
        return resume(18, 0x6302);
    }
    default: abort();
    }
}

/* Camera-first motion with C held. At a map boundary hand the excess
 * to the cursor. Placement reserves room for the entire outline. */
static void start_axis(unsigned axis) {
    unsigned reg = 2 + axis;
    CPU.d[reg] = swap(CPU.d[reg]);
    word(6, add16(m68k_read16(VIEW + 2 * axis), CPU.d[reg]));
    cmp16(CPU.d[6], m68k_read16(axis ? Y_MIN : X_MIN));
}

static void difference(unsigned axis, unsigned edge) {
    word(2 + axis, sub16(CPU.d[6], m68k_read16(edge)));
}

static void excess(unsigned axis) {
    uint32_t dest = CPU.a[3] + 2 * axis;
    m68k_write16(dest, add16(m68k_read16(dest), CPU.d[2 + axis]));
}

static void cap_outline(unsigned axis) {
    CPU.a[2] = sx16(m68k_read16(CPU.a[3] + 6));
    CPU.a[2] = m68k_read32(CPU.a[2] + 8);
    uint32_t index = sx16(m68k_read16(CPU.a[2]) * 4);
    CPU.a[2] = 0x64f2;
    unsigned extent = 2 * m68k_read16(CPU.a[2] + index + 2 * axis);
    word(0, sub16(0, extent - (axis ? 223 : 319)));
    cmp16(CPU.d[0], m68k_read16(CPU.a[3] + 2 * axis));
}

static void finish_axis(unsigned axis) {
    word(6, sub16(CPU.d[6], m68k_read16(VIEW + 2 * axis)));
    m68k_write16(CPU.a[3] + 34 + 2 * axis, CPU.d[6]);
    flags_logic16(CPU.d[6]);
}

static void select_cell(bool place) {
    uint32_t absolute = m68k_read32(CPU.a[3]) + m68k_read32(0xffe3ec);
    if (place) absolute += 0x100010;
    word(1, (absolute & 0x7e0) << 1);
    CPU.d[0] = swap(absolute);
    move_word(0, lsr16(CPU.d[0], 5) | (uint16_t)CPU.d[1]);
    m68k_write16(0xffc240, CPU.d[0]);
}

static uint32_t fast_pan(void) {
    uint32_t pc = m68k_cur_block, cursor = CPU.a[3];
    switch (pc) {
    case 0x6314: case 0x6eec:
        start_axis(0);
        return resume(42, cond_ge() ? pc + 36 : pc + 14);
    case 0x6322: case 0x6388: {
        bool y = pc == 0x6388;
        difference(y, y ? Y_MIN : X_MIN);
        excess(y);
        word(0, m68k_read16(cursor + 8 + 2 * y));
        cmp16(CPU.d[0], m68k_read16(cursor + 2 * y));
        if (y) return resume(62, CPU.n ? 0x63a0 : 0x639c);
        return resume(54, CPU.n ? 0x6334 : 0x6332);
    }
    case 0x6332: case 0x636a: case 0x639c: case 0x63da: {
        bool y = pc >= 0x639c;
        m68k_write16(cursor + 2 * y, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(y ? 12 : 8, pc + (y ? 4 : 2));
    }
    case 0x6334: case 0x63a0: case 0x6f0c: case 0x6f5c:
        move_word(6, m68k_read16(pc == 0x6334 || pc == 0x6f0c ? X_MIN : Y_MIN));
        return resume(12, pc + 4);
    case 0x6338: case 0x63a4: case 0x6f10: case 0x6f60: {
        bool y = pc == 0x63a4 || pc == 0x6f60;
        cmp16(CPU.d[6], m68k_read16((y ? Y_MIN : X_MIN) + 2));
        uint32_t done = pc == 0x6338 ? 0x6372 : pc == 0x63a4 ? 0x63e4 :
                        pc == 0x6f10 ? 0x6f2e : 0x6f84;
        return resume(22, cond_lt() ? done : pc + 6);
    }
    case 0x633e: case 0x63aa: {
        bool y = pc == 0x63aa;
        difference(y, (y ? Y_MIN : X_MIN) + 2);
        excess(y);
        cap_outline(y);
        if (y) return resume(148, cond_ge() ? 0x63de : 0x63da);
        return resume(140, cond_ge() ? 0x636c : 0x636a);
    }
    case 0x636c: case 0x63de: case 0x6f28: case 0x6f7e: {
        bool y = pc == 0x63de || pc == 0x6f7e;
        word(6, sub16(m68k_read16((y ? Y_MIN : X_MIN) + 2), 1));
        return resume(20, pc + 6);
    }
    case 0x6372: case 0x6f2e:
        finish_axis(0);
        start_axis(1);
        return resume(66, cond_ge() ? pc + 50 : pc + 22);
    case 0x63e4:
        finish_axis(1);
        select_cell(true);
        return resume(148, 0x66f4);
    case 0x6efa:
        difference(0, X_MIN);
        return resume(16, 0x6f00);
    case 0x6f00:
        excess(0);
        cmp16(m68k_read16(cursor), 24);
        return resume(34, CPU.n ? 0x6f08 : 0x6f0c);
    case 0x6f44:
        difference(1, Y_MIN);
        excess(1);
        cmp16(m68k_read16(cursor + 2), 24);
        return resume(58, CPU.n ? 0x6f56 : 0x6f5c);
    case 0x6f16: case 0x6f66: {
        bool y = pc == 0x6f66;
        difference(y, (y ? Y_MIN : X_MIN) + 2);
        excess(y);
        cmp16(m68k_read16(cursor + 2 * y), y ? 200 : 296);
        if (y) return resume(58, cond_lt() ? 0x6f7e : 0x6f78);
        return resume(50, cond_lt() ? 0x6f28 : 0x6f24);
    }
    case 0x6f08: case 0x6f24: case 0x6f56: case 0x6f78: {
        bool y = pc >= 0x6f56;
        uint16_t bound = pc == 0x6f78 ? 200 : pc == 0x6f24 ? 296 : 24;
        m68k_write16(cursor + 2 * y, bound);
        flags_logic16(bound);
        return resume(y ? 16 : 12, pc + (y ? 6 : 4));
    }
    case 0x6f84:
        finish_axis(1);
        return resume(34, 0x71f2);
    default: abort();
    }
}
/* Add the low word to the per-axis fraction first. ADDX consumes
 * its carry while adding the signed integer part to the pixel. */
static void move_cursor(unsigned axis) {
    uint32_t p = CPU.a[3] + 2 * axis;
    uint32_t acc = FRACTION + 2 * axis;
    unsigned r = 2 + axis;
    word(r, add16(CPU.d[r], m68k_read16(acc)));
    m68k_write16(acc, CPU.d[r]);
    CPU.d[r] = swap(CPU.d[r]);
    uint16_t old = m68k_read16(p);
    word(r, addx16(CPU.d[r], old));
    word(6 + axis, sub16(CPU.d[r], old));
    cmp16(CPU.d[r], m68k_read16(p + 8));
}

static uint32_t ordinary(void) {
    uint32_t pc = m68k_cur_block, cursor = CPU.a[3];
    switch (pc) {
    case 0x6410: case 0x6f90:
        move_cursor(0);
        return resume(82, cond_ge() ? pc + 36 : pc + 28);
    case 0x6434: case 0x6fc2:
        move_cursor(1);
        return resume(90, cond_ge() ? pc + 40 : pc + 32);
    case 0x6fb4: case 0x6fea: {
        unsigned y = pc == 0x6fea;
        cmp16(CPU.d[2 + y], m68k_read16(cursor + 12 + 2 * y));
        return resume(22, cond_lt() ? pc + 14 : pc + 6);
    }
    case 0x642c: case 0x6454: case 0x6fac: case 0x6fba: case 0x6fe2: case 0x6ff0: {
        bool y = pc == 0x6454 || pc >= 0x6fe2;
        bool upper = pc == 0x6fba || pc == 0x6ff0;
        word(2 + y, m68k_read16(cursor + (upper ? 12 : 8) + 2 * y));
        m68k_write16(cursor + 34 + 2 * y, CPU.d[6 + y]);
        flags_logic16(CPU.d[6 + y]);
        return resume(24, pc + 8);
    }
    case 0x645c: case 0x6ff8:
        m68k_write16(cursor, CPU.d[2]);
        m68k_write16(cursor + 2, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(20, pc + 6);
    default: abort();
    }
}

static uint32_t buttons(void) {
    uint32_t pc = m68k_cur_block;
    bool place = pc < 0x6d0c;
    uint32_t next = place ? 0x64d2 : 0x7066;
    switch (pc) {
    case 0x6462: case 0x6ffe:
        select_cell(place);
        if (place) {
            CPU.d[5] = swap(CPU.d[5]);
            flags_logic32(CPU.d[5]);
        }
        CPU.z = !(CPU.d[5] & 128);
        if (place) return resume(136, CPU.z ? 0x649a : 0x648a);
        return resume(108, CPU.z ? 0x702e : 0x701e);
    case 0x649a: case 0x702e:
        CPU.z = !(CPU.d[5] & 64);
        return resume(18, CPU.z ? pc + 22 : pc + 6);
    case 0x64b0: case 0x7044:
        CPU.z = !(CPU.d[5] & 16);
        return resume(18, CPU.z ? pc + 22 : pc + 6);
    case 0x64c6: case 0x705a:
        CPU.z = !(CPU.d[5] & 32);
        return resume(18, CPU.z ? next : pc + 6);
    case 0x648a: case 0x701e: case 0x64a0: case 0x7034: case 0x64b6: case 0x704a:
        m68k_write8(CPU.a[3] + 24, pc == 0x648a || pc == 0x701e ? 'S' :
                                    pc == 0x64a0 || pc == 0x7034 ? 'A' : 'B');
        m68k_write16(0xffc02c, 1);
        flags_logic16(1);
        return resume(46, next);
    case 0x64cc: case 0x7060:
        m68k_write8(CPU.a[3] + 24, 'C');
        flags_logic8('C');
        return resume(16, next);
    case 0x7066:
        CPU.a[0] = CURSOR;
        return resume(20, 0x706c);
    default: abort();
    }
}

static uint32_t end_frame(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x66f4: case 0x71e0: case 0x71f2:
        word(0, m68k_read16(DELTA));
        move_word(1, m68k_read16(DELTA + 2));
        return call(50, 0x79ca, pc + 16);
    case 0x71f0: return resume(10, 0x7202);
    case 0x6704: case 0x7202:
        if (pc == 0x7202) {
            result(0);
            m68k_write32(DELTA, 0);
        }
        CPU.a[0] = sx16(m68k_read16(0xfff3ac));
        return pc == 0x6704 ? call(36, 0x1088, 0x670c) : call(64, 0x1088, 0x7212);
    case 0x670c: case 0x7212: return call(18, 0x5518, pc + 4);
    case 0x6710: case 0x7216: return return_to_caller(16);
    default: abort();
    }
}

native_fn frame_input_lookup(uint32_t pc) {
    bool place = pc >= 0x608e && pc <= 0x6710;
    if (!place && (pc < 0x6d0c || pc > 0x7216)) return NULL;
    if (pc < (place ? 0x617a : 0x6e02)) {
        native_fn dma = dma_lookup(pc);
        return dma ? dma : start_frame;
    }
    if (pc < (place ? 0x61f0 : 0x6e78)) return accelerate;
    if (pc < (place ? 0x6230 : 0x6eb8)) return branch;
    if (place && pc < 0x6302) return align_outline;
    if (pc < (place ? 0x6314 : 0x6eec)) return choose_motion;
    if (pc < (place ? 0x6410 : 0x6f90)) return fast_pan;
    if (pc < (place ? 0x6462 : 0x6ffe)) return ordinary;
    if (pc < (place ? 0x64d2 : 0x706c)) return buttons;
    if (pc < (place ? 0x66f4 : 0x71e0)) return cursor_pan_lookup(pc);
    return end_frame;
}
