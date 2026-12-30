/* Palette operations, text sprites, and the Yes/No prompt shared by
 * the title and in-game menus. */
#include "unit_internal.h"
#include "menus.h"

enum { DATA = 0xc00000, CTRL = 0xc00004, X = 0xffdbf0, Y = X+2, SPRITE = X+6,
       DY = X+8, DX = X+10, ROW = X+12, LIST = 0xfffff5b0, BOX = 0xffdcac };

static void cram(uint32_t cmd, unsigned reg) {
    set_sr(0x2700);
    m68k_write16(CTRL, 0x8f02);
    m68k_write32(CTRL, cmd);
    if (cmd & 0x80000000) m68k_write16(DATA, CPU.d[reg]);
    else word(reg, m68k_read16(DATA) & 0xeee);
    set_sr(0x2000);
}

static uint32_t palette(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2208a: {
        CPU.cycles += 238;
        save_regs(2, 5, 1, 0);
        uint32_t args = CPU.a[7] + 20;
        uint16_t start = m68k_read16(args + 2);
        word(2, m68k_read16(args + 4));
        word(3, CPU.d[2] - start - 1);
        word(0, 32 * m68k_read16(args) + 2 * start);
        CPU.d[1] = (CPU.d[0] << 16) | 32;
        cram(CPU.d[1], 4);
        flags_logic16(CPU.d[4]);
        return 0x220d2;
    }
    case 0x220d2:
        CPU.cycles += 254;
        word(0, CPU.d[0] + 2);
        CPU.d[1] = (CPU.d[0] << 16) | 32;
        cram(CPU.d[1], 5);
        CPU.d[1] = ((CPU.d[0] - 2) << 16) | 0xc0000000;
        cram(CPU.d[1], 5);
        return dbra_word(3) ? 0x220d2 : 0x2212e;
    case 0x2212e:
        CPU.cycles += 168;
        CPU.d[1] = (CPU.d[0] << 16) | 0xc0000000;
        cram(CPU.d[1], 4);
        restore_regs(2, 5, 1, 0);
        return restore();
    case 0x2221e:
        save_regs(2, 3, 1, 0);
        return call(52, 0xfd4, 0x22226);
    case 0x22226:
        CPU.a[0] = sx16(0xe2b4);
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(24, 0x2222c);
    case 0x2222c:
        word(2, m68k_read16(CPU.a[0]));
        move_word(0, CPU.d[2] & 0xe00);
        return resume(34, CPU.z ? 0x2223a : 0x22238);
    case 0x22238: case 0x22244: case 0x2224e: {
        unsigned i = pc == 0x22238 ? 0 : pc == 0x22244 ? 1 : 2;
        word(i, lsr16(CPU.d[i], 1));
        return resume(14, pc + 2);
    }
    case 0x2223a:
        move_word(1, CPU.d[2] & 0xe0);
        return resume(26, CPU.z ? 0x22246 : 0x22244);
    case 0x22246:
        move_word(2, CPU.d[2] & 14);
        return resume(22, CPU.z ? 0x22250 : 0x2224e);
    case 0x22250:
        CPU.cycles += 166;
        word(2, (CPU.d[0] | CPU.d[1] | CPU.d[2]) & 0xeee);
        m68k_write16(CPU.a[0], CPU.d[2]);
        CPU.a[0] += 2;
        CPU.d[0] = (CPU.d[3] << 16) | 0xc0000000;
        cram(CPU.d[0], 2);
        word(3, add16(CPU.d[3], 2));
        cmp16(CPU.d[3], 128);
        return CPU.z ? 0x2228a : 0x2222c;
    case 0x2228a:
        restore_regs(2, 3, 1, 0);
        return return_to_caller(44);
    default: abort();
    }
}

static void attach(uint16_t x, uint16_t y) {
    m68k_write16(CPU.a[2] + 4, CPU.a[0]);
    m68k_write8(CPU.a[0] + 7, m68k_read8(CPU.a[0] + 7) | 64);
    m68k_write16(CPU.a[2], x);
    m68k_write16(CPU.a[2] + 2, y);
    flags_logic16(y);
}

static uint32_t glyph(unsigned tile, unsigned cycles, uint32_t back) {
    CPU.a[0] = CPU.a[2] + 32*tile;
    CPU.d[1] = (CPU.d[2] << 16) | 16;
    result(2);
    return call(cycles, 0x38e, back);
}

static uint32_t text(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2215c: case 0x221ec:
        push_long(CPU.a[2]);
        return call(32, 0x221d8, pc == 0x2215c ? 0x22162 : 0x221f0);
    case 0x22162: case 0x221f0: case 0x222e6:
        CPU.a[2] = pc == 0x222e6 ? BOX : 0xffd70c;
        CPU.a[0] = pc == 0x22162 ? 0x2252c : pc == 0x221f0 ? 0x2278c : 0x2261e;
        CPU.a[1] = LIST;
        CPU.d[0] = CPU.a[2];
        CPU.d[1] = 0;
        flags_logic32(0);
        return call(84, 0x1000, pc + 24);
    case 0x2217a: case 0x22208:
        attach(0, 0);
        CPU.d[0] = 0;
        CPU.a[2] = restore();
        return return_to_caller(88);
    case 0x22190:
        save_regs(3, 3, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        word(3, m68k_read16(CPU.a[7] + 20));
        CPU.a[3] = 0x50c2c;
        flags_logic16(m68k_read16(CPU.a[7] + 22));
        return resume(106, CPU.z ? 0x221aa : 0x221b0);
    case 0x221aa:
        CPU.a[3] = 0x51c2c;
        return resume(20, 0x221b0);
    case 0x221b0:
        CPU.d[0] = m68k_read8(CPU.a[2]++);
        flags_logic8(CPU.d[0]);
        return resume(26, CPU.z ? 0x221d2 : 0x221b8);
    case 0x221b8:
        CPU.a[0] = CPU.a[3] + lsl32(CPU.d[0], 5);
        CPU.d[1] = (CPU.d[3] << 16) | 16;
        result(2);
        return call(76, 0x38e, 0x221cc);
    case 0x221cc:
        word(3, add16(CPU.d[3], 32));
        return resume(22, 0x221b0);
    case 0x221d2:
        restore_regs(3, 3, 2, 3);
        return return_to_caller(52);
    case 0x221d8:
        CPU.a[0] = 0;
        word(0, 0x301);
        CPU.d[1] = 0x80000900;
        flags_logic16(CPU.d[1]);
        return resume(52, 0x38e);
    case 0x22290:
        save_regs(2, 7, 2, 6);
        CPU.a[0] = sx16(m68k_read16(SPRITE));
        CPU.a[1] = LIST;
        return call(148, 0x1360, 0x222a2);
    case 0x222fe:
        attach(100, 112);
        return call(78, 0x223e8, 0x22316);
    case 0x2232e:
        save_regs(2, 7, 2, 6);
        word(2, m68k_read16(CPU.a[7] + 48));
        CPU.a[2] = BOX;
        move_word(0, m68k_read16(BOX + 4));
        return resume(154, CPU.z ? 0x22354 : 0x22344);
    case 0x22344:
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = LIST;
        return call(36, 0x1360, 0x2234e);
    case 0x2234e:
        m68k_write16(CPU.a[2] + 4, 0);
        flags_logic16(0);
        return resume(16, 0x22354);
    case 0x22354:
        CPU.a[0] = sx16(m68k_read16(SPRITE));
        CPU.a[1] = LIST;
        return call(48, 0x1360, 0x22362);
    case 0x22362:
        flags_logic16(CPU.d[2]);
        return resume(14, CPU.z ? 0x223d0 : 0x22368);
    case 0x2239c:
        m68k_write16(DY, 0);
        m68k_write16(X, 12);
        word(0, 36);
        move_word(2, m68k_read16(ROW));
        return resume(70, CPU.z ? 0x223ca : 0x223b8);
    case 0x223b8:
        CPU.a[0] = 0x21cf8;
        word(2, sub16(CPU.d[2], 1));
        return resume(24, 0x223be);
    case 0x223be:
        word(1, 2 * CPU.d[2]);
        word(0, add16(CPU.d[0], m68k_read16(CPU.a[0] + sx16(CPU.d[1]))));
        return resume(32, dbra_word(2) ? 0x223be : 0x223ca);
    case 0x223ca:
        m68k_write16(Y, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(16, 0x223d0);
    case 0x223e8:
        save_regs(2, 7, 2, 6);
        CPU.a[2] = 0x42cfa;
        word(2, 0x8900);
        return glyph(9, 192, 0x2240a);
    case 0x2240a:
        word(2, add16(CPU.d[2], 32));
        return glyph(11, 76, 0x22422);
    case 0x22422:
        word(2, add16(CPU.d[2], 32));
        move_word(3, 3);
        return resume(20, 0x2242a);
    case 0x2242a: return glyph(10, 64, 0x2243e);
    case 0x2243e:
        word(2, add16(CPU.d[2], 32));
        return resume(22, dbra_word(3) ? 0x2242a : 0x22446);
    case 0x22446:
        restore_regs(2, 7, 2, 6);
        return return_to_caller(116);
    default: abort();
    }
}

static uint32_t selection(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2244c:
        flags_logic16(m68k_read16(DX));
        return resume(26, CPU.z ? 0x22456 : 0x224da);
    case 0x22456:
        word(0, m68k_read16(CPU.a[7] + 4));
        cmp8(CPU.d[0], 'L');
        return resume(34, CPU.z ? 0x22462 : 0x2247a);
    case 0x22462:
        cmp16(m68k_read16(X), 112);
        return resume(34, cond_le() ? 0x224da : 0x2246e);
    case 0x2246e: case 0x2248e:
        m68k_write16(DX, pc == 0x2246e ? -68 : 68);
        flags_logic16(m68k_read16(DX));
        return resume(pc == 0x2246e ? 30 : 20, 0x22496);
    case 0x2247a:
        cmp8(CPU.d[0], 'R');
        return resume(22, CPU.z ? 0x22482 : 0x2249a);
    case 0x22482:
        cmp16(m68k_read16(X), 180);
        return resume(34, cond_ge() ? 0x224da : 0x2248e);
    case 0x22496: return resume(10, 0x224da);
    case 0x2249a: case 0x224a2: case 0x224aa:
        cmp8(CPU.d[0], 'A' + (pc - 0x2249a) / 8);
        return resume(22, CPU.z ? 0x224b2 : pc == 0x224aa ? 0x224da : pc + 8);
    case 0x224b2:
        push_long(40);
        return call(50, 0x2ddae, 0x224be);
    case 0x224be:
        CPU.a[7] += 4;
        CPU.d[0] = 'A';
        word(1, m68k_read16(X));
        cmp16(CPU.d[1], 112);
        return resume(70, CPU.z ? 0x224d8 : 0x224d4);
    case 0x224d4:
        byte(0, 'B');
        flags_logic8('B');
        return resume(8, 0x224d8);
    case 0x224d8: return return_to_caller(16);
    case 0x224da:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

static uint32_t confirm(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x21a58:
        save_regs(3, 7, 1, 0);
        CPU.d[3] = CPU.d[4] = CPU.d[5] = CPU.d[6] = 0;
        flags_logic32(0);
        return call(100, 0x2221e, 0x21a6a);
    case 0x21a6a:
        save(0x8828c);
        CPU.d[0] = 8;
        push_word(8);
        push_word(8);
        push_word(1);
        return call(98, 0x44c0, 0x21a80);
    case 0x21a80:
        CPU.a[7] += 10;
        push_word(0x666);
        push_word(1);
        push_word(3);
        return call(86, 0x1fe14, 0x21a96);
    case 0x21a96: case 0x21aaa: case 0x21abe: {
        unsigned line = (pc - 0x21a96) / 20;
        CPU.a[7] += line ? 8 : 6;
        push_word(0);
        push_word(0x89c0 + 416*line);
        save(0x21a2e + 14*line);
        return call(96, 0x22190, pc + 20);
    }
    case 0x21ad2:
        menus_open(MENU_CONFIRM);
        CPU.a[7] += 8;
        return call(44, 0x22290, 0x21ada);
    case 0x21ada: return resume(10, 0x21b58);
    case 0x21adc: return call(28, 0x4d46, 0x21ae2);
    case 0x21ae2:
        CPU.d[0] = menus_input(MENU_CONFIRM, CPU.d[0]);
        push_word(CPU.d[0]);
        return call(38, 0x2244c, 0x21aea);
    case 0x21aea:
        CPU.a[7] += 2;
        word(7, CPU.d[0]);
        CPU.d[0] = (uint16_t)CPU.d[7];
        cmp32(CPU.d[0], 'A');
        return resume(64, CPU.z ? 0x21b04 : 0x21afa);
    case 0x21afa:
        cmp32(CPU.d[0], 'B');
        return resume(32, CPU.z ? 0x21b0a : 0x21b02);
    case 0x21b02: return resume(10, 0x21b0e);
    case 0x21b04: case 0x21b0a:
        CPU.d[3] = pc == 0x21b04;
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(pc == 0x21b04 ? 22 : 16, 0x21b0e);
    case 0x21b0e:
        cmp16(CPU.d[6], 6);
        return resume(22, cond_ls() ? 0x21b50 : 0x21b14);
    case 0x21b14:
        CPU.d[6] = 0;
        flags_logic16(CPU.d[5]);
        return resume(22, CPU.z ? 0x21b36 : 0x21b1a);
    case 0x21b1a: case 0x21b36:
        push_word(pc == 0x21b1a ? 0xeee : 0x666);
        push_word(1);
        push_word(3);
        return call(70, 0x4208, pc + 18);
    case 0x21b2c: case 0x21b48:
        CPU.a[7] += 6;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x21b50 : pc + 6);
    case 0x21b32: case 0x21b4e:
        CPU.d[5] = pc == 0x21b4e;
        flags_logic32(CPU.d[5]);
        return resume(pc == 0x21b32 ? 18 : 8, 0x21b50);
    case 0x21b50:
        word(6, add16(CPU.d[6], 1));
        return call(36, 0x224de, 0x21b58);
    case 0x21b58:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x21adc : 0x21b5c);
    case 0x21b5c:
        menus_close();
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x21b60 : 0x21b64);
    case 0x21b60: case 0x21b64:
        result(pc == 0x21b60);
        return resume(pc == 0x21b60 ? 18 : 8, 0x21b66);
    case 0x21b66:
        push_word(CPU.d[0]);
        return call(38, 0x2232e, 0x21b6e);
    case 0x21b6e:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[3]);
        return resume(30, CPU.z ? 0x21b74 : 0x21b82);
    case 0x21b74:
        save(0x8820c);
        return call(56, 0x43ce, 0x21b80);
    case 0x21b80:
        CPU.a[7] += 4;
        return resume(16, 0x21b82);
    case 0x21b82:
        move_word(0, CPU.d[3]);
        restore_regs(3, 7, 1, 0);
        return return_to_caller(72);
    default: abort();
    }
}

native_fn options_dialog_lookup(uint32_t pc) {
    if (pc >= 0x21a58 && pc <= 0x21b82) return confirm;
    if ((pc >= 0x2208a && pc <= 0x2212e) || (pc >= 0x2221e && pc <= 0x2228a))
        return palette;
    if (pc >= 0x2244c && pc <= 0x224da) return selection;
    if (pc >= 0x2215c && pc <= 0x22446) return text;
    return NULL;
}
