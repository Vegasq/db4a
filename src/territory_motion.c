/* Pieces leaving the territory map are replaced by pairs of sprites.
 * Each of the four slots owns its patterns. Piece 7 always uses slot 2. */
#include "unit_internal.h"

enum {
    OBJECTS = 0xffa500, MASK = 0xfff3b2, SELECTED = 0xfff3ba, PIECES = 0x962d4,
    SHADOWS = 0x96150, ART = 0x986de, SHADOW_ART = 0x9631c, HOUSE_ID = 0xffc274
};

static void layer(uint32_t obj, uint32_t table, unsigned offset, unsigned pointer) {
    CPU.a[1] = table;
    CPU.a[2] = m68k_read32(table + sx16(CPU.d[0]));
    m68k_write32(obj + pointer, CPU.a[2]);
    for (unsigned i = 0; i < 2; ++i) {
        m68k_write16(obj + offset + 8*i, m68k_read16(CPU.a[2]));
        CPU.a[2] += 2;
        m68k_write16(obj + offset + 8*i + 2, 0);
    }
}

static uint32_t allocate_pair(void) {
    uint32_t obj = CPU.a[0];
    switch (m68k_cur_block) {
    case 0x244c8:
        save_regs(1, 7, 1, 6);
        move_word(7, 3);
        CPU.a[0] = OBJECTS;
        CPU.a[2] = 0x244c0;
        return resume(160, 0x244da);
    case 0x244da:
        cmp16(CPU.d[0], 7);
        return resume(22, CPU.z ? 0x244e0 : 0x244f2);
    case 0x244e0:
        CPU.a[0] += 72;
        CPU.a[2] += 4;
        CPU.z = !(m68k_read8(CPU.a[0] + 24) & 2);
        return resume(58, CPU.z ? 0x2450e : 0x244f0);
    case 0x244f0: return resume(10, 0x24506);
    case 0x244f2:
        CPU.z = !(m68k_read8(obj + 24) & 2);
        return resume(26, CPU.z ? 0x2450e : 0x244fa);
    case 0x244fa:
        CPU.a[0] += 36;
        CPU.a[2] += 2;
        return resume(42, dbra_word(7) ? 0x244da : 0x24506);
    case 0x24506:
        restore_regs(1, 7, 1, 6);
        byte(0, 255);
        return return_to_caller(140);
    case 0x2450e: {
        uint16_t id = (uint16_t)CPU.d[0];
        uint16_t owner = m68k_read16(CPU.a[3] + sx16(id*2));
        CPU.a[3] = 0x95ce8;
        word(2, m68k_read16(CPU.a[3] + sx16(owner*2)));
        word(0, id*4);
        m68k_write16(obj + 26, m68k_read16(CPU.a[2]));
        m68k_write16(obj + 26, m68k_read16(obj + 26) + CPU.d[2]);
        CPU.d[5] = m68k_read32(0x9d114 + sx16(CPU.d[0]));
        CPU.d[6] = m68k_read32(0x9d13c + sx16(CPU.d[0]));
        layer(obj, PIECES, 0, 28);
        layer(obj, SHADOWS, 4, 32);
        m68k_write32(obj + 16, 0x4000);
        m68k_write32(obj + 20, 0);
        m68k_write8(obj + 24, (m68k_read8(obj + 24) | 3) & ~4);
        CPU.a[5] = obj;
        CPU.d[1] = (uint32_t)lsl16(m68k_read16(obj + 26), 5) << 16 | 0x2b0;
        CPU.d[0] = 2;
        flags_logic16(CPU.d[1]);
        CPU.a[0] = SHADOW_ART + sx16(CPU.d[5]);
        return call(594, 0x38e, 0x245b4);
    }
    case 0x245b4: {
        uint16_t pattern = m68k_read16(CPU.a[5] + 26);
        CPU.d[1] = (uint32_t)lsl16(pattern + 43, 5) << 16 | 0x510;
        CPU.d[0] = 2;
        word(3, pattern & 0x1fff);
        cmp16(CPU.d[3], 0x541);
        return resume(104, CPU.z ? 0x245d4 : 0x245d8);
    }
    case 0x245d4:
        word(1, add16(CPU.d[1], 0xf0));
        return resume(12, 0x245d8);
    case 0x245d8:
        CPU.a[0] = ART + sx16(CPU.d[6]);
        return call(52, 0x38e, 0x245e4);
    case 0x245e4:
        CPU.a[0] = CPU.a[5];
        restore_regs(1, 7, 1, 6);
        result(0);
        return return_to_caller(144);
    default: abort();
    }
}

static void read_owners(void) {
    uint16_t slot = m68k_read16(HOUSE_ID) * 2;
    CPU.a[3] = m68k_read32(0x95f64 + sx16(add16(slot, slot)));
    CPU.d[0] = m68k_read16(CPU.a[6] + 4) * 20u;
    CPU.a[3] += sx16(CPU.d[0]);
}

static uint32_t redraw(void) {
    switch (m68k_cur_block) {
    case 0x2494e:
        save_regs(0, 7, 0, 6);
        CPU.a[0] = 0xff0000;
        word(7, 0x39b);
        for (int i = 0; i <= 6; ++i) CPU.d[i] = 0;
        CPU.a[2] = 0;
        flags_logic32(0);
        return resume(196, 0x2496c);
    case 0x2496c:
        for (int i = 0; i < 7; ++i) m68k_write32(CPU.a[0] + 4*i, CPU.d[i]);
        m68k_write32(CPU.a[0] + 28, CPU.a[2]);
        CPU.a[0] += 32;
        return resume(102, dbra_word(7) ? 0x2496c : 0x24978);
    case 0x24978: case 0x25f24:
        CPU.a[0] = 0xff0000;
        CPU.a[1] = SHADOWS;
        CPU.a[3] = 0x95cf8;
        CPU.a[2] = SHADOW_ART;
        move_word(6, m68k_read16(MASK));
        return call(110, 0x23f5c, m68k_cur_block + 32);
    case 0x24998: case 0x25f44:
        read_owners();
        CPU.a[0] = 0xff0000;
        CPU.a[1] = PIECES;
        word(4, 1);
        CPU.a[2] = ART;
        move_word(6, m68k_read16(MASK));
        return call(254, 0x23f5c, m68k_cur_block + 60);
    case 0x249d4:
        CPU.d[0] = 2;
        CPU.d[1] = 0x2039c0;
        flags_logic16(0x39c0);
        CPU.a[0] = 0xff0000;
        return call(72, 0x38e, 0x249ea);
    case 0x249ea:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

static uint32_t drop_pieces(void) {
    switch (m68k_cur_block) {
    case 0x249f0:
        move_word(0, 100);
        return resume(8, 0x249f4);
    case 0x249f4: return call(24, 0xfd4, 0x249f8);
    case 0x249f8: return resume(10, dbra_word(0) ? 0x249f4 : 0x249fc);
    case 0x249fc:
        read_owners();
        word(1, m68k_read16(SELECTED));
        move_word(7, 9);
        return resume(176, 0x24a22);
    case 0x24a22:
        word(0, CPU.d[7]);
        cmp16(CPU.d[7], 7);
        return resume(26, CPU.z ? 0x24a2a : 0x24a36);
    case 0x24a2a:
        move_word(6, 20);
        return resume(8, 0x24a2e);
    case 0x24a2e: return call(24, 0xfd4, 0x24a32);
    case 0x24a32: return resume(10, dbra_word(6) ? 0x24a2e : 0x24a36);
    case 0x24a36:
        cmp16(CPU.d[1], CPU.d[7]);
        return resume(14, CPU.z ? 0x24a6c : 0x24a3c);
    case 0x24a3c: return call(18, 0x244c8, 0x24a40);
    case 0x24a40:
        flags_logic8(CPU.d[0]);
        return resume(14, CPU.z ? 0x24a44 : 0x24a22);
    case 0x24a44: return call(24, 0xfe4, 0x24a48);
    case 0x24a48:
        m68k_write8(CPU.a[0] + 24, m68k_read8(CPU.a[0] + 24) | 4);
        word(0, m68k_read16(MASK));
        word(6, sub16(9, CPU.d[7]));
        CPU.d[0] &= ~(1u << (CPU.d[6] & 31));
        m68k_write16(MASK, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return call(84, 0x2494e, 0x24a62);
    case 0x24a62: return call(24, 0xfe4, 0x24a66);
    case 0x24a66: {
        uint32_t state = CPU.a[0] + 24;
        CPU.z = !(m68k_read8(state) & 1);
        m68k_write8(state, m68k_read8(state) & ~1);
        return resume(22, 0x24a6c);
    }
    case 0x24a6c: return resume(10, dbra_word(7) ? 0x24a22 : 0x24a70);
    case 0x24a70: return return_to_caller(16);
    default: abort();
    }
}

/* Render into alternating halves while the previous frame is queued.
 * The name-table writes share their loops with the initial upload. */
static uint32_t zoom_in(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2568a: case 0x257e6: return return_to_caller(16);
    case 0x256aa: case 0x256ee: case 0x25772:
        if (pc == 0x256aa) {
            m68k_write16(0xffb3b2, 1);
            CPU.d[0] = m68k_read16(SELECTED)*252u;
            CPU.a[4] = 0x24b8a + sx16(CPU.d[0]);
        }
        CPU.a[1] = pc == 0x256ee ? 0xff0000 : 0xff39c0;
        CPU.d[2] = m68k_read32(CPU.a[4] + 4);
        word(4, m68k_read16(CPU.a[4] + 8));
        move_word(3, m68k_read16(CPU.a[4] + 10));
        CPU.a[4] += 12;
        if (pc == 0x256aa) return call(212, 0x24aee, 0x256d2);
        return call(82, 0x24aee, pc + 18);
    case 0x256d2:
        move_word(7, 7);
        return resume(8, 0x256d6);
    case 0x256d6: case 0x2575c:
        if (pc == 0x256d6) push_word(CPU.d[7]);
        CPU.d[0] = 2;
        CPU.d[1] = pc == 0x256d6 ? 0x39e01ce0 : 0x201ce0;
        flags_logic16(0x1ce0);
        CPU.a[0] = pc == 0x256d6 ? 0xff39c0 : 0xff0000;
        return pc == 0x256d6 ? call(82, 0x38e, 0x256ee) : call(72, 0x38e, 0x25772);
    case 0x25700: case 0x25784: return call(24, 0xfe4, pc + 4);
    case 0x25704: case 0x25788:
        for (unsigned off = 0; off < 4; off += 2) {
            word(1, sub16(m68k_read16(0xfff3be + off), m68k_read16(CPU.a[4] - 12 + off)));
            m68k_write16(0xfff3be + off, CPU.d[1]);
            flags_logic16(CPU.d[1]);
        }
        return call(96, 0xfd4, pc + 28);
    case 0x25720: case 0x257a4:
        word(5, 0xe48c);
        word(4, pc == 0x25720 ? 0x81cf : 0x8001);
        move_word(7, 13);
        return resume(24, pc + 12);
    case 0x25758: case 0x257dc: return call(18, 0x2568a, pc + 4);
    case 0x257e0:
        move_word(7, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        return resume(18, dbra_word(7) ? 0x256d6 : 0x257e6);
    default: abort();
    }
}

native_fn territory_motion_lookup(uint32_t pc) {
    if (pc >= 0x244c8 && pc <= 0x245e4) return allocate_pair;
    if ((pc >= 0x2494e && pc <= 0x249ea) || pc == 0x25f24 || pc == 0x25f44)
        return redraw;
    if (pc >= 0x249f0 && pc <= 0x24a70) return drop_pieces;
    if (pc >= 0x2568a && pc <= 0x257e6) {
        native_fn upload = territory_draw_lookup(pc);
        return upload ? upload : zoom_in;
    }
    return NULL;
}
