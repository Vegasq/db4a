/* Tutorial pointer and two-line caption. Both use the same sprite
 * list. Keep the masked rebuild separate from the VBlank transfer. */
#include "unit_internal.h"

enum { POINTER = 0xffd70c, CAPTION = 0xffdcac, LIST = 0xfffff5b0, GLYPHS = 0x42cfa };

static uint32_t overlay(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x130f0: case 0x131c0:
        CPU.cycles += pc == 0x130f0 ? 56 : 64;
        if (pc == 0x131c0) set_sr(0x2700);
        CPU.a[0] = 0xfffff3b0;
        CPU.a[1] = LIST;
        return call(0, 0x131e, pc == 0x130f0 ? 0x130fc : 0x131d0);
    case 0x130fc:
        CPU.a[0] = 0x13872;
        CPU.a[1] = 0x5960;
        return call(56, 0xcd8, 0x1310c);
    case 0x1310c:
        CPU.a[0] = POINTER;
        CPU.d[0] = 0;
        m68k_write16(POINTER + 4, 0);
        m68k_write8(POINTER + 6, 255);
        flags_logic8(255);
        return return_to_caller(72);
    case 0x13120: case 0x13134:
        CPU.cycles += pc == 0x13120 ? 68 : 56;
        set_sr(0x2700);
        if (pc == 0x13120) {
            CPU.a[0] = 0x13144;
            m68k_write32(0xffe002, CPU.a[0]);
        } else {
            CPU.d[0] = 0;
            m68k_write32(0xffe002, 0);
        }
        set_sr(0x2000);
        return restore();
    case 0x1314a:
        save_regs(2, 4, 2, 2);
        word(4, m68k_read16(CPU.a[7] + 20));
        word(2, m68k_read16(CPU.a[7] + 22));
        word(3, m68k_read16(CPU.a[7] + 24));
        CPU.a[2] = POINTER;
        CPU.d[0] = m68k_read8(POINTER + 6);
        cmp16(CPU.d[4], CPU.d[0]);
        return resume(134, CPU.z ? 0x131a4 : 0x1316c);
    case 0x1316c:
        m68k_write8(CPU.a[2] + 6, CPU.d[4]);
        move_word(0, m68k_read16(CPU.a[2] + 4));
        return resume(34, CPU.z ? 0x13182 : 0x13178);
    case 0x13178: case 0x429da:
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = LIST;
        return call(36, 0x1360, pc + 10);
    case 0x13182: case 0x42992:
        if (pc == 0x13182) {
            word(4, lsl16(CPU.d[4], 3));
            CPU.a[0] = m68k_read32(0x1321a + sx16(CPU.d[4]));
        } else CPU.a[0] = 0x42b48;
        CPU.a[1] = LIST;
        CPU.d[0] = CPU.a[2];
        CPU.d[1] = 0;
        flags_logic32(0);
        return call(pc == 0x13182 ? 96 : 64, 0x1000, pc == 0x13182 ? 0x1319a : 0x429a4);
    case 0x1319a: case 0x429a4: {
        m68k_write16(CPU.a[2] + 4, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        uint8_t flags = m68k_read8(CPU.a[0] + 7);
        CPU.z = !(flags & 64);
        m68k_write8(CPU.a[0] + 7, flags | 64);
        return resume(32, pc + 10);
    }
    case 0x131a4: case 0x429ae: case 0x429e4:
        CPU.cycles += pc == 0x429e4 ? 60 : 64;
        if (pc == 0x429e4) m68k_write16(CPU.a[2] + 4, 0);
        else {
            m68k_write16(CPU.a[2], CPU.d[2]);
            m68k_write16(CPU.a[2] + 2, CPU.d[3]);
        }
        set_sr(0x2700);
        CPU.a[0] = sx16(m68k_read16(LIST));
        return call(0, 0x1088, pc + 18);
    case 0x131b6: case 0x429c0:
        CPU.cycles += pc == 0x131b6 ? 68 : 60;
        set_sr(0x2000);
        restore_regs(2, pc == 0x131b6 ? 4 : 3, 2, 2);
        return restore();
    case 0x131d0:
        CPU.cycles += 90;
        set_sr(0x2000);
        CPU.a[0] = POINTER;
        m68k_write16(POINTER, -1);
        m68k_write16(POINTER + 2, -1);
        m68k_write16(POINTER + 4, 0);
        flags_logic16(0);
        return call(0, 0x13134, 0x131ee);
    case 0x131ee: return call(24, 0xfd4, 0x131f2);
    case 0x131f2: return call(24, 0x13144, 0x131f6);
    case 0x131f6: case 0x13214: return return_to_caller(16);
    case 0x131f8:
        word(0, m68k_read16(CPU.a[7] + 4));
        move_word(1, m68k_read16(CPU.a[7] + 6));
        m68k_write16(POINTER, CPU.d[0]);
        m68k_write16(POINTER + 2, CPU.d[1]);
        CPU.a[0] = sx16(m68k_read16(LIST));
        return call(100, 0x1088, 0x13214);
    case 0x42948:
        CPU.a[0] = CAPTION;
        result(0);
        m68k_write16(CAPTION + 4, 0);
        return return_to_caller(56);
    case 0x42956: case 0x4297c:
        save_regs(2, 3, 2, 2);
        word(2, CPU.d[0]);
        move_word(3, CPU.d[1]);
        if (pc == 0x42956) {
            CPU.a[2] = CPU.a[0];
            return call(66, 0x42ab2, 0x42964);
        }
        CPU.a[2] = CAPTION;
        move_word(0, m68k_read16(CAPTION + 4));
        return resume(86, CPU.z ? 0x42992 : 0x429ae);
    case 0x42964: return call(18, 0x42a4e, 0x42968);
    case 0x42968:
        CPU.a[0] = CPU.a[2];
        return call(22, 0x429fe, 0x4296e);
    case 0x4296e:
        word(0, CPU.d[2]);
        move_word(1, CPU.d[3]);
        return call(26, 0x4297c, 0x42976);
    case 0x42976:
        restore_regs(2, 3, 2, 2);
        return return_to_caller(52);
    case 0x429ca:
        save(CPU.a[2]);
        CPU.a[2] = CAPTION;
        move_word(0, m68k_read16(CAPTION + 4));
        return resume(56, CPU.z ? 0x429fa : 0x429da);
    case 0x429f6:
        CPU.cycles += 8;
        set_sr(0x2000);
        return 0x429fa;
    case 0x429fa:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

static uint32_t glyph(uint32_t src, uint16_t dst, unsigned cycles, uint32_t back) {
    CPU.a[0] = src;
    CPU.d[1] = ((uint32_t)dst << 16) | 16;
    result(2);
    return call(cycles, 0x38e, back);
}

static uint32_t caption(void) {
    switch (m68k_cur_block) {
    case 0x429fe:
        save_regs(2, 3, 2, 3);
        CPU.a[2] = CPU.a[0];
        CPU.a[3] = GLYPHS;
        move_word(3, 0xcec0);
        return resume(76, 0x42a0e);
    case 0x42a0e:
        result(m68k_read8(CPU.a[2]++));
        flags_logic8(CPU.d[0]);
        return resume(26, CPU.z ? 0x42a48 : 0x42a16);
    case 0x42a16:
        cmp8(CPU.d[0], 10);
        return resume(22, CPU.z ? 0x42a1e : 0x42a24);
    case 0x42a1e:
        move_word(3, 0xd2c0);
        return resume(18, 0x42a0e);
    case 0x42a24:
        word(0, lsl16(m68k_read8(0x42ac8 + sx16(CPU.d[0])), 5));
        return glyph(CPU.a[3] + sx16(CPU.d[0]), CPU.d[3], 108, 0x42a42);
    case 0x42a42:
        word(3, add16(CPU.d[3], 32));
        return resume(22, 0x42a0e);
    case 0x42a48:
        restore_regs(2, 3, 2, 3);
        return return_to_caller(60);
    case 0x42a4e:
        save_regs(0, 7, 0, 6);
        CPU.a[2] = GLYPHS;
        word(2, 0xce00);
        return glyph(CPU.a[2] + 0x120, CPU.d[2], 224, 0x42a70);
    case 0x42a70:
        word(2, add16(CPU.d[2], 32));
        return glyph(CPU.a[2] + 0x160, CPU.d[2], 76, 0x42a88);
    case 0x42a88:
        word(2, add16(CPU.d[2], 32));
        move_word(3, 3);
        return resume(20, 0x42a90);
    case 0x42a90:
        return glyph(CPU.a[2] + 0x140, CPU.d[2], 64, 0x42aa4);
    case 0x42aa4:
        word(2, add16(CPU.d[2], 32));
        return resume(22, dbra_word(3) ? 0x42a90 : 0x42aac);
    case 0x42aac:
        restore_regs(0, 7, 0, 6);
        return return_to_caller(148);
    case 0x42ab2:
        CPU.a[0] = UINT32_MAX;
        word(0, 0x301);
        CPU.d[1] = 0xcec00800;
        flags_logic16(CPU.d[1]);
        return resume(52, 0x38e);
    default: abort();
    }
}

native_fn tutorial_sprite_lookup(uint32_t pc) {
    if ((pc >= 0x130f0 && pc <= 0x13214 && pc != 0x13144) ||
        (pc >= 0x42948 && pc <= 0x429fa)) return overlay;
    if (pc >= 0x429fe && pc <= 0x42ab2) return caption;
    return NULL;
}
