/* Campaign map. Two 33 x 14 planes of 8 x 8 tiles share a scratch
 * buffer. A piece descriptor supplies a starting point and a series of
 * relative displacements. Even skipped pieces advance the art cursor. */
#include "unit_internal.h"

enum { PLANES = 0xff0000, PLANE_BYTES = 0x39c0, ZOOM = 0xff7380, MASK = 0xfff3b2,
       SIZES = 0x962fc, CTRL = 0xc00004, DATA = 0xc00000 };

static uint32_t pieces(void) {
    uint32_t pc = m68k_cur_block;
    bool zoom = pc >= 0x24a72;
    switch (pc) {
    case 0x23f5c: case 0x24a72:
        save_regs(0, 7, 0, 6);
        if (zoom) {
            word(7, 9);
            word(6, m68k_read16(MASK));
        } else CPU.d[7] = 9;
        move_word(3, 0);
        CPU.a[4] = SIZES;
        return zoom ? resume(180, 0x24a88) : resume(168, 0x23f6c);
    case 0x23f6c: case 0x24a88:
        CPU.a[5] = m68k_read32(CPU.a[1]);
        CPU.a[1] += 4;
        if (zoom) {
            push_word(CPU.d[0]);
            push_word(CPU.d[1]);
        } else {
            word(0, m68k_read16(CPU.a[5]));
            word(1, m68k_read16(CPU.a[5] + 2));
        }
        CPU.d[2] = ((uint32_t)m68k_read16(CPU.a[3]) << 16) | m68k_read16(CPU.a[5] + 4);
        CPU.a[3] += 2;
        CPU.a[5] += 6;
        flags_logic32(CPU.d[2]);
        return zoom ? resume(72, 0x24a98) : resume(52, 0x23f7a);
    case 0x23f7a: case 0x24a98:
        CPU.z = !(CPU.d[6] & (1u << (CPU.d[7] & 31)));
        return resume(16, CPU.z ? (zoom ? 0x24aa8 : 0x23f84) : pc + 6);
    case 0x23f80: return call(18, 0x2427e, 0x23f84);
    case 0x24a9e:
        CPU.a[0] = ZOOM;
        return call(38, 0x2435a, 0x24aa8);
    case 0x23f84: case 0x24aa8:
        word(2, CPU.d[2] * 2);
        word(3, add16(CPU.d[3], m68k_read16(CPU.a[4] + sx16(CPU.d[2]))));
        flags_logic32(m68k_read32(CPU.a[5]));
        return resume(40, CPU.z ? pc + 18 : pc + 10);
    case 0x23f8e: case 0x24ab2:
        word(0, CPU.d[0] + m68k_read16(CPU.a[5]));
        word(1, add16(CPU.d[1], m68k_read16(CPU.a[5] + 2)));
        move_word(2, m68k_read16(CPU.a[5] + 4));
        CPU.a[5] += 6;
        return resume(34, zoom ? 0x24a98 : 0x23f7a);
    case 0x23f96: return resume(10, dbra_word(7) ? 0x23f6c : 0x23f9a);
    case 0x24aba:
        move_word(1, m68k_read16(CPU.a[7]));
        move_word(0, m68k_read16(CPU.a[7] + 2));
        CPU.a[7] += 4;
        return resume(26, dbra_word(7) ? 0x24a88 : 0x24ac2);
    case 0x23f9a: case 0x24ac2:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

/* D2 combines a layer/colour selector with a 4-bit sprite size.
 * Each table gives the last column or row index, inclusive. */
static void dimensions(void) {
    word(2, CPU.d[2]*2);
    word(6, m68k_read16(0x2403e + sx16(CPU.d[2])));
    CPU.a[1] = 0x2405e;
    word(7, m68k_read16(CPU.a[1] + sx16(CPU.d[2])));
    CPU.a[3] = CPU.a[0];
    word(5, asl16(CPU.d[3], 5));
}

static uint32_t translate(uint32_t table, uint32_t pixels) {
    for (int i = 0; i < 4; ++i) {
        uint8_t pair = m68k_read8(table + (uint8_t)pixels);
        pixels = (pixels & 0xffffff00u) | pair;
        pixels = (pixels << 8) | (pixels >> 24);
    }
    return pixels;
}

static uint32_t packed_tiles(void) {
    switch (m68k_cur_block) {
    case 0x2427e:
        CPU.a[0] = PLANES;
        save_regs(0, 7, 0, 6);
        CPU.d[2] = swap32(CPU.d[2]);
        cmp16(CPU.d[2], 1);
        return resume(178, cond_le() ? 0x24296 : 0x24290);
    case 0x24290:
        CPU.a[0] += PLANE_BYTES;
        word(2, sub16(CPU.d[2], 2));
        return resume(20, 0x24296);
    case 0x24296:
        CPU.d[2] = swap32(CPU.d[2]);
        CPU.d[0] = ((CPU.d[0] - 24) & 0x1f8) * 4;
        CPU.d[1] = asr16(CPU.d[1] - 48, 3) * 0x420u + CPU.d[0];
        CPU.a[0] += CPU.d[1];
        dimensions();
        CPU.a[1] = 0x2407e;
        CPU.a[5] = 0x2417e;
        return resume(288, 0x242d2);
    case 0x242d2:
        move_word(4, CPU.d[7]);
        CPU.a[4] = CPU.a[3];
        return resume(8, 0x242d6);
    case 0x242d6:
        CPU.a[6] = CPU.a[2] + sx16(CPU.d[5]);
        move_word(0, 7);
        return resume(20, 0x242de);
    case 0x242de:
        CPU.d[1] = m68k_read32(CPU.a[6]);
        CPU.a[6] += 4;
        CPU.d[2] = swap32(CPU.d[2]);
        flags_logic16(CPU.d[2]);
        return resume(30, CPU.z ? 0x2430c : 0x242e6);
    case 0x242e6:
        save(CPU.d[2]);
        CPU.d[1] = translate(CPU.a[1], CPU.d[1]);
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return resume(170, 0x2430c);
    case 0x2430c: {
        CPU.d[2] = swap32(CPU.d[2]);
        save(CPU.d[2]);
        save(CPU.d[1]);
        uint32_t dest = CPU.a[4];
        uint32_t mask = translate(CPU.a[5], CPU.d[1]);
        m68k_write32(dest, m68k_read32(dest) & mask);
        CPU.d[1] = restore();
        CPU.d[2] = restore();
        uint32_t merged = m68k_read32(dest) | CPU.d[1];
        m68k_write32(dest, merged);
        CPU.a[4] += 4;
        flags_logic32(merged);
        return resume(246, dbra_word(0) ? 0x242de : 0x24340);
    }
    case 0x24340:
        CPU.a[4] += 0x400;
        word(5, add16(CPU.d[5], 32));
        return resume(34, dbra_word(4) ? 0x242d6 : 0x2434c);
    case 0x2434c:
        CPU.a[3] += 32;
        return resume(22, dbra_word(6) ? 0x242d2 : 0x24354);
    case 0x24354:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

/* The zoom workspace has a 112-byte pitch, one byte per pixel.
 * A transparent nibble skips its store but still advances the output. */
static uint32_t expand_tiles(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2435a:
        save_regs(0, 7, 0, 6);
        CPU.d[0] = (CPU.d[0] - 24) & 0x1f8;
        CPU.d[1] = (uint16_t)(CPU.d[1] - 48) * 112u + CPU.d[0];
        CPU.a[0] += CPU.d[1];
        dimensions();
        return resume(356, 0x2438c);
    case 0x2438c:
        move_word(4, CPU.d[7]);
        CPU.a[4] = CPU.a[3];
        return resume(8, 0x24390);
    case 0x24390:
        CPU.a[6] = CPU.a[2] + sx16(CPU.d[5]);
        move_word(0, 7);
        return resume(20, 0x24398);
    case 0x24398: case 0x243a6: case 0x243b4: case 0x243c2:
    case 0x243d0: case 0x243de: case 0x243ec: case 0x243fa:
        if (pc == 0x24398) {
            CPU.d[1] = m68k_read32(CPU.a[6]);
            CPU.a[6] += 4;
        } else ++CPU.a[4];
        CPU.d[1] = rol32(CPU.d[1], 4);
        CPU.d[2] = CPU.d[1] & 0xffffff0fu;
        flags_logic8(CPU.d[2]);
        return resume(pc == 0x24398 ? 54 : 58, pc + (CPU.z ? 14 : 12));
    case 0x243a4: case 0x243b2: case 0x243c0: case 0x243ce:
    case 0x243dc: case 0x243ea: case 0x243f8: case 0x24406:
        m68k_write8(CPU.a[4], CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(8, pc + 2);
    case 0x24408:
        CPU.a[4] += 105;
        return resume(42, dbra_word(0) ? 0x24398 : 0x24412);
    case 0x24412:
        word(5, add16(CPU.d[5], 32));
        return resume(22, dbra_word(4) ? 0x24390 : 0x2441a);
    case 0x2441a:
        CPU.a[3] += 8;
        return resume(18, dbra_word(6) ? 0x2438c : 0x24420);
    case 0x24420:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

/* Fraction in the upper word, index in the lower. Propagate each
 * carry with ADDX.W. The fifth sample really does use ADD.W. */
static void advance_sample(unsigned reg, bool short_step) {
    if (short_step) word(reg, add16(CPU.d[reg], CPU.d[2]));
    else CPU.d[reg] = add32(CPU.d[reg], CPU.d[2]);
    word(reg, addx16(CPU.d[reg], CPU.d[1]));
}

static uint32_t sample_zoom(void) {
    switch (m68k_cur_block) {
    case 0x24aee:
        CPU.a[3] = 0x400;
        CPU.a[0] = ZOOM;
        CPU.d[5] = CPU.d[6] = CPU.d[1] = 0;
        CPU.d[2] = swap32(CPU.d[2]);
        word(3, sub16(CPU.d[3], 1));
        return resume(72, 0x24b02);
    case 0x24b02:
        move_word(7, 7);
        return resume(8, 0x24b06);
    case 0x24b06:
        CPU.a[2] = CPU.a[1];
        push_word(CPU.d[4]);
        word(4, sub16(CPU.d[4], 1));
        return resume(22, 0x24b0c);
    case 0x24b0c:
        for (int i = 0; i < 4; ++i) {
            uint8_t hi = m68k_read8(CPU.a[0] + sx16(CPU.d[5]));
            advance_sample(5, i == 2);
            uint8_t lo = m68k_read8(CPU.a[0] + sx16(CPU.d[5]));
            byte(0, (hi << 4) + lo);
            m68k_write8(CPU.a[2]++, CPU.d[0]);
            advance_sample(5, false);
        }
        CPU.a[2] += 28;
        return resume(318, dbra_word(4) ? 0x24b0c : 0x24b64);
    case 0x24b64:
        word(4, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        advance_sample(6, false);
        CPU.d[0] = (uint16_t)CPU.d[6] * 112u;
        CPU.a[0] = ZOOM + sx16(CPU.d[0]);
        CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[1] += 4;
        return resume(160, dbra_word(7) ? 0x24b06 : 0x24b82);
    case 0x24b82:
        CPU.a[1] += CPU.a[3];
        return resume(18, dbra_word(3) ? 0x24b02 : 0x24b88);
    case 0x24b88: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t publish_map(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x23fa0:
        save_regs(0, 7, 0, 6);
        CPU.d[0] = 2;
        CPU.d[1] = 0x002039c0;
        flags_logic16(PLANE_BYTES);
        CPU.a[0] = PLANES;
        return call(204, 0x38e, 0x23fba);
    case 0x23fba: return call(24, 0xfe4, 0x23fbe);
    case 0x23fbe:
        CPU.cycles += 42;
        CPU.a[7] -= 2;
        m68k_write16(CPU.a[7], get_sr());
        set_sr(0x2700);
        word(5, 0xc48c);
        word(4, 0x8001);
        move_word(7, 13);
        return 0x23fd0;
    case 0x23ffc:
        word(5, 0xe48c);
        CPU.d[4] = 0xa1cf;
        move_word(7, 13);
        return resume(28, 0x2400a);
    case 0x23fd0: case 0x2400a: case 0x2572c: case 0x257b0: case 0x26338:
        CPU.cycles += 68;
        word(6, 32);
        m68k_write16(CTRL, 0x8f02);
        word(0, CPU.d[5]);
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, pc + 24);
    case 0x23fe8: case 0x24022: case 0x25744: case 0x257c8: case 0x26350:
        CPU.cycles += 34;
        m68k_write16(DATA, CPU.d[4]);
        word(4, add16(CPU.d[4], 1));
        return dbra_word(6) ? pc : pc + 12;
    case 0x23ff4: case 0x2402e: case 0x25750: case 0x257d4: case 0x2635c:
        word(5, add16(CPU.d[5], 128));
        return resume(22, dbra_word(7) ? pc - 36 : pc + 8);
    case 0x24036:
        CPU.cycles += 156;
        restore_sr();
        restore_regs(0, 7, 0, 6);
        return restore();
    default: abort();
    }
}

static uint32_t prepare_display(void) {
    switch (m68k_cur_block) {
    case 0x24426:
        push_long(CPU.a[4]);
        return call(38, 0x4e8, 0x2442c);
    case 0x24484: return call(24, 0x4e8, 0x24488);
    case 0x2442c: case 0x24488: return call(24, 0x536, m68k_cur_block + 4);
    case 0x24430: case 0x2448c:
        word(0, 0);
        move_word(1, 64);
        return call(40, 0x47a, m68k_cur_block + 12);
    case 0x2443c: case 0x24498: return call(24, 0x41c, m68k_cur_block + 4);
    case 0x24440: case 0x2449c: {
        bool enter = m68k_cur_block == 0x24440;
        CPU.cycles += enter ? 128 : 120;
        CPU.a[enter ? 4 : 0] = CTRL;
        m68k_write16(CTRL, 0x9100);
        m68k_write16(CTRL, 0x9200);
        m68k_write16(CTRL, 0x9001);
        m68k_write16(CTRL, 0x8c81);
        m68k_write16(CTRL, enter ? 0x8560 : 0x8578);
        m68k_write16(CTRL, enter ? 0x8d2a : 0x8d3d);
        m68k_write16(CTRL, 0x8700);
        flags_logic16(0x8700);
        return enter ? call(0, 0xfd4, 0x24466) : restore();
    }
    case 0x24466:
        CPU.cycles += 108;
        m68k_write16(CPU.a[4], 0x8f02);
        m68k_write16(CPU.a[4], 0x4000);
        m68k_write16(CPU.a[4], 16);
        CPU.a[0] = DATA;
        m68k_write16(DATA, 24);
        m68k_write16(DATA, 24);
        flags_logic16(24);
        CPU.a[4] = restore();
        return restore();
    case 0x24916:
        CPU.cycles += 98;
        CPU.a[0] = 0xffb3b6;
        CPU.a[7] -= 2;
        m68k_write16(CPU.a[7], get_sr());
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        word(0, 0);
        CPU.d[1] = 32;
        flags_logic32(32);
        return call(0, 0xf78, 0x24934);
    case 0x24934:
        move_word(7, 31);
        return resume(8, 0x24938);
    case 0x24938: {
        CPU.cycles += 38;
        uint32_t colors = m68k_read32(DATA);
        m68k_write32(CPU.a[0], colors);
        CPU.a[0] += 4;
        flags_logic32(colors);
        return dbra_word(7) ? 0x24938 : 0x24942;
    }
    case 0x24942:
        CPU.cycles += 44;
        m68k_write16(0xffb3b0, 40);
        restore_sr();
        return restore();
    default: abort();
    }
}

native_fn territory_draw_lookup(uint32_t pc) {
    if ((pc >= 0x23f5c && pc <= 0x23f9a) || (pc >= 0x24a72 && pc <= 0x24ac2))
        return pieces;
    if (pc >= 0x23fa0 && pc <= 0x24036) return publish_map;
    if ((pc >= 0x2572c && pc <= 0x25750) || (pc >= 0x257b0 && pc <= 0x257d4) ||
        (pc >= 0x26338 && pc <= 0x2635c))
        return publish_map;
    if (pc >= 0x2427e && pc <= 0x24354) return packed_tiles;
    if (pc >= 0x2435a && pc <= 0x24420) return expand_tiles;
    if ((pc >= 0x24426 && pc <= 0x2449c) || (pc >= 0x24916 && pc <= 0x24942))
        return prepare_display;
    if (pc >= 0x24aee && pc <= 0x24b88) return sample_zoom;
    return NULL;
}
