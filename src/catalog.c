/* Construction panel. The first three cells are commands. The
 * remaining cells contain the sorted offers, ending in $80. */
#include "unit_internal.h"

enum { GRID = 0xffbf8e, MODE = 0xffc614, LIMIT = 0xffc618, OFFERS = 0xffc61c,
       SHAPE = 0xffbfaa, CHOICE = 0xffbfa1, ORIGINAL = 0xffbfa0, PREVIEW = 0xffbfba,
       FRAME = 0xffe01a, WINDOW = 0xffe01e, POOL = 0xfffff5b0, CURSOR = 0xffbf80 };

static void upload(uint32_t source, uint32_t destination) {
    CPU.a[0] = source;
    CPU.d[1] = destination;
    result(2);
}

static uint32_t setup(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x809c:
        save_regs(2, 2, 2, 4);
        return call(68, 0xfe4, 0x80a4);
    case 0x80a4: case 0x80b6:
        CPU.a[0] = pc == 0x80a4 ? 0xa6c90 : 0xa69d0;
        CPU.a[1] = m68k_read32(CPU.a[7] + 20) + (pc == 0x80a4 ? 0 : 64);
        result(pc == 0x80a4 ? 31 : 7);
        return resume(pc == 0x80a4 ? 44 : 60, pc == 0x80a4 ? 0x80b0 : 0x80c6);
    case 0x80b0: case 0x80c6: case 0x816c: {
        uint32_t pair = m68k_read32(CPU.a[0]);
        CPU.a[0] += 4;
        m68k_write32(CPU.a[1], pair);
        CPU.a[1] += 4;
        flags_logic32(pair);
        return resume(30, dbra_word(0) ? pc : pc + 6);
    }
    case 0x80cc:
        CPU.a[0] = sx16(0xf3b0);
        CPU.a[1] = POOL;
        return call(56, 0x131e, 0x80d8);
    case 0x80d8:
        CPU.a[1] = POOL;
        return call(44, 0x9bc8, 0x80e2);
    case 0x80e2:
        m68k_write8(CURSOR + 4, 255);
        m68k_write32(CURSOR, 0x200030);
        CPU.d[0] = CURSOR;
        CPU.d[1] = 64;
        flags_logic32(64);
        CPU.a[0] = 0x4a13c;
        CPU.a[1] = POOL;
        return call(120, 0x1000, 0x8104);
    case 0x8104:
        m68k_write16(CURSOR + 6, CPU.d[0]);
        upload(0x49fbc, 0x7c0000c0);
        return call(80, 0x38e, 0x811c);
    case 0x811c:
        CPU.d[0] = 0x8834;
        CPU.d[1] = 64;
        flags_logic32(64);
        CPU.a[0] = 0x8634;
        CPU.a[1] = POOL;
        return call(80, 0x1000, 0x8132);
    case 0x8132:
        m68k_write16(SHAPE, CPU.d[0]);
        upload(0x8634, 0x5d800100);
        return call(80, 0x38e, 0x814a);
    case 0x814a: return call(18, 0x81c8, 0x814e);
    case 0x814e: return call(18, 0x8276, 0x8152);
    case 0x8152:
        word(0, sx8(m68k_read8(GRID)));
        m68k_write8(CHOICE, CPU.d[0]);
        CPU.d[1] = 0;
        flags_logic32(0);
        return call(62, 0x8302, 0x8166);
    case 0x8166:
        CPU.a[1] = m68k_read32(CPU.a[7] + 20);
        result(7);
        return resume(24, 0x816c);
    case 0x8172:
        CPU.a[0] = 0x4f6c0;
        word(0, m68k_read16(0x4f6be));
        CPU.d[2] = CPU.d[0];
        CPU.d[0] = 2;
        CPU.d[1] = 0x80000000 | lsr16(CPU.d[2], 1);
        return call(94, 0x38e, 0x818c);
    case 0x818c: return call(18, 0x821a, 0x8190);
    case 0x8190:
        CPU.cycles += 204;
        CPU.d[0] = 0;
        m68k_write16(0xffbfa8, 0);
        m68k_write16(0xffbfac, 0);
        m68k_write16(0xffbfae, 0);
        m68k_write16(0xffbfb0, 0);
        m68k_write32(0xffbfbc, m68k_read32(FRAME));
        set_sr(0x2700);
        m68k_write32(0xffffe002, 0x4500);
        set_sr(0x2000);
        restore_regs(2, 2, 2, 4);
        return restore();
    default: abort();
    }
}

static uint32_t choices(void) {
    switch (m68k_cur_block) {
    case 0x81c8:
        m68k_write32(GRID - 4, 0);
        CPU.a[1] = GRID;
        CPU.d[1] = UINT32_MAX;
        for (unsigned i = 0; i < 16; i += 4) m68k_write32(GRID + i, -1);
        CPU.a[0] = GRID + 16;
        m68k_write16(CPU.a[0], -1);
        result(m68k_read32(OFFERS));
        return resume(132, CPU.z ? 0x820a : 0x81e6);
    case 0x81e6: {
        CPU.a[0] = CPU.d[0];
        CPU.d[1] = CPU.d[0] = m68k_read8(LIMIT);
        uint8_t value = m68k_read8(CPU.a[0] + CPU.d[0]);
        m68k_write8(ORIGINAL, value);
        flags_logic8(value);
        return resume(68, CPU.n ? 0x8200 : 0x81fc);
    }
    case 0x81fc:
        m68k_write8(CPU.a[0] + sx16(CPU.d[0]), CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(14, 0x8200);
    case 0x8200:
        byte(0, m68k_read8(CPU.a[0]++));
        flags_logic8(CPU.d[0]);
        return resume(18, CPU.n ? 0x8206 : 0x8204);
    case 0x8204:
        m68k_write8(CPU.a[1]++, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(8, 0x8206);
    case 0x8206: return resume(10, dbra_word(1) ? 0x8200 : 0x820a);
    case 0x820a:
        push_long(GRID);
        return call(50, 0x28df6, 0x8216);
    case 0x8216:
        CPU.a[7] += 4;
        return return_to_caller(32);
    default: abort();
    }
}

static uint32_t icons(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x821a:
        save_regs(2, 2, 2, 2);
        CPU.a[2] = 0x4a514;
        CPU.d[2] = 2;
        flags_logic32(2);
        return resume(56, 0x8226);
    case 0x8226:
        CPU.d[0] = CPU.a[2];
        CPU.d[1] = 64;
        flags_logic32(64);
        CPU.a[0] = m68k_read32(CPU.a[2] + 4);
        CPU.a[1] = POOL;
        return call(68, 0x1000, 0x8236);
    case 0x8236:
        CPU.d[0] = 2;
        CPU.a[1] = m68k_read32(CPU.a[0] + 8);
        CPU.d[1] = ((uint32_t)lsl16(m68k_read16(CPU.a[1] + 10), 5) << 16) | 64;
        CPU.a[0] = m68k_read32(CPU.a[2] + 8);
        flags_logic8(m68k_read8(MODE));
        return resume(104, CPU.z ? 0x8258 : 0x8254);
    case 0x8254:
        CPU.a[0] = m68k_read32(CPU.a[2] + 12);
        return resume(16, 0x8258);
    case 0x8258: return call(24, 0x38e, 0x825c);
    case 0x825c:
        CPU.a[2] += 16;
        return resume(26, dbra_word(2) ? 0x8226 : 0x8264);
    case 0x8264:
        restore_regs(2, 2, 2, 2);
        return return_to_caller(44);
    case 0x8276:
        save_regs(2, 4, 2, 4);
        return call(84, 0xfe4, 0x827e);
    case 0x827e:
        CPU.a[2] = GRID;
        CPU.a[3] = 0x4a14a;
        CPU.d[1] = 2 * m68k_read8(MODE);
        CPU.d[4] = m68k_read16(0x8272 + CPU.d[1]);
        word(1, add16(CPU.d[1], CPU.d[1]));
        CPU.a[4] = m68k_read32(0x826a + sx16(CPU.d[1]));
        CPU.d[2] = 17;
        flags_logic32(17);
        return resume(120, 0x82a2);
    case 0x82a2:
        word(3, sx8(m68k_read8(CPU.a[2]++)));
        cmp8(CPU.d[3], 128);
        return resume(34, CPU.z ? 0x82f4 : 0x82ac);
    case 0x82ac:
        CPU.d[0] = CPU.a[3];
        CPU.a[0] = m68k_read32(CPU.a[3] + 4);
        CPU.d[1] = CPU.d[4];
        cmp16(CPU.d[3], 12);
        return resume(46, CPU.z ? 0x82bc : 0x82c0);
    case 0x82bc:
        move_word(1, 0x2000);
        return resume(8, 0x82c0);
    case 0x82c0:
        CPU.a[1] = POOL;
        return call(40, 0x1000, 0x82c8);
    case 0x82c8:
        m68k_write8(CPU.a[0] + 7, 64);
        word(3, lsl16(CPU.d[3], 2));
        CPU.a[0] = m68k_read32(CPU.a[4] + sx16(CPU.d[3]));
        CPU.d[0] = 2;
        CPU.a[1] = m68k_read32(CPU.a[3] + 4);
        CPU.d[1] = ((uint32_t)lsl16(m68k_read16(CPU.a[1] + 10), 5) << 16) | 192;
        flags_logic16(192);
        return call(134, 0x38e, 0x82ea);
    case 0x82ea:
        CPU.a[3] += 8;
        return call(40, 0xfe4, 0x82f0);
    case 0x82f0: return resume(10, dbra_word(2) ? 0x82a2 : 0x82f4);
    case 0x82f4:
        restore_regs(2, 4, 2, 4);
        return return_to_caller(76);
    default: abort();
    }
}

/* An offer points at a palette, a 12 by 7 tile rectangle and packed
 * patterns. The text overlay uses 18 pairs of characters. */
static uint32_t preview(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x8302:
        save_regs(2, 4, 2, 4);
        cmp16(CPU.d[0], -4);
        return resume(82, cond_gt() ? 0x8310 : 0x830e);
    case 0x830e:
        word(0, add16(CPU.d[0], 2));
        return resume(8, 0x8310);
    case 0x8310:
        CPU.d[3] = swap32(CPU.d[0]);
        word(4, CPU.d[1]);
        CPU.d[1] = m68k_read8(MODE);
        flags_logic16(CPU.d[0]);
        return resume(50, CPU.n ? 0x8322 : 0x834e);
    case 0x8322:
        CPU.d[1] = 1;
        flags_logic16(m68k_read16(PLAYER_HOUSE));
        return resume(34, CPU.z ? 0x832c : 0x8334);
    case 0x832c:
        cmp16(CPU.d[0], 11);
        return resume(22, CPU.z ? 0x8332 : 0x8334);
    case 0x8332:
        result(8);
        return resume(8, 0x8334);
    case 0x8334:
        word(2, CPU.d[0]);
        CPU.d[0] = m68k_read8(CURSOR + 5);
        byte(2, add8(CPU.d[2], 2));
        return resume(46, cond_ge() ? 0x834e : 0x8342);
    case 0x8342:
        byte(0, m68k_read8(0xffbfb3));
        byte(1, m68k_read8(MODE));
        flags_logic8(CPU.d[1]);
        return resume(32, 0x834e);
    case 0x834e:
        word(3, CPU.d[1]);
        word(1, CPU.d[1] << 2);
        CPU.a[2] = m68k_read32(0x82fa + sx16(CPU.d[1]));
        word(0, lsl16(CPU.d[0], 2));
        CPU.a[2] = m68k_read32(CPU.a[2] + sx16(CPU.d[0]));
        CPU.a[3] = CPU.a[2] + 32;
        CPU.a[0] = CPU.a[3] + 168;
        return call(124, 0xfe4, 0x8368);
    case 0x8368:
        word(0, m68k_read16(CPU.a[0]));
        CPU.a[0] += 2;
        CPU.d[2] = CPU.d[0];
        flags_logic32(CPU.d[2]);
        CPU.a[1] = CPU.a[4] = 0xff0000;
        return call(60, 0xc32, 0x8378);
    /* The starport uses the unit table directly. Its compressed
     * patterns and tile rectangle share the construction layout. */
    case 0x9054:
        CPU.d[0] = 0;
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(20, 0x905a);
    case 0x905a:
        save_regs(2, 3, 2, 4);
        CPU.d[3] = swap32(CPU.d[0]);
        word(0, lsl16(CPU.d[0], 2));
        CPU.a[2] = m68k_read32(0x8f1c8 + sx16(CPU.d[0]));
        CPU.a[3] = CPU.a[2] + 32;
        CPU.a[0] = CPU.a[3] + 170;
        word(0, m68k_read16(CPU.a[0] - 2));
        CPU.d[2] = CPU.d[0];
        flags_logic32(CPU.d[2]);
        CPU.a[1] = CPU.a[4] = 0xff0000;
        return call(204, 0xc32, 0x9086);
    case 0x8378: case 0x9086:
        CPU.a[0] = CPU.a[4];
        CPU.d[0] = 2;
        CPU.d[1] = 0x70000000 | lsr16(CPU.d[2], 1);
        return call(66, 0x38e, pc + 18);
    case 0x838a: case 0x9098:
        CPU.a[4] += sx16(CPU.d[2]);
        CPU.a[0] = CPU.a[3];
        CPU.a[1] = CPU.a[4];
        result(41);
        return resume(34, pc + 10);
    case 0x8394: case 0x90a2:
        CPU.d[1] = add32(m68k_read32(CPU.a[0]), 0x3800380) & 0x9fff9fff;
        CPU.a[0] += 4;
        m68k_write32(CPU.a[1], CPU.d[1]);
        CPU.a[1] += 4;
        flags_logic32(CPU.d[1]);
        return resume(82, dbra_word(0) ? pc : pc + 20);
    case 0x83a8: case 0x90b6:
        CPU.a[3] = sx16(m68k_read16(WINDOW)) + 680;
        CPU.d[2] = 6;
        flags_logic32(6);
        return resume(36, pc + 10);
    case 0x83b2: case 0x90c0:
        upload(CPU.a[4], (CPU.a[3] << 16) | 12);
        return call(52, 0x38e, pc + 16);
    case 0x83c2: case 0x90d0:
        CPU.a[3] += 128;
        CPU.a[4] += 24;
        return resume(42, dbra_word(2) ? pc - 16 : pc + 12);
    case 0x83ce:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x83de : 0x83d2);
    case 0x83d2: case 0x90dc:
        CPU.a[0] = CPU.a[2];
        word(0, 0x102);
        CPU.d[1] = 16;
        flags_logic32(16);
        return call(44, 0x38e, pc + 12);
    case 0x83de: case 0x90e8:
        push_long(CPU.d[3]);
        return call(42, pc == 0x90e8 ? 0x2793c : 0x276e8, pc + 8);
    case 0x83e6: case 0x90f0:
        CPU.cycles += 114;
        CPU.a[7] += 4;
        CPU.a[1] = pc == 0x90f0 ? 0x9148 : 0x843e;
        CPU.a[3] = 0xc00004;
        CPU.a[4] = 0xc00000;
        word(1, m68k_read16(WINDOW));
        CPU.d[2] = 17;
        flags_logic32(17);
        mask_interrupts();
        return pc + 30;
    case 0x8404: case 0x910e: {
        CPU.cycles += 180;
        uint32_t addr = (uint16_t)(m68k_read16(CPU.a[1]) + CPU.d[1]);
        CPU.a[1] += 2;
        CPU.d[0] = 0x40000000 | ((addr & 0x3fff) << 16) | (addr >> 14);
        m68k_write32(CPU.a[3], CPU.d[0]);
        uint32_t pair = (uint32_t)m68k_read8(CPU.a[0]++) << 16;
        CPU.d[3] = 0x24002400 | pair | add8(0, m68k_read8(CPU.a[0]++));
        m68k_write32(CPU.a[4], CPU.d[3]);
        flags_logic32(CPU.d[3]);
        return dbra_word(2) ? pc : pc + 48;
    }
    case 0x8434: case 0x913e:
        CPU.cycles += pc == 0x8434 ? 88 : 80;
        restore_sr();
        CPU.a[0] = CPU.a[2];
        restore_regs(2, pc == 0x8434 ? 4 : 3, 2, 4);
        return restore();
    default: abort();
    }
}

native_fn catalog_lookup(uint32_t pc) {
    if (pc >= 0x809c && pc <= 0x8190) return setup;
    if (pc >= 0x81c8 && pc <= 0x8216) return choices;
    if (pc >= 0x821a && pc <= 0x82f4) return icons;
    if (pc >= 0x8302 && pc <= 0x8434) return preview;
    if (pc >= 0x9054 && pc <= 0x913e) return preview;
    return NULL;
}
