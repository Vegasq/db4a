/* $001088. Walk the list passed in A0, filter each piece and emit the
 * hardware sprite attribute table into RAM. The DMA is a later operation.
 * A2 is the node, A3 the output cursor, A4 the piece, A5 the band counts.
 * D4/D5 hold the biased screen position and D7 the next link number. */
#include "unit_internal.h"

enum {
    BANDS = 0xfffff700, TABLE = 0xffffe428, CAM_X = 0xffe3be, CAM_Y = 0xffe3c0,
    BIAS = 128, MAX_SPRITES = 80, EMIT = 0x123c, SKIP = 0x1284
};

static uint32_t start_table(void) {
    switch (m68k_cur_block) {
    case 0x1088:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 2; --i) save(CPU.d[i]);
        m68k_write8(0xfff3ae, 255);
        CPU.a[5] = BANDS;
        move_word(7, 7);
        return resume(124, 0x1098);
    case 0x1098: {
        uint32_t slot = CPU.a[5] + sx16(CPU.d[7]);
        m68k_write8(slot, 0);
        m68k_write8(slot + 16, 0);
        flags_logic8(0);
        word(7, CPU.d[7] - 1);
        return resume(38, (uint16_t)CPU.d[7] == 0xffff ? 0x10a4 : 0x1098);
    }
    case 0x10a4:
        CPU.a[2] = sx16(CPU.a[0]);
        CPU.a[3] = TABLE;
        m68k_write32(TABLE, 0);
        m68k_write32(TABLE + 4, 0);
        CPU.d[7] = 1;
        flags_logic32(1);
        return resume(60, 0x10b2);
    case 0x10b2:
        move_word(0, CPU.a[2]);
        return resume(14, CPU.z ? 0x1294 : 0x10b8);
    default: abort();
    }
}

/* The two halves of a blink cycle reload the same interval. D6 is
 * zero on a visible frame. Bit 3 enables toggling the phase bit. */
static uint32_t blink(void) {
    uint32_t pc = m68k_cur_block, node = CPU.a[2];
    switch (pc) {
    case 0x10b8:
        CPU.d[6] = m68k_read8(node + 7) & 128;
        flags_logic16(CPU.d[6]);
        return resume(42, CPU.z ? 0x10c4 : 0x111e);
    case 0x10c4: case 0x10ce: {
        bool phase = pc == 0x10ce;
        move_word(6, m68k_read8(node + 7) & (phase ? 16 : 32));
        if (phase) return resume(34, CPU.z ? 0x10d8 : 0x10fc);
        return resume(34, CPU.z ? 0x111e : 0x10ce);
    }
    case 0x10d8: case 0x10fc:
        flags_logic8(m68k_read8(node + 4));
        return resume(22, CPU.z ? pc + 12 : pc + 6);
    case 0x10de: case 0x1102:
        m68k_write8(node + 4, sub8(m68k_read8(node + 4), 1));
        return resume(26, 0x111e);
    case 0x10e4: case 0x1108:
        m68k_write8(node + 4, m68k_read8(node + 5));
        CPU.d[6] = pc == 0x10e4 ? 7 : 0;
        flags_logic32(CPU.d[6]);
        CPU.z = !(m68k_read8(node + 7) & 8);
        return resume(54, CPU.z ? 0x111e : pc + 16);
    case 0x10f4: case 0x1118: {
        uint8_t flags = m68k_read8(node + 7);
        CPU.z = !(flags & 16);
        m68k_write8(node + 7, pc == 0x10f4 ? flags | 16 : flags & ~16);
        return resume(pc == 0x10f4 ? 30 : 22, 0x111e);
    }
    case 0x111e:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x1124 : 0x128c);
    default: abort();
    }
}

/* Screen positions are X,Y in pixels. World positions store Y,X in
 * 8.8 tiles, so dividing by eight gives pixels before camera subtraction. */
static uint32_t screen_coordinates(void) {
    switch (m68k_cur_block) {
    case 0x1124:
        CPU.a[0] = m68k_read32(CPU.a[2]);
        word(4, m68k_read16(CPU.a[0]));
        CPU.a[0] += 2;
        move_word(5, m68k_read16(CPU.a[0]));
        CPU.z = !(m68k_read8(CPU.a[2] + 7) & 64);
        return resume(54, CPU.z ? 0x1132 : 0x1184);
    case 0x1132: {
        uint32_t y = CPU.d[4];
        CPU.d[4] = CPU.d[5];
        CPU.d[5] = y;
        word(4, ((uint16_t)CPU.d[4] >> 3) - m68k_read16(CAM_X));
        word(5, sub16((uint16_t)y >> 3, m68k_read16(CAM_Y)));
        CPU.z = !(m68k_read8(CPU.a[2] + 7) & 4);
        return resume(84, CPU.z ? 0x1184 : 0x1148);
    }
    case 0x1148:
        CPU.d[0] = (m68k_read8(CPU.a[0] - 12 + 0x72) & 7)*4;
        CPU.a[0] = 0x1164 + CPU.d[0];
        word(4, CPU.d[4] + m68k_read16(CPU.a[0]));
        CPU.a[0] += 2;
        word(5, add16(CPU.d[5], m68k_read16(CPU.a[0])));
        return resume(116, 0x1184);
    case 0x1184:
        word(4, CPU.d[4] + BIAS);
        word(5, add16(CPU.d[5], BIAS));
        CPU.a[4] = m68k_read32(CPU.a[2] + 8);
        move_word(6, m68k_read16(CPU.a[4]));
        CPU.a[4] += 2;
        return resume(48, 0x1192);
    default: abort();
    }
}

static uint32_t clip_piece(void) {
    uint32_t piece = CPU.a[4];
    switch (m68k_cur_block) {
    case 0x1192:
        word(3, CPU.d[5] + m68k_read16(piece + 4));
        word(1, m68k_read16(piece + 2));
        word(2, add16(CPU.d[4], m68k_read16(piece + 10)));
        word(0, m68k_read16(piece));
        cmp16(CPU.d[2], BIAS + 319);
        return resume(74, cond_gt() ? SKIP : 0x11ac);
    case 0x11ac:
        cmp16(CPU.d[3], BIAS + 223);
        return resume(22, cond_gt() ? SKIP : 0x11b4);
    case 0x11b4:
        word(0, add16(CPU.d[0], CPU.d[2]));
        cmp16(CPU.d[0], BIAS);
        return resume(26, cond_lt() ? SKIP : 0x11be);
    case 0x11be:
        word(1, add16(CPU.d[1], CPU.d[3]));
        cmp16(CPU.d[1], BIAS);
        return resume(26, cond_lt() ? SKIP : 0x11c8);
    case 0x11c8:
        word(1, sub16(CPU.d[3], BIAS));
        cmp16(CPU.d[1], (uint16_t)-31);
        return resume(38, cond_lt() ? EMIT : 0x11d4);
    case 0x11d4:
        word(1, asr16(CPU.d[1], 5));
        cmp16(CPU.d[1], 7);
        return resume(36, cond_ge() ? EMIT : 0x11dc);
    default: abort();
    }
}

/* There are eight bands numbered -1 through 6. An overfull band
 * alternates suppression on successive frames. The comparisons use
 * signed bytes, including when doubling a previous excess wraps. */
static uint32_t band_budget(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t count = CPU.a[5] + 1 + sx16(CPU.d[1]);
    switch (pc) {
    case 0x11dc:
        m68k_write8(count, m68k_read8(count) + 1);
        word(0, m68k_read16(CPU.a[4]) >> 3);
        m68k_write8(count + 16, add8(m68k_read8(count + 16), CPU.d[0]));
        CPU.z = !(m68k_read8(CPU.a[2] + 7) & 2);
        return resume(80, CPU.z ? EMIT : 0x11f0);
    case 0x11f0:
        flags_logic8(m68k_read8(count + 8));
        return resume(24, CPU.z ? EMIT : 0x11f6);
    case 0x11f6:
        return resume(10, CPU.n ? 0x1210 : 0x11f8);
    case 0x11f8: case 0x1204: case 0x1210: case 0x121a: {
        bool width = pc == 0x1204 || pc == 0x121a;
        bool alternate = pc >= 0x1210;
        byte(0, m68k_read8(count + (width ? 16 : 0)));
        cmp8(CPU.d[0], m68k_read8(count + (width ? 24 : 32)));
        uint32_t next = pc + (pc == 0x11f8 ? 12 : 10);
        return resume(38, cond_le() ? (alternate ? EMIT : SKIP) : next);
    }
    case 0x120e:
        return resume(10, EMIT);
    case 0x1224: case 0x1230: {
        bool width = pc == 0x1230;
        uint8_t excess = m68k_read8(count + (width ? 24 : 32));
        byte(0, add8(excess, excess));
        cmp8(CPU.d[0], m68k_read8(count + (width ? 16 : 0)));
        return resume(42, cond_ge() ? SKIP : pc + 12);
    }
    default: abort();
    }
}

/* A nonzero palette on the piece overrides the object's. Write the
 * link before checking for the last slot, then terminate it in finish. */
static uint32_t emit_piece(void) {
    uint32_t out = CPU.a[3], piece = CPU.a[4];
    switch (m68k_cur_block) {
    case EMIT:
        m68k_write16(out, CPU.d[3]);
        m68k_write16(out + 2, m68k_read16(piece + 6));
        m68k_write16(out + 2, add16(m68k_read16(out + 2), CPU.d[7]));
        word(0, m68k_read16(piece + 8) & 0x9fff);
        word(1, m68k_read16(CPU.a[2] + 6) & 0xf800);
        m68k_write16(out + 4, CPU.d[0] ^ CPU.d[1]);
        move_word(0, m68k_read16(piece + 8) & 0x6000);
        return resume(138, CPU.z ? 0x1272 : 0x1268);
    case 0x1268:
        m68k_write16(out + 4, m68k_read16(out + 4) & 0x9fff);
        move_word(0, m68k_read16(piece + 8));
        return resume(32, 0x1272);
    case 0x1272:
        m68k_write16(out + 4, m68k_read16(out + 4) | CPU.d[0]);
        m68k_write16(out + 6, CPU.d[2]);
        word(7, add16(CPU.d[7], 1));
        cmp16(CPU.d[7], MAX_SPRITES);
        return resume(54, cond_gt() ? 0x1294 : 0x1282);
    case 0x1282:
        CPU.a[3] += 8;
        return resume(16, SKIP);
    case SKIP:
        CPU.a[4] += 12;
        word(6, CPU.d[6] - 1);
        return resume(26, (uint16_t)CPU.d[6] == 0xffff ? 0x128c : 0x1192);
    case 0x128c:
        CPU.a[2] = sx16(m68k_read16(CPU.a[2] + 14));
        return resume(22, 0x10b2);
    default: abort();
    }
}

static uint32_t finish_table(void) {
    uint32_t count = CPU.a[5] + sx16(CPU.d[7]);
    switch (m68k_cur_block) {
    case 0x1294:
        CPU.d[6] = CPU.d[7];
        word(7, sub16(CPU.d[7], 2));
        return resume(22, cond_lt() ? 0x12aa : 0x129a);
    case 0x129a:
        word(7, CPU.d[7] << 3);
        CPU.a[0] = CPU.d[7];
        CPU.a[3] = CPU.a[0] - 0x1bd8;
        m68k_write16(CPU.a[3] + 2, m68k_read16(CPU.a[3] + 2) & 0xff00);
        word(6, sub16(CPU.d[6], 1));
        return resume(62, 0x12aa);
    case 0x12aa:
        byte(1, 31);
        flags_logic8(31);
        CPU.z = !(m68k_read8(0xffe007) & 1);
        return resume(34, CPU.z ? 0x12b8 : 0x12b6);
    case 0x12b6:
        byte(1, sub8(0, CPU.d[1]));
        return resume(4, 0x12b8);
    case 0x12b8:
        move_word(7, 7);
        return resume(8, 0x12bc);
    case 0x12bc:
        m68k_write8(count + 8, 0);
        cmp8(m68k_read8(count + 16), 32);
        return resume(46, cond_gt() ? 0x12d0 : 0x12c8);
    case 0x12c8:
        cmp8(m68k_read8(count), 16);
        return resume(32, cond_le() ? 0x12ec : 0x12d0);
    case 0x12d0:
        m68k_write8(count + 24, m68k_read8(count + 16) - 32);
        m68k_write8(count + 32, sub8(m68k_read8(count), 16));
        m68k_write8(count + 8, CPU.d[1]);
        flags_logic8(CPU.d[1]);
        return resume(106, 0x12ec);
    case 0x12ec:
        word(7, CPU.d[7] - 1);
        return resume(10, (uint16_t)CPU.d[7] == 0xffff ? 0x12f0 : 0x12bc);
    case 0x12f0:
        for (int i = 2; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

native_fn sprite_emit_lookup(uint32_t pc) {
    if (pc < 0x1088 || pc > 0x12f0) return NULL;
    if (pc < 0x10b8) return start_table;
    if (pc < 0x1124) return blink;
    if (pc < 0x1192) return screen_coordinates;
    if (pc < 0x11dc) return clip_piece;
    if (pc < EMIT) return band_budget;
    if (pc < 0x1294) return emit_piece;
    return finish_table;
}
