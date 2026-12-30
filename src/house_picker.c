/* The three crest positions are 88 pixels apart. Movement updates
 * the sprite by four pixels per frame and changes its colour every
 * eight ticks. A button is accepted only at an exact crest position. */
#include "unit_internal.h"
#include "menus.h"

enum { POSITION_X = 0xffbef8, PHASE = 0xffbf00, DISTANCE = 0xffbf02 };

static uint32_t animate(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x4808:
        push_long(CPU.d[2]);
        move_word(0, m68k_read16(DISTANCE));
        return resume(40, CPU.z ? 0x4864 : 0x4812);
    case 0x4812: return resume(10, cond_gt() ? 0x483a : 0x4814);
    case 0x4814: case 0x483a: {
        bool left = pc == 0x4814;
        word(0, left ? CPU.d[0] + 4 : CPU.d[0] - 4);
        uint16_t x = m68k_read16(POSITION_X);
        m68k_write16(POSITION_X, left ? sub16(x, 4) : add16(x, 4));
        flags_logic16(CPU.d[0]);
        return resume(42, CPU.z ? pc + 14 : 0x485e);
    }
    case 0x4822: case 0x4848:
        save_regs(0, 7, 0, 6);
        push_long(25);
        return call(182, 0x2ddae, pc + 16);
    case 0x4832: case 0x4858:
        CPU.a[7] += 4;
        restore_regs(0, 7, 0, 6);
        return resume(pc == 0x4832 ? 158 : 148, 0x485e);
    case 0x485e:
        m68k_write16(DISTANCE, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(16, 0x4864);
    case 0x4864:
        CPU.a[0] = sx16(m68k_read16(0xfff3ac));
        return call(36, 0x1088, 0x486c);
    case 0x486c: {
        uint16_t phase = m68k_read16(PHASE) + 1;
        m68k_write16(PHASE, phase);
        unsigned shade = 1 + ((phase & 31) >> 3);
        word(0, add16(shade, shade*16));
        CPU.a[0] = 0x64246;
        CPU.a[1] = 0xff0000;
        move_word(1, 255);
        return resume(140, 0x4896);
    }
    case 0x4896:
        byte(2, m68k_read8(CPU.a[0]++));
        flags_logic8(CPU.d[2]);
        return resume(18, CPU.z ? 0x489c : 0x489a);
    case 0x489a:
        byte(2, CPU.d[0]);
        flags_logic8(CPU.d[2]);
        return resume(4, 0x489c);
    case 0x489c:
        m68k_write8(CPU.a[1]++, CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(18, dbra_word(1) ? 0x4896 : 0x48a2);
    case 0x48a2:
        CPU.a[0] = 0xff0000;
        CPU.d[0] = 2;
        CPU.d[1] = 0xf7800080;
        flags_logic32(CPU.d[1]);
        return call(64, 0x38e, 0x48b4);
    case 0x48b4: return call(24, 0xfe4, 0x48b8);
    case 0x48b8:
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return return_to_caller(28);
    default: abort();
    }
}

static uint32_t cursor(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x48bc:
        CPU.a[0] = sx16(0xe6a8);
        CPU.a[1] = sx16(0xf3a8);
        return call(56, 0x131e, 0x48c8);
    case 0x48c8:
        CPU.cycles += 114;
        m68k_write16(0xc00004, 0x8578);
        CPU.d[0] = (uint32_t)m68k_read16(CPU.a[7] + 4) << 16;
        push_long(CPU.d[0]);
        save(POSITION_X);
        return call(0, 0x950c, 0x48e6);
    case 0x48e6: {
        CPU.a[7] += 8;
        uint8_t state = m68k_read8(CPU.a[0] + 7);
        CPU.z = !(state & 64);
        m68k_write8(CPU.a[0] + 7, state | 64);
        return call(60, 0xfe4, 0x48f2);
    }
    case 0x48f2:
        flags_logic32(m68k_read32(POSITION_X));
        return resume(30, CPU.z ? 0x48fa : 0x4904);
    case 0x48fa:
        m68k_write32(POSITION_X, 0x200088);
        flags_logic32(0x200088);
        return resume(28, 0x4904);
    case 0x4904:
        m68k_write16(DISTANCE, 0);
        m68k_write16(PHASE, 0);
        m68k_write32(0xffdbf0, 0);
        flags_logic32(0);
        CPU.a[0] = sx16(m68k_read16(0xfff3ac));
        return call(90, 0x1088, 0x491e);
    case 0x491e:
        CPU.cycles += 56;
        set_sr(0x2700);
        m68k_write32(0xffe002, 0x4500);
        set_sr(0x2000);
        return restore();
    case 0x4930: return call(24, 0xec0, 0x4934);
    case 0x4934:
        CPU.d[0] = menus_input(MENU_HOUSE, CPU.d[0]);
        m68k_write8(0xffbf2b, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        CPU.z = !(CPU.d[0] & 4);
        return resume(34, CPU.z ? 0x4960 : 0x4940);
    case 0x4940: case 0x4966:
        flags_logic16(m68k_read16(DISTANCE));
        return resume(26, CPU.z ? pc + 8 : 0x49bc);
    case 0x4948:
        cmp16(m68k_read16(POSITION_X), 32);
        return resume(34, cond_le() ? 0x4986 : 0x4952);
    case 0x4952: case 0x4978:
        m68k_write16(DISTANCE, pc == 0x4952 ? -88 : 88);
        move_word(0, pc == 0x4952 ? 0x4c4c : 0x5252);
        return resume(38, 0x49bc);
    case 0x4960:
        CPU.z = !(CPU.d[0] & 8);
        return resume(18, CPU.z ? 0x4986 : 0x4966);
    case 0x496e:
        cmp16(m68k_read16(POSITION_X), 200);
        return resume(34, cond_ge() ? 0x4986 : 0x4978);
    case 0x4986:
        move_word(0, CPU.d[0] & 0x70);
        return resume(22, CPU.z ? 0x49bc : 0x498c);
    case 0x498c: case 0x499c: case 0x49ac:
        cmp16(m68k_read16(POSITION_X), 32 + ((pc - 0x498c) / 16)*88);
        return resume(34, pc + (CPU.z ? 10 : 16));
    case 0x4996: case 0x49a6: case 0x49b6:
        move_word(0, 0x4141 + ((pc - 0x4996) / 16)*0x101);
        return return_to_caller(24);
    case 0x49bc: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t choose(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26b86:
        save_regs(3, 4, 2, 2);
        CPU.a[7] -= 4;
        return call(80, 0x4330, 0x26b92);
    case 0x26b92: return call(28, 0x4304, 0x26b98);
    case 0x26b98:
        CPU.d[3] = UINT32_MAX;
        flags_logic32(CPU.d[3]);
        return call(36, 0x2ddca, 0x26ba0);
    case 0x26ba0: return call(28, 0x4330, 0x26ba6);
    case 0x26ba6: return call(28, 0x4342, 0x26bac);
    case 0x26bac:
        slot_word(27);
        return call(40, 0x48bc, 0x26bb6);
    case 0x26bb6:
        slot_word(28);
        return call(40, 0xa806, 0x26bc0);
    case 0x26bc0: return call(28, 0x2ddd6, 0x26bc6);
    case 0x26bc6:
        slot_word(0);
        return call(40, 0xc7d0e, 0x26bd0);
    case 0x26bd0:
        CPU.a[2] = CPU.a[0];
        return call(32, 0x47f0, 0x26bd8);
    case 0x26bd8:
        menus_open(MENU_HOUSE);
        slot_long(CPU.a[2]);
        return call(40, 0x4320, 0x26be0);
    case 0x26be0: return call(28, 0x4930, 0x26be6);
    case 0x26be6:
        word(0, sx8(CPU.d[0]));
        word(4, CPU.d[0]);
        cmp16(CPU.d[0], 'A');
        return resume(34, CPU.z ? 0x26c00 : 0x26bf2);
    case 0x26bf2: case 0x26bf8:
        cmp16(CPU.d[0], pc == 0x26bf2 ? 'B' : 'C');
        return resume(22, CPU.z ? (pc == 0x26bf2 ? 0x26c04 : 0x26c08) : pc + 6);
    case 0x26bfe: return resume(10, 0x26c0c);
    case 0x26c00: case 0x26c04: case 0x26c08:
        CPU.d[3] = pc == 0x26c00 ? 1 : pc == 0x26c04 ? 2 : 0;
        flags_logic32(CPU.d[3]);
        return resume(18, 0x26c0e);
    case 0x26c0c:
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(8, 0x26c0e);
    case 0x26c0e: return call(28, 0x4808, 0x26c14);
    case 0x26c14:
        cmp16(CPU.d[3], -1);
        return resume(22, CPU.z ? 0x26be0 : 0x26c1a);
    case 0x26c1a:
        menus_close();
        slot_word(38);
        return call(40, 0xa7d8, 0x26c24);
    case 0x26c24:
        m68k_write16(0xffc050, 0);
        flags_logic16(0);
        return call(48, 0x47e8, 0x26c32);
    case 0x26c32:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x26b98 : 0x26c38);
    case 0x26c38:
        slot_word(CPU.d[3]);
        return call(36, 0x1f342, 0x26c40);
    case 0x26c40:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x26b98 : 0x26c46);
    case 0x26c46:
        m68k_write8(0xffc194, 1);
        move_word(0, CPU.d[3]);
        CPU.a[7] += 4;
        restore_regs(3, 4, 2, 2);
        return return_to_caller(92);
    default: abort();
    }
}

native_fn house_picker_lookup(uint32_t pc) {
    if (pc >= 0x4808 && pc <= 0x48b8) return animate;
    if (pc >= 0x48bc && pc <= 0x49bc) return cursor;
    if (pc >= 0x26b86 && pc <= 0x26c46) return choose;
    return NULL;
}
