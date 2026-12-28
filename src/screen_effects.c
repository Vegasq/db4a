/* Alternative VBlank routines at $24724 and $24812. A separate table
 * holds four moving objects and the 80 sprite entries for this screen. */
#include "unit_internal.h"

enum {
    OBJECTS = 0xffa500, TABLE = 0xffa62c, TIMER = 0xffb3b0,
    COLOR = 0xffb3b2, FREEZE = 0xffb3b4, PALETTE = 0xffb3b6,
    CONTROL = 0xc00004, DATA = 0xc00000
};

static uint32_t countdown(unsigned cycles, uint32_t loop, uint32_t next) {
    word(7, CPU.d[7] - 1);
    return resume(cycles, (uint16_t)CPU.d[7] == 0xffff ? next : loop);
}

static void append_piece(void) {
    word(3, m68k_read16(CPU.a[2]));
    CPU.a[2] += 2;
    uint32_t out = CPU.a[1];
    m68k_write16(out, CPU.d[1]);
    m68k_write8(out + 2, CPU.d[3]);
    m68k_write8(out + 3, CPU.d[4]);
    m68k_write16(out + 4, CPU.d[2]);
    m68k_write16(out + 6, CPU.d[0]);
    CPU.a[1] += 8;
    flags_logic16(CPU.d[0]);
}

static uint32_t screen_objects(void) {
    uint32_t pc = m68k_cur_block, obj = CPU.a[0];
    switch (pc) {
    case 0x245ee: {
        uint32_t point = add32(m68k_read32(0xfff3b6), 0x800080);
        CPU.d[0] = (point >> 16) | (point << 16);
        m68k_write16(TABLE, point);
        m68k_write16(TABLE + 6, CPU.d[0]);
        m68k_write16(TABLE + 2, 0xa01);
        m68k_write16(TABLE + 4, 0xc700);
        CPU.a[1] = TABLE + 8;
        word(4, 2);
        move_word(7, 3);
        CPU.a[0] = OBJECTS + 108;
        CPU.a[3] = 0x962fc;
        return resume(188, 0x2462a);
    }
    case 0x2462a: case 0x24634:
        CPU.z = !(m68k_read8(obj + 24) & (pc == 0x2462a ? 2 : 4));
        return resume(26, CPU.z ? 0x246d0 : pc + 10);
    case 0x2463e: case 0x24688: {
        bool upper = pc == 0x2463e;
        CPU.a[2] = m68k_read32(obj + (upper ? 32 : 28)) + 4;
        uint16_t pattern = m68k_read16(obj + 26);
        word(2, upper ? pattern & 0x1fff : pattern + 43);
        word(0, m68k_read16(obj + (upper ? 4 : 0)) + 128);
        word(1, add16(m68k_read16(obj + (upper ? 12 : 8)), 128));
        append_piece();
        return upper ? resume(152, 0x24668) : resume(148, 0x246b0);
    }
    case 0x24668: case 0x246b0:
        word(4, CPU.d[4] + 1);
        word(3, CPU.d[3] * 2);
        word(2, add16(CPU.d[2], m68k_read16(CPU.a[3] + sx16(CPU.d[3]))));
        flags_logic32(m68k_read32(CPU.a[2]));
        if (pc == 0x24668) return resume(48, CPU.z ? 0x24688 : 0x24676);
        return resume(48, CPU.z ? 0x246d0 : 0x246be);
    case 0x24676: case 0x246be:
        word(0, CPU.d[0] + m68k_read16(CPU.a[2]));
        word(1, add16(CPU.d[1], m68k_read16(CPU.a[2] + 2)));
        CPU.a[2] += 4;
        append_piece();
        return resume(74, pc - 14);
    case 0x246d0:
        CPU.a[0] -= 36;
        return countdown(26, 0x2462a, 0x246d8);
    case 0x246d8:
        m68k_write32(CPU.a[1], 0);
        m68k_write32(CPU.a[1] + 4, 0);
        flags_logic32(0);
        return return_to_caller(48);
    case 0x246e0:
        move_word(7, 3);
        CPU.a[0] = OBJECTS;
        return resume(28, 0x246ea);
    case 0x246ea:
        CPU.z = !(m68k_read8(obj + 24) & 2);
        return resume(26, CPU.z ? 0x2471a : 0x246f2);
    case 0x246f2:
        CPU.z = !(m68k_read8(obj + 24) & 1);
        return resume(26, CPU.z ? 0x246fa : 0x2471a);
    case 0x246fa:
        CPU.d[0] = m68k_read32(obj + 16) + m68k_read32(obj + 20);
        m68k_write32(obj + 20, CPU.d[0]);
        m68k_write32(obj + 8, m68k_read32(obj + 8) + CPU.d[0]);
        m68k_write32(obj + 12, add32(m68k_read32(obj + 12), CPU.d[0]));
        cmp16(m68k_read16(obj + 8), 224);
        return resume(122, cond_lt() ? 0x2471a : 0x24716);
    case 0x24716:
        m68k_write8(obj + 24, 0);
        flags_logic8(0);
        return resume(12, 0x2471a);
    case 0x2471a:
        CPU.a[0] += 36;
        return countdown(26, 0x246ea, 0x24722);
    case 0x24722: return return_to_caller(16);
    default: abort();
    }
}

static void cycle_color(void) {
    uint16_t index = add16(m68k_read16(COLOR), 2);
    m68k_write16(COLOR, index);
    index &= 6;
    m68k_write16(COLOR, index);
    flags_logic16(index);
}

static uint32_t upload(bool fade) {
    CPU.cycles += 292;
    m68k_write16(CONTROL, 0x8174);
    m68k_write16(CONTROL, 0x8f02);
    m68k_write16(CONTROL, 0x9340);
    m68k_write16(CONTROL, fade ? 0x9400 : 0x9401);
    CPU.d[0] = (fade ? PALETTE : TABLE) >> 1;
    for (unsigned i = 0; i < 3; ++i) {
        if (i) CPU.d[0] >>= 8;
        word(1, (0x9500 + i*256) | (uint8_t)CPU.d[0]);
        m68k_write16(CONTROL, CPU.d[1]);
    }
    uint16_t lo = fade ? 0x80 : 0x83, hi = fade ? 0xc000 : 0x4000;
    push_word(lo);
    push_word(hi);
    m68k_write16(CONTROL, hi);
    m68k_write16(CONTROL, lo);
    CPU.a[7] += 4;
    CPU.x = 0;
    flags_logic16(lo);
    return fade ? 0x24900 : 0x247e8;
}
static uint32_t screen_frame(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x24724:
        m68k_write16(TIMER, sub16(m68k_read16(TIMER), 1));
        return resume(30, CPU.n ? 0x2472c : 0x24780);
    case 0x2472c:
        CPU.cycles += 84;
        m68k_write16(TIMER, 7);
        m68k_write16(CONTROL, 0x8f02);
        word(0, 0x50);
        CPU.d[1] = 0xc0000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x2474a);
    case 0x2474a:
        move_word(7, 3);
        return resume(8, 0x2474e);
    case 0x2474e:
        CPU.cycles += 114;
        CPU.a[0] = 0xa2dc6 + sx16(m68k_read16(COLOR));
        m68k_write16(DATA, m68k_read16(CPU.a[0]));
        cycle_color();
        return countdown(0, 0x2474e, 0x24772);
    case 0x24772:
        cycle_color();
        return resume(44, 0x24780);
    case 0x24780: return call(24, 0x14b0, 0x24784);
    case 0x24784: case 0x2489c: return upload(pc == 0x2489c);
    case 0x247e8: case 0x24900:
        CPU.cycles += 34;
        move_word(0, m68k_read16(CONTROL));
        CPU.z = !(CPU.d[0] & 2);
        return CPU.z ? pc + 12 : pc;
    case 0x247f4:
        CPU.cycles += 44;
        m68k_write16(CONTROL, 0x8164);
        flags_logic16(0x8164);
        return call(0, 0x14ee, 0x24800);
    case 0x24800:
        flags_logic16(m68k_read16(FREEZE));
        return resume(26, CPU.z ? 0x24808 : 0x24810);
    case 0x24808: return call(18, 0x246e0, 0x2480c);
    case 0x2480c: return call(18, 0x245ee, 0x24810);
    case 0x24810: case 0x24914: return return_to_caller(16);

    /* Every fifth frame, lower each nonzero channel by one step. */
    case 0x24812:
        CPU.cycles += 76;
        word(3, m68k_read16(0xfff3c0));
        m68k_write16(CONTROL, 0x8f02);
        CPU.d[0] = 0;
        CPU.d[1] = 0x40000010;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x2482a);
    case 0x2482a:
        CPU.cycles += 96;
        m68k_write16(DATA, CPU.d[3]);
        word(2, m68k_read16(0xfff3be));
        m68k_write16(CONTROL, 0x8f02);
        CPU.d[0] = 0xa800;
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x2484c);
    case 0x2484c:
        CPU.cycles += 46;
        m68k_write16(DATA, CPU.d[2]);
        m68k_write16(TIMER, sub16(m68k_read16(TIMER), 1));
        return CPU.z ? 0x2485c : 0x24914;
    case 0x2485c:
        m68k_write16(TIMER, 5);
        CPU.a[0] = PALETTE;
        move_word(7, 63);
        return resume(48, 0x2486e);
    case 0x2486e:
        word(0, m68k_read16(CPU.a[0]));
        move_word(1, CPU.d[0] & 0xe00);
        return resume(34, CPU.z ? 0x2487c : 0x24878);
    case 0x24878:
        word(1, sub16(CPU.d[1], 512));
        return resume(12, 0x2487c);
    case 0x2487c: case 0x2488a:
        move_word(2, CPU.d[0] & (pc == 0x2487c ? 0xe0 : 14));
        if (pc == 0x2487c) return resume(26, CPU.z ? 0x2488a : 0x24884);
        return resume(26, CPU.z ? 0x24896 : 0x24892);
    case 0x24884: case 0x24892:
        word(2, CPU.d[2] - (pc == 0x24884 ? 32 : 2));
        word(1, add16(CPU.d[1], CPU.d[2]));
        return pc == 0x24884 ? resume(16, 0x2488a) : resume(12, 0x24896);
    case 0x24896:
        m68k_write16(CPU.a[0], CPU.d[1]);
        CPU.a[0] += 2;
        flags_logic16(CPU.d[1]);
        return countdown(18, 0x2486e, 0x2489c);
    case 0x2490c:
        CPU.cycles += 20;
        m68k_write16(CONTROL, 0x8164);
        flags_logic16(0x8164);
        return 0x24914;
    default: abort();
    }
}

native_fn screen_effects_lookup(uint32_t pc) {
    if (pc >= 0x245ee && pc <= 0x24722) return screen_objects;
    if (pc >= 0x24724 && pc <= 0x24914) return screen_frame;
    return NULL;
}
