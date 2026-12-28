/* PAL level 6 handler. The callback at $FFE002 is changed by the
 * active screen. VBlank can enter any of these through the scheduler. */
#include "unit_internal.h"

static uint32_t level_six(void) {
    switch (m68k_cur_block) {
    case 0x17f4:
        for (int i = 6; i >= 0; --i) save(CPU.a[i]);
        for (int i = 7; i >= 0; --i) save(CPU.d[i]);
        set_sr(get_sr() | 0x700);
        CPU.a[5] = 0xc00004;
        CPU.a[6] = 0xc00000;
        flags_logic8(m68k_read8(0xffe2b2));
        return resume(190, CPU.z ? 0x1812 : 0x180e);
    case 0x180e: return call(24, 0x82e, 0x1812);
    case 0x1812:
        result(m68k_read32(0xffe002));
        return resume(26, CPU.z ? 0x181c : 0x1818);
    case 0x1818:
        CPU.a[0] = CPU.d[0];
        return call(24, CPU.a[0], 0x181c);
    case 0x181c:
        m68k_write16(0xffe006, add16(m68k_read16(0xffe006), 1));
        m68k_write32(0xffe01a, add32(m68k_read32(0xffe01a), 1));
        flags_logic8(m68k_read8(0xffe426));
        return resume(66, CPU.z ? 0x182e : 0x182a);
    case 0x182a:
        m68k_write8(0xffe426, sub8(m68k_read8(0xffe426), 1));
        return resume(16, 0x182e);
    case 0x182e:
        CPU.a[2] = 0xfffff801;
        byte(2, m68k_read8(0xfff800));
        flags_logic8(CPU.d[2]);
        return resume(34, cond_le() ? 0x1856 : 0x1836);
    case 0x1836:
        word(2, CPU.d[2] & 3);
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(20, 0x183c);
    case 0x183c:
        byte(3, m68k_read8(CPU.a[2]++));
        cmp16(CPU.d[3], 20);
        return resume(30, cond_lt() ? 0x1852 : 0x1844);
    case 0x1844:
        cmp16(CPU.d[3], 60);
        return resume(22, cond_gt() ? 0x1852 : 0x184a);
    case 0x184a:
        push_long(CPU.d[3]);
        return call(38, 0x1664, 0x1850);
    case 0x1850:
        CPU.a[7] += 4;
        return resume(16, 0x1852);
    case 0x1852:
        byte(2, sub8(CPU.d[2], 1));
        return resume(18, cond_gt() ? 0x183c : 0x1856);
    case 0x1856:
        m68k_write32(0xfff800, 0);
        flags_logic32(0);
        for (int i = 0; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 0; i <= 6; ++i) CPU.a[i] = restore();
        /* Match the generated RTE order. This cartridge returns to
         * supervisor code, so A7 stays on the exception stack. */
        set_sr(m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        return return_to_caller(170);
    default: abort();
    }
}

/* $EC0 strobes both controllers unless a host callback is installed.
 * The high byte of each pair contains newly pressed bits after masking,
 * the low byte contains the current buttons. */
static uint32_t controllers(void) {
    switch (m68k_cur_block) {
    case 0xec0:
        flags_logic8(m68k_read8(0xffe41f));
        return resume(22, CPU.z ? 0xec8 : 0xf44);
    case 0xec8:
        result(0);
        CPU.a[0] = 0xa10003;
        CPU.a[1] = 0xffffe41a;
        return call(62, 0xee2, 0xed8);
    case 0xed8:
        CPU.a[0] = 0xa10005;
        CPU.a[1] = 0xffffe41c;
        return resume(36, 0xee2);
    case 0xee2:
        CPU.cycles += 96;
        save(CPU.d[2]);
        byte(1, ~(m68k_read8(CPU.a[1] + 1) & m68k_read8(0xffe41e)));
        byte(2, CPU.d[1]);
        flags_logic8(CPU.d[2]);
        mask_interrupts();
        m68k_write16(0xa11100, 0x100);
        flags_logic16(0x100);
        return 0xf00;
    case 0xf00:
        CPU.cycles += 30;
        CPU.z = !(m68k_read8(0xa11100) & 1);
        return CPU.z ? 0xf0a : 0xf00;
    case 0xf0a: {
        CPU.cycles += 186;
        uint32_t port = CPU.a[0];
        m68k_write8(port, 0);
        uint8_t high = (m68k_read8(port) << 2) & 0xc0;
        m68k_write8(port, 64);
        byte(1, m68k_read8(port) & 63);
        byte(0, ~(high | CPU.d[1]));
        m68k_write16(0xa11100, 0);
        restore_sr();
        m68k_write8(CPU.a[1] + 1, CPU.d[0]);
        byte(0, CPU.d[0] & CPU.d[2]);
        m68k_write8(CPU.a[1], CPU.d[0]);
        CPU.d[0] = (CPU.d[0] >> 16) | (CPU.d[0] << 16);
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return restore();
    }
    case 0xf44:
        result(m68k_read32(0xffe422));
        return resume(26, CPU.z ? 0xf52 : 0xf4a);
    case 0xf4a:
        CPU.a[0] = CPU.d[0];
        return call(24, CPU.a[0], 0xf4e);
    case 0xf4e:
        m68k_write32(0xffe41a, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(16, 0xf52);
    case 0xf52: return return_to_caller(16);
    default: abort();
    }
}

enum { CONTROL = 0xc00004, DATA = 0xc00000, SCROLL = 0xffd6fc, TARGET = 0xffd700,
       VELOCITY = 0xffd704, BRAKE = 0xffd708, ACTIVE = 0xffd70a, HOLD = 0xffd70b };

static uint32_t menu_frame(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xf78: {
        CPU.cycles += 118;
        save(CPU.d[2]);
        uint16_t address = CPU.d[0];
        word(0, address & 0x3fff);
        uint32_t command = ((uint32_t)(address & 0x3fff) << 16) | (address >> 14) | CPU.d[1];
        CPU.x = 0;
        flags_logic32(command);
        m68k_write32(CONTROL, command);
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return restore();
    }
    case 0xb540: return call(28, 0x4500, 0xb546);
    case 0xb546:
        m68k_write32(0xffc594, m68k_read32(0xffc594) + 1);
        m68k_write32(0xffc598, m68k_read32(0xffc598) + 1);
        word(0, m68k_read16(0xffd30c));
        word(1, m68k_read16(0xffd30e));
        m68k_write16(0xffd306, m68k_read16(0xffd306) + CPU.d[0]);
        m68k_write16(0xffd308, add16(m68k_read16(0xffd308), CPU.d[1]));
        CPU.a[0] = sx16(m68k_read16(0xfff3ac));
        return resume(156, 0x1088);
    case 0x17b68: case 0x17ba0:
        CPU.cycles += pc == 0x17b68 ? 128 : 120;
        save(CPU.d[2]);
        word(2, m68k_read16(CPU.a[7] + 8) & 0x7ff);
        set_sr(0x2700);
        m68k_write16(CONTROL, 0x8f02);
        word(0, m68k_read16(0xffe026));
        if (pc == 0x17b68) word(0, add16(CPU.d[0], 2));
        CPU.d[1] = 0x40000000;
        flags_logic32(CPU.d[1]);
        return call(0, 0xf78, pc == 0x17b68 ? 0x17b90 : 0x17bc6);
    case 0x17b90: case 0x17bc6:
        CPU.cycles += 60;
        m68k_write16(DATA, CPU.d[2]);
        set_sr(0x2000);
        CPU.d[2] = restore();
        return restore();
    case 0x17bd6:
        m68k_write8(ACTIVE, 1);
        m68k_write8(HOLD, 1);
        m68k_write32(TARGET, (uint32_t)m68k_read16(CPU.a[7] + 4) << 16);
        CPU.d[0] = UINT32_MAX;
        m68k_write32(SCROLL, CPU.d[0]);
        m68k_write16(BRAKE, 0);
        m68k_write32(VELOCITY, 0x8000);
        set_sr(0x2700);
        CPU.a[0] = 0x17c32;
        m68k_write32(0xffe002, CPU.a[0]);
        set_sr(0x2000);
        return return_to_caller(224);
    case 0x17c22:
        set_sr(0x2700);
        CPU.d[0] = 0;
        m68k_write32(0xffe002, 0);
        set_sr(0x2000);
        return return_to_caller(56);
    default: abort();
    }
}

static uint32_t scroll_frame(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x17c32:
        save(CPU.d[3]);
        save(CPU.d[2]);
        CPU.d[2] = m68k_read32(VELOCITY);
        CPU.d[3] = m68k_read32(SCROLL);
        flags_logic8(m68k_read8(ACTIVE));
        return resume(94, CPU.z ? 0x17c8a : 0x17c4c);
    case 0x17c4c:
        CPU.d[0] = (CPU.d[3] >> 16) | (CPU.d[3] << 16);
        cmp16(CPU.d[0], 0xfec0);
        return resume(30, cond_ge() ? 0x17c8a : 0x17c58);
    case 0x17c58:
        flags_logic8(m68k_read8(HOLD));
        return resume(26, CPU.z ? 0x17c62 : 0x17c82);
    case 0x17c62:
        m68k_write8(ACTIVE, 0);
        m68k_write16(BRAKE, 0xffff);
        CPU.d[2] = 0x58800;
        m68k_write32(VELOCITY, CPU.d[2]);
        flags_logic32(CPU.d[2]);
        return resume(82, 0x17c8a);
    case 0x17c82:
        CPU.d[3] = UINT32_MAX;
        m68k_write32(SCROLL, CPU.d[3]);
        flags_logic32(CPU.d[3]);
        return resume(28, 0x17c8a);
    case 0x17c8a:
        push_word(CPU.d[3] >> 16);
        flags_logic32(CPU.d[3]);
        return call(36, 0x17b68, 0x17c94);
    case 0x17c94:
        CPU.a[7] += 2;
        flags_logic16(m68k_read16(BRAKE));
        return resume(42, CPU.z ? 0x17ca0 : 0x17cc0);
    case 0x17ca0: case 0x17cc0:
        CPU.d[2] = pc == 0x17ca0 ? add32(CPU.d[2], 2048) : sub32(CPU.d[2], 2048);
        cmp32(CPU.d[2], 0x30000);
        if (pc == 0x17ca0) return resume(56, cond_lt() ? 0x17cba : 0x17cb0);
        return resume(56, cond_lt() ? 0x17cda : 0x17cd0);
    case 0x17cb0: case 0x17cd0: case 0x17ce4:
        CPU.d[3] = sub32(CPU.d[3], pc == 0x17ce4 ? 0x8000 : 0x30000);
        return resume(34, pc == 0x17cb0 ? 0x17cbc : 0x17cf0);
    case 0x17cba: case 0x17cee:
        CPU.d[3] = sub32(CPU.d[3], CPU.d[2]);
        return resume(8, pc + 2);
    case 0x17cbc: return resume(10, 0x17d04);
    case 0x17cda:
        cmp32(CPU.d[2], 0x8000);
        return resume(32, cond_gt() ? 0x17cee : 0x17ce4);
    case 0x17cf0:
        CPU.d[0] = m68k_read32(TARGET);
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(36, cond_gt() ? 0x17d04 : 0x17cfc);
    case 0x17cfc:
        CPU.d[2] = 0x8000;
        CPU.d[3] = CPU.d[0];
        flags_logic32(CPU.d[3]);
        return resume(16, 0x17d04);
    case 0x17d04:
        m68k_write32(VELOCITY, CPU.d[2]);
        m68k_write32(SCROLL, CPU.d[3]);
        flags_logic32(CPU.d[3]);
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

native_fn vblank_lookup(uint32_t pc) {
    if (pc >= 0xec0 && pc <= 0xf52) return controllers;
    if (pc == 0xf78 || pc == 0xb540 || pc == 0xb546 ||
        (pc >= 0x17b68 && pc <= 0x17c22)) return menu_frame;
    if (pc >= 0x17c32 && pc <= 0x17d04) return scroll_frame;
    if (pc >= 0x17f4 && pc <= 0x1856) return level_six;
    return NULL;
}
