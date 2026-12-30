/* The campaign display has a fixed sprite template, with offsets
 * for each house and independently queued eye and mouth frames. */
#include "unit_internal.h"
#include "menus.h"

enum { SAT = 0xffa62c, BUFFER = 0xff0000, CTRL = 0xc00004, DATA = 0xc00000,
       PALETTE = 0xffb3b6, FREEZE = 0xffb3b4, SELECTED = 0xfff3ba, TIMER = 0xffe010,
       HANDLER = 0xffe002, ART = 0xffe41e };

static uint32_t load(uint32_t source, uint32_t dest, uint16_t size, unsigned cycles, uint32_t back) {
    CPU.a[0] = source;
    CPU.a[1] = dest;
    move_word(0, size);
    return call(cycles, 0xc32, back);
}

static uint32_t upload(uint32_t src, uint32_t transfer, unsigned cycles, uint32_t back) {
    CPU.a[0] = src;
    CPU.d[0] = 2;
    CPU.d[1] = transfer;
    flags_logic16(transfer);
    return call(cycles, 0x38e, back);
}

static void position_group(uint32_t base, uint32_t offsets, unsigned count) {
    CPU.a[0] = base;
    CPU.a[1] = offsets;
    uint32_t record = offsets + sx16(CPU.d[7]);
    word(0, m68k_read16(record + 2));
    word(1, m68k_read16(record));
    for (unsigned i = 0; i < count; ++i) {
        uint32_t y = base + 8*i;
        m68k_write16(y, add16(m68k_read16(y), CPU.d[0]));
    }
    for (unsigned i = 0; i < count; ++i) {
        uint32_t x = base + 8*i + 6;
        m68k_write16(x, add16(m68k_read16(x), CPU.d[1]));
    }
}

static uint16_t house_index(void) {
    uint16_t twice = m68k_read16(PLAYER_HOUSE) * 2;
    return add16(twice, twice);
}

static uint32_t portrait(void) {
    switch (m68k_cur_block) {
    case 0x2596c:
        word(7, house_index());
        return load(m68k_read32(0x25930 + sx16(CPU.d[7])), BUFFER, 0x2ee0, 114, 0x2598e);
    case 0x2598e: return upload(BUFFER, 0xd00007e0, 72, 0x259a4);
    case 0x259a4: return upload(BUFFER + 0xfc0, 0xf00007e0, 72, 0x259ba);
    case 0x259ba: return upload(BUFFER + 0x1f80, 0xa8200480, 72, 0x259d0);
    case 0x259d0: return call(24, 0xfe4, 0x259d4);
    case 0x259d4:
        CPU.cycles += 72;
        m68k_write16(FREEZE, 1);
        set_sr(0x2700);
        move_word(0, 81);
        CPU.a[0] = 0x257e8;
        CPU.a[1] = SAT;
        return 0x259ee;
    case 0x259ee: {
        uint32_t pair = m68k_read32(CPU.a[0]);
        CPU.a[0] += 4;
        m68k_write32(CPU.a[1], pair);
        CPU.a[1] += 4;
        flags_logic32(pair);
        return resume(30, dbra_word(0) ? 0x259ee : 0x259f4);
    }
    case 0x259f4:
        flags_logic16(m68k_read16(CPU.a[6] + 10));
        return resume(22, CPU.z ? 0x25a14 : 0x259fa);
    case 0x259fa:
        CPU.a[0] = 0xffa76c;
        m68k_write16(CPU.a[0] + 6, m68k_read16(0xfff3b6) + 151);
        m68k_write16(CPU.a[0], add16(m68k_read16(0xfff3b8), 128));
        return resume(92, 0x25a14);
    case 0x25a14:
        CPU.cycles += 340;
        position_group(0xffa674, 0x25954, 2);
        position_group(0xffa684, 0x25960, 4);
        set_sr(0x2000);
        return load(0x506c2, BUFFER, m68k_read16(0x506c0), 0, 0x25a78);
    case 0x25a78: return upload(BUFFER, 0x8c000800, 72, 0x25a8e);
    case 0x25a8e: return call(24, 0xfe4, 0x25a92);
    case 0x25a92: return return_to_caller(16);
    case 0x25a94:
        CPU.a[0] = CPU.a[7];
        save_regs(0, 7, 0, 6);
        CPU.a[6] = CPU.a[0];
        cmp16(m68k_read16(CPU.a[6] + 6), 0);
        return resume(170, CPU.z ? 0x25aa6 : 0x25aca);
    case 0x25aca:
        cmp16(m68k_read16(CPU.a[6] + 6), 1);
        return resume(30, CPU.z ? 0x25ad4 : 0x25af8);
    case 0x25aa6: case 0x25ad4: {
        uint32_t frame = m68k_read16(CPU.a[6] + 8);
        if (m68k_cur_block == 0x25aa6)
            return upload(0xff1000 + sx16(frame * 0x240), 0xb1200120, 166, 0x25ac6);
        return upload(0xff1b40 + sx16(frame * 0x460), 0xb3600230, 166, 0x25af4);
    }
    case 0x25ac6: case 0x25af4: return resume(10, 0x25af8);
    case 0x25af8:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    default: abort();
    }
}

/* The ROM tests CR twice. Other control bytes become tile numbers,
 * even LF. Erase the previous four lines before the first glyph. */
static uint32_t text_line(void) {
    switch (m68k_cur_block) {
    case 0x25afe:
        CPU.cycles += 350;
        set_sr(0x2700);
        CPU.a[0] = CPU.a[7];
        save_regs(0, 7, 0, 6);
        CPU.a[6] = CPU.a[0];
        CPU.a[3] = m68k_read32(CPU.a[6] + 4);
        word(0, m68k_read16(CPU.a[6] + 8)*2 + (m68k_read16(CPU.a[6] + 10) + 3)*128);
        word(0, add16(CPU.d[0], 0xe000));
        word(7, CPU.d[0]);
        m68k_write16(CTRL, 0x8f02);
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x25b38);
    case 0x25b38: return call(18, 0x25b8c, 0x25b3c);
    case 0x25b3c:
        CPU.d[0] = m68k_read8(CPU.a[3]++);
        flags_logic8(CPU.d[0]);
        return resume(26, CPU.z ? 0x25b82 : 0x25b44);
    case 0x25b44:
        cmp16(CPU.d[0], 32);
        return resume(22, cond_ge() ? 0x25b76 : 0x25b4c);
    case 0x25b4c:
        cmp8(CPU.d[0], 13);
        return resume(22, CPU.z ? 0x25b5c : 0x25b54);
    case 0x25b54:
        cmp8(CPU.d[0], 13);
        return resume(22, CPU.z ? 0x25b5c : 0x25b76);
    case 0x25b5c: case 0x25b9e: {
        bool next = m68k_cur_block == 0x25b5c;
        CPU.cycles += next ? 72 : 60;
        if (next) word(7, add16(CPU.d[7], 128));
        word(0, CPU.d[7]);
        m68k_write16(CTRL, 0x8f02);
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, next ? 0x25b74 : 0x25bb2);
    }
    case 0x25b74: return resume(10, 0x25b3c);
    case 0x25b76:
        CPU.cycles += 38;
        word(0, add16(CPU.d[0], 0xc460));
        m68k_write16(DATA, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return 0x25b3c;
    case 0x25b82:
        CPU.cycles += 156;
        restore_regs(0, 7, 0, 6);
        set_sr(0x2000);
        return restore();
    case 0x25b8c:
        move_word(0, 127);
        return resume(8, 0x25b90);
    case 0x25b90:
        CPU.cycles += 38;
        m68k_write32(DATA, 0);
        flags_logic32(0);
        return dbra_word(0) ? 0x25b90 : 0x25b9e;
    case 0x25bb2: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t play_effect(uint32_t effect, uint32_t back) {
    save_regs(0, 7, 0, 6);
    push_long(effect);
    return call(182, 0x2ddae, back);
}

/* Slide the three cursor sprites twelve times by two pixels before
 * accepting the next button. Both options share the same exit path. */
static uint32_t choice(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x25bb4:
        CPU.a[0] = CPU.a[7];
        save_regs(1, 7, 0, 6);
        for (int i = 0; i < 3; ++i) m68k_write16(SAT + 8*i, 168);
        CPU.a[6] = CPU.a[0];
        CPU.a[1] = SAT + 72;
        move_word(0, 5);
        return resume(220, 0x25bde);
    case 0x25bde: case 0x25d94: {
        uint32_t p = CPU.a[1];
        bool hide = pc == 0x25bde;
        for (int i = 0; i <= 6; i += 6) {
            uint16_t n = m68k_read16(p + i);
            m68k_write16(p + i, hide ? sub16(n, 128) : add16(n, 128));
        }
        CPU.a[1] += 8;
        return resume(62, dbra_word(0) ? pc : pc + 18);
    }
    case 0x25bf0: case 0x25c1e: case 0x25c54: case 0x25c86:
        return call(24, 0xfe4, pc + 4);
    case 0x25bf4: return load(0xa27f4, BUFFER, 0x1000, 72, 0x25c08);
    case 0x25c08: return upload(BUFFER, 0xb1200140, 72, 0x25c1e);
    case 0x25c22:
        flags_logic16(m68k_read16(CPU.a[6] + 4));
        return resume(22, CPU.z ? 0x25c5c : 0x25c2a);
    case 0x25c2a: case 0x25c5c:
        return load(pc == 0x25c2a ? 0xa2810 : 0xa2a3c, BUFFER, 0x1000, 72, pc + 20);
    case 0x25c3e: case 0x25c70: return upload(BUFFER, 0xb3a00280, 72, pc + 22);
    case 0x25c58: return resume(10, 0x25c8a);
    case 0x25c8a:
        CPU.a[1] = SAT;
        move_word(0, 8);
        return resume(28, 0x25c94);
    case 0x25c94: case 0x25d48: {
        uint32_t p = CPU.a[1];
        bool enter = pc == 0x25c94;
        uint16_t x = m68k_read16(p + 6), y = m68k_read16(p);
        m68k_write16(p + 6, enter ? add16(x, 320) : sub16(x, 320));
        m68k_write16(p, enter ? add16(y, 128) : sub16(y, 128));
        CPU.a[1] += 8;
        return resume(62, dbra_word(enter ? 0 : 7) ? pc : pc + 18);
    }
    case 0x25ca6:
        menus_open(MENU_MENTAT);
        return call(24, 0xfd4, 0x25caa);
    case 0x25caa: return call(24, 0xec0, 0x25cae);
    case 0x25cae:
        CPU.d[0] = menus_input(MENU_MENTAT, CPU.d[0]);
        CPU.a[1] = SAT;
        CPU.z = !(CPU.d[0] & 64);
        return resume(38, CPU.z ? 0x25cbc : 0x25d1e);
    case 0x25cbc: case 0x25cc4:
        CPU.z = !(CPU.d[0] & (pc == 0x25cbc ? 16 : 32));
        return resume(18, CPU.z ? pc + 8 : 0x25d1e);
    case 0x25ccc:
        CPU.z = !(CPU.d[0] & 1);
        return resume(18, CPU.z ? 0x25ce0 : 0x25cd2);
    case 0x25cd2:
        cmp16(m68k_read16(CPU.a[1]), 296);
        return resume(26, CPU.z ? 0x25ce0 : 0x25cd8);
    case 0x25cd8:
        move_word(6, -2);
        return resume(18, 0x25cf0);
    case 0x25ce0:
        CPU.z = !(CPU.d[0] & 2);
        return resume(18, CPU.z ? 0x25ca6 : 0x25ce6);
    case 0x25ce6:
        cmp16(m68k_read16(CPU.a[1]), 320);
        return resume(26, CPU.z ? 0x25ca6 : 0x25cec);
    case 0x25cec:
        move_word(6, 2);
        return resume(8, 0x25cf0);
    case 0x25cf0:
        move_word(7, 11);
        return resume(8, 0x25cf4);
    case 0x25cf4:
        for (int i = 0; i < 3; ++i) {
            uint32_t y = CPU.a[1] + 8*i;
            m68k_write16(y, add16(m68k_read16(y), CPU.d[6]));
        }
        return call(56, 0xfd4, 0x25d02);
    case 0x25d02: return resume(10, dbra_word(7) ? 0x25cf4 : 0x25d06);
    case 0x25d06: return play_effect(25, 0x25d16);
    case 0x25d16:
        CPU.a[7] += 4;
        restore_regs(0, 7, 0, 6);
        return resume(158, 0x25ca6);
    case 0x25d1e:
        menus_close();
        return play_effect(40, 0x25d2e);
    case 0x25d2e:
        CPU.a[7] += 4;
        restore_regs(0, 7, 0, 6);
        CPU.d[5] = 0;
        cmp16(m68k_read16(CPU.a[1]), 296);
        return resume(182, CPU.z ? 0x25d3e : 0x25d3c);
    case 0x25d3c:
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(8, 0x25d3e);
    case 0x25d3e:
        CPU.a[1] = SAT;
        move_word(7, 8);
        return resume(28, 0x25d48);
    case 0x25d5a:
        CPU.cycles += 72;
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        word(0, 0xb120);
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x25d74);
    case 0x25d74:
        move_word(1, 479);
        return resume(8, 0x25d78);
    case 0x25d78:
        CPU.cycles += 38;
        m68k_write32(DATA, 0);
        flags_logic32(0);
        return dbra_word(1) ? 0x25d78 : 0x25d86;
    case 0x25d86:
        CPU.cycles += 36;
        set_sr(0x2000);
        CPU.a[1] = SAT + 72;
        move_word(0, 5);
        return 0x25d94;
    case 0x25da6:
        move_word(0, CPU.d[5]);
        restore_regs(1, 7, 0, 6);
        return return_to_caller(144);
    default: abort();
    }
}

static uint32_t slide_out(void) {
    switch (m68k_cur_block) {
    case 0x25dae:
        CPU.cycles += 200;
        save_regs(0, 7, 1, 6);
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        CPU.d[0] = 0xe180;
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x25dce);
    case 0x25dce:
        move_word(0, 191);
        return resume(8, 0x25dd2);
    case 0x25dd2:
        CPU.cycles += 38;
        m68k_write32(DATA, 0);
        flags_logic32(0);
        return dbra_word(0) ? 0x25dd2 : 0x25de0;
    case 0x25de0:
        CPU.cycles += 96;
        set_sr(0x2000);
        CPU.a[2] = PALETTE;
        set_sr(0x2700);
        m68k_write16(CTRL, 0x8f02);
        CPU.d[0] = 96;
        CPU.d[1] = 32;
        flags_logic32(32);
        return call(0, 0xf78, 0x25dfe);
    case 0x25dfe: case 0x25e36:
        move_word(0, 7);
        return resume(8, m68k_cur_block + 4);
    case 0x25e02: case 0x25e3a: {
        bool read = m68k_cur_block == 0x25e02;
        CPU.cycles += 38;
        uint32_t colors = m68k_read32(read ? DATA : CPU.a[2]);
        m68k_write32(read ? CPU.a[2] : DATA, colors);
        CPU.a[2] += 4;
        flags_logic32(colors);
        return dbra_word(0) ? m68k_cur_block : m68k_cur_block + 10;
    }
    case 0x25e0c:
        CPU.cycles += 24;
        set_sr(0x2000);
        word(5, 0);
        move_word(7, 23);
        return 0x25e18;
    case 0x25e18: return call(24, 0xfd4, 0x25e1c);
    case 0x25e1c:
        CPU.cycles += 84;
        CPU.a[2] = PALETTE;
        m68k_write16(CTRL, 0x8f02);
        CPU.d[0] = 96;
        CPU.d[1] = 0xc0000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x25e36);
    case 0x25e44:
        CPU.cycles += 76;
        word(5, sub16(CPU.d[5], 1));
        m68k_write16(CTRL, 0x8f02);
        CPU.d[0] = 0xa800;
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, 0x25e5e);
    case 0x25e5e:
        CPU.cycles += 60;
        m68k_write16(DATA, CPU.d[5]);
        m68k_write16(DATA, CPU.d[5]);
        CPU.a[1] = 0xffa67a;
        move_word(6, 30);
        return 0x25e74;
    case 0x25e74:
        m68k_write16(CPU.a[1], sub16(m68k_read16(CPU.a[1]), 4));
        CPU.a[1] += 8;
        return resume(38, dbra_word(6) ? 0x25e74 : 0x25e7e);
    case 0x25e7e:
        m68k_write16(CPU.a[1], sub16(m68k_read16(CPU.a[1]), 1));
        cmp16(CPU.d[7], 9);
        return resume(34, cond_ge() ? 0x25ec0 : 0x25e88);
    case 0x25e88:
        CPU.a[0] = PALETTE;
        move_word(6, 15);
        return resume(28, 0x25e92);
    case 0x25e92:
        word(0, m68k_read16(CPU.a[0]));
        move_word(1, CPU.d[0] & 0xe00);
        return resume(34, CPU.z ? 0x25ea0 : 0x25e9c);
    case 0x25e9c:
        word(1, sub16(CPU.d[1], 512));
        return resume(12, 0x25ea0);
    case 0x25ea0:
        move_word(2, CPU.d[0] & 0xe0);
        return resume(26, CPU.z ? 0x25eae : 0x25ea8);
    case 0x25ea8: case 0x25eb6: {
        bool green = m68k_cur_block == 0x25ea8;
        word(2, CPU.d[2] - (green ? 32 : 2));
        word(1, add16(CPU.d[1], CPU.d[2]));
        return green ? resume(16, 0x25eae) : resume(12, 0x25eba);
    }
    case 0x25eae:
        move_word(2, CPU.d[0] & 14);
        return resume(26, CPU.z ? 0x25eba : 0x25eb6);
    case 0x25eba:
        m68k_write16(CPU.a[0], CPU.d[1]);
        CPU.a[0] += 2;
        flags_logic16(CPU.d[1]);
        return resume(18, dbra_word(6) ? 0x25e92 : 0x25ec0);
    case 0x25ec0: return resume(10, dbra_word(7) ? 0x25e18 : 0x25ec4);
    case 0x25ec4:
        restore_regs(0, 7, 1, 6);
        return return_to_caller(140);
    default: abort();
    }
}

/* Full entry rebuilds the territory and portrait. A repeated briefing
 * reuses them and starts with the two streams of animation frames. */
static uint32_t start_briefing(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x25eca: case 0x260e8:
        if (pc == 0x25eca) {
            m68k_write16(FREEZE, 0);
            m68k_write16(0xffb3b2, 0);
            m68k_write16(0xffb3b0, 0);
        }
        CPU.a[0] = sx16(CPU.a[7]);
        push_word(m68k_read16(TIMER));
        push_word(m68k_read16(ART));
        m68k_write8(ART, 0);
        m68k_write16(0xfff3b2, -1);
        flags_logic16(-1);
        save_regs(0, 7, 0, 6);
        CPU.a[6] = CPU.a[0];
        return pc == 0x25eca ? call(284, 0x4372, 0x25efe) : resume(218, 0x26004);
    case 0x25efe:
        m68k_write16(TIMER, 3);
        flags_logic16(3);
        return call(40, 0xa8c, 0x25f08);
    case 0x25f08:
        m68k_write32(HANDLER, 0);
        flags_logic32(0);
        return call(42, 0x4e8, 0x25f10);
    case 0x25f10: return call(18, 0x24426, 0x25f14);
    case 0x25f14:
        CPU.a[0] = BUFFER;
        move_word(0, 0x2edf);
        return resume(28, 0x25f1e);
    case 0x25f1e: case 0x260b2:
        m68k_write32(CPU.a[0], 0);
        CPU.a[0] += 4;
        flags_logic32(0);
        return resume(24, dbra_word(0) ? pc : pc + 6);
    case 0x25f80: return call(18, 0x23fa0, 0x25f84);
    case 0x25f84: return load(0x9cf20, BUFFER, 0x1000, 72, 0x25f98);
    case 0x25f98: {
        word(7, house_index());
        uint32_t entry = m68k_read32(0x96048 + sx16(CPU.d[7])) +
                         sx16(m68k_read16(CPU.a[6] + 4)*8);
        m68k_write32(0xfff3b6, m68k_read32(entry));
        m68k_write16(SELECTED, m68k_read16(entry + 6));
        return upload(BUFFER + sx16(m68k_read16(entry + 4)), 0xe0000090, 288, 0x25fda);
    }
    case 0x25fda: case 0x25ff8: case 0x26000: return call(24, 0xfe4, pc + 4);
    case 0x25fde: return call(18, 0x245ee, 0x25fe2);
    case 0x25fe2: return upload(SAT, 0xc0000140, 72, 0x25ff8);
    case 0x25ffc: return call(18, 0x2596c, 0x26000);
    case 0x26004:
        word(7, house_index());
        return load(m68k_read32(0x2593c + sx16(CPU.d[7])), 0xff1000, 0xfa0, 110, 0x26024);
    case 0x26024:
        return load(m68k_read32(0x25948 + sx16(CPU.d[7])), 0xff1b40, 0x2710, 86, 0x2603a);
    case 0x2603a:
        CPU.cycles += 110;
        set_sr(0x2700);
        m68k_write32(HANDLER, 0x24724);
        set_sr(0x2000);
        CPU.a[0] = PALETTE;
        CPU.a[1] = 0xa2d76;
        cmp16(m68k_read16(CPU.a[6] + 4), 8);
        return CPU.z ? 0x2605e : 0x26064;
    case 0x2605e:
        CPU.a[1] = 0xa2df6;
        return resume(20, 0x26064);
    case 0x26064:
        move_word(0, 15);
        return resume(8, 0x26068);
    case 0x26068: case 0x26098: {
        uint32_t colors = m68k_read32(CPU.a[1]);
        CPU.a[1] += 4;
        m68k_write32(CPU.a[0], colors);
        CPU.a[0] += 4;
        flags_logic32(colors);
        return resume(30, dbra_word(0) ? pc : pc + 6);
    }
    case 0x2606e:
        CPU.a[0] = PALETTE;
        move_word(0, 31);
        return resume(28, 0x26078);
    case 0x26078: {
        uint16_t color = lsr16(m68k_read16(CPU.a[0]), 1);
        m68k_write16(CPU.a[0], color);
        m68k_write16(CPU.a[0], color & 0x666);
        CPU.a[0] += 2;
        flags_logic16(color & 0x666);
        return resume(40, dbra_word(0) ? 0x26078 : 0x26082);
    }
    case 0x26082:
        CPU.a[1] = 0xa2c36 + sx16(m68k_read16(PLAYER_HOUSE)*128);
        CPU.d[0] = m68k_read16(PLAYER_HOUSE)*128u;
        move_word(0, 15);
        return resume(126, 0x26098);
    case 0x2609e:
        CPU.a[0] = PALETTE;
        return call(44, 0xa8a, 0x260a8);
    case 0x260a8:
        CPU.a[0] = 0xff3e80;
        move_word(0, 50);
        return resume(28, 0x260b2);
    case 0x260b8:
        m68k_write8(ART, 0xf0);
        push_long(m68k_read32(CPU.a[6] + 6));
        push_long(0xff3e80);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(114, 0x1f9d6, 0x260d4);
    case 0x260d4: case 0x264b8: case 0x264e8:
        if (pc == 0x260d4) CPU.a[7] += 10;
        restore_regs(0, 7, 0, 6);
        if (pc != 0x264e8) {
            m68k_write16(ART, m68k_read16(CPU.a[7]));
            CPU.a[7] += 2;
        }
        m68k_write16(TIMER, m68k_read16(CPU.a[7]));
        flags_logic16(m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        return return_to_caller(pc == 0x260d4 ? 196 : pc == 0x264b8 ? 180 : 164);
    case 0x264c6:
        push_word(m68k_read16(TIMER));
        save_regs(0, 7, 0, 6);
        m68k_write16(TIMER, 3);
        flags_logic16(3);
        return call(190, 0xa8c, 0x264d8);
    case 0x264d8:
        CPU.cycles += 52;
        set_sr(0x2700);
        m68k_write32(HANDLER, 0);
        set_sr(0x2000);
        return call(0, 0x24484, 0x264e8);
    default: abort();
    }
}

native_fn briefing_lookup(uint32_t pc) {
    if (pc >= 0x2596c && pc <= 0x25af8) return portrait;
    if (pc >= 0x25afe && pc <= 0x25bb2) return text_line;
    if (pc >= 0x25bb4 && pc <= 0x25da6) return choice;
    if (pc >= 0x25dae && pc <= 0x25ec4) return slide_out;
    if ((pc >= 0x25eca && pc <= 0x260e8) || (pc >= 0x264b8 && pc <= 0x264e8))
        return start_briefing;
    return NULL;
}
