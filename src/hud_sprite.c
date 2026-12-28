/* Portraits and segmented bars for the side panel. Each picture has
 * its own short sprite pointer and last rendered value. */
#include "unit_internal.h"

enum {
    PORTRAIT = 0xffc732, HEALTH = 0xffc736, ICON = 0xffc73c, PROGRESS = 0xffc740,
    LOCK = 0xffc750, LOCKED = 0xffc724, POOL = 0xfffff3a8, IMAGES = 0x60e84
};

static uint32_t sprite(uint32_t address) {
    return sx16(m68k_read16(address));
}

static uint32_t create(uint32_t position, uint32_t descriptor, unsigned attr,
                       unsigned cycles, uint32_t next) {
    CPU.a[1] = POOL;
    CPU.a[0] = descriptor;
    CPU.d[0] = position;
    CPU.d[1] = attr;
    flags_logic32(attr);
    return call(cycles, 0x1000, next);
}

static uint32_t init_panel(void) {
    switch (m68k_cur_block) {
    case 0x9bc8:
        CPU.d[0] = 0x6a806;
        CPU.d[1] = 64;
        flags_logic32(64);
        CPU.a[0] = 0x6a7e6;
        return resume(56, 0x1000);
    case 0x9bda: return create(0x6a800, 0x6a7e6, 64, 72, 0x9bf0);
    case 0x9bf0:
        m68k_write16(0xffc858, CPU.d[0]);
        return create(0x65ccc, 0x65ca6, 192, 92, 0x9c10);
    case 0x9c10:
        m68k_write16(0xffc862, CPU.a[0]);
        m68k_write16(0xffc864, -1);
        m68k_write16(0xffc866, -1);
        result(8);
        return resume(80, 0x13b8);
    case 0x9c2a: return create(0x6a79e, 0x6a790, 192, 76, 0x9c44);
    case 0x9c44:
        m68k_write16(PORTRAIT, CPU.d[0]);
        m68k_write16(PORTRAIT + 2, -1);
        return create(0x6a7b2, 0x6a7a4, 192, 112, 0x9c6c);
    case 0x9c6c:
        m68k_write16(HEALTH, CPU.d[0]);
        return create(0x65b40, 0x65b32, 192, 92, 0x9c8c);
    case 0x9c8c:
        m68k_write16(LOCK, CPU.d[0]);
        return create(0x6a7c6, 0x6a7b8, 192, 92, 0x9cac);
    case 0x9cac:
        m68k_write16(ICON, CPU.d[0]);
        m68k_write16(ICON + 2, -1);
        return create(0x6a7da, 0x6a7cc, 192, 112, 0x9cd4);
    case 0x9cd4:
        m68k_write16(PROGRESS, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return return_to_caller(32);
    default: abort();
    }
}

static uint32_t hide_panel(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x9b80: case 0x9b8a: case 0x9b9e: case 0x9baa: case 0x9bb4:
        CPU.a[0] = sprite(pc == 0x9b80 ? PORTRAIT : pc == 0x9b8a ? HEALTH :
                          pc == 0x9bb4 ? PROGRESS : ICON);
        return call(40, 0x1316, pc + 10);
    case 0x9b94: case 0x9bbe:
        result(UINT32_MAX);
        m68k_write32((pc == 0x9b94 ? HEALTH : PROGRESS) + 2, CPU.d[0]);
        return return_to_caller(44);
    case 0x9ba8: return return_to_caller(16);
    case 0x9cdc: case 0x9cf0: {
        bool visible = pc == 0x9cf0;
        CPU.a[0] = sprite(LOCK);
        uint8_t flags = m68k_read8(CPU.a[0] + 7);
        m68k_write8(CPU.a[0] + 7, visible ? flags & 127 : flags | 128);
        m68k_write16(LOCKED, visible);
        flags_logic16(visible);
        return return_to_caller(visible ? 74 : 68);
    }
    default: abort();
    }
}

/* $98DC and $9942 differ only in the cache, sprite and VRAM destination.
 * Cache the index even for an unsupported picture format. */
static uint32_t picture(void) {
    uint32_t pc = m68k_cur_block;
    bool primary = pc < 0x9942;
    uint32_t base = primary ? PORTRAIT : ICON;
    uint32_t done = primary ? 0x9940 : 0x99a6;
    switch (pc) {
    case 0x98dc: case 0x9942:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(22, cond_le() ? done : pc + 6);
    case 0x98e2: case 0x9948:
        cmp16(CPU.d[0], m68k_read16(base + 2));
        return resume(26, CPU.z ? done - 10 : pc + 8);
    case 0x98ea: case 0x9950:
        m68k_write16(base + 2, CPU.d[0]);
        CPU.d[0] = sx16(CPU.d[0]);
        word(0, lsl16(CPU.d[0], 3));
        CPU.a[1] = IMAGES + CPU.d[0];
        word(0, 0x2000);
        cmp8(m68k_read8(CPU.a[1] + 4), 0xfe);
        return resume(100, CPU.z ? pc + 42 : pc + 30);
    case 0x9908: case 0x996e:
        word(0, 0x6000);
        cmp8(m68k_read8(CPU.a[1] + 4), 0xff);
        return resume(38, CPU.z ? pc + 12 : done);
    case 0x9914: case 0x997a: {
        uint32_t attr = sprite(base) + 6;
        m68k_write16(attr, (m68k_read16(attr) & 0x9fff) | CPU.d[0]);
        CPU.a[0] = m68k_read32(CPU.a[1]);
        CPU.d[1] = primary ? 0xf28000c0 : 0xf4c000c0;
        result(2);
        return call(112, 0x38e, done - 10);
    }
    case 0x9936: case 0x999c:
        CPU.a[0] = sprite(base);
        return resume(32, 0x13e4);
    case 0x9940: case 0x99a6: return return_to_caller(16);
    default: abort();
    }
}

static void save_bar(void) {
    save(CPU.a[2]);
    for (int i = 6; i >= 2; --i) save(CPU.d[i]);
}

/* Convert the fraction to a last pixel index. A nonzero remainder
 * selects the next pixel, so only exact multiples need the decrement.
 * LSL.W wraps before the unsigned divide. */
static uint32_t scale_bar(bool health) {
    word(0, lsl16(CPU.d[0], 5));
    unsigned max = (uint16_t)CPU.d[1], pixels = CPU.d[0];
    if (!max) m68k_div_by_zero();
    else if (pixels / max <= 65535)
        CPU.d[0] = (pixels % max << 16) | (pixels / max);
    CPU.d[1] = (CPU.d[0] >> 16) | (CPU.d[0] << 16);
    flags_logic16(CPU.d[1]);
    return resume(176, (health ? 0x9706 : 0x98a8) - (CPU.z ? 2 : 0));
}

static uint32_t bar_value(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x96c6:
        CPU.d[0] = m68k_read32(CPU.a[7] + 4);
        CPU.a[0] = CPU.d[0];
        CPU.d[1] = (uint16_t)CPU.d[0];
        flags_logic16(CPU.d[1]);
        return resume(42, CPU.z ? 0x9730 : 0x96d4);
    case 0x96d4:
        result(CPU.d[0] >> 16);
        return resume(18, CPU.z ? 0x9730 : 0x96dc);
    case 0x96dc:
        cmp32(CPU.a[0], m68k_read32(HEALTH + 2));
        return resume(32, CPU.z ? 0x9730 : 0x96e4);
    case 0x96e4:
        m68k_write32(HEALTH + 2, CPU.a[0]);
        save_bar();
        CPU.a[2] = 0x9732;
        cmp16(CPU.d[1], CPU.d[0]);
        return resume(110, cond_ge() ? 0x96f8 : 0x96f6);
    case 0x96ac:
        CPU.a[0] = 0x6a7e0;
        CPU.a[1] = 0x33333333;
        return resume(34, 0x9862);
    case 0x96bc:
        CPU.a[0] = 0x6a7e0;
        return resume(22, 0x985c);
    case 0x9856:
        CPU.a[0] = 0x6a7da;
        return resume(12, 0x985c);
    case 0x985c:
        CPU.a[1] = 0x77777777;
        return resume(12, 0x9862);
    case 0x9862:
        CPU.d[1] = m68k_read32(CPU.a[7] + 4);
        CPU.d[0] = (uint16_t)CPU.d[1];
        flags_logic16(CPU.d[0]);
        return resume(38, cond_le() ? 0x9bb4 : 0x986e);
    case 0x986e:
        CPU.d[1] = (CPU.d[1] << 16) | (CPU.d[1] >> 16);
        flags_logic16(CPU.d[1]);
        return resume(18, cond_le() ? 0x98ce : 0x9874);
    case 0x9874:
        cmp32(CPU.d[1], m68k_read32(PROGRESS + 2));
        return resume(32, CPU.z ? 0x98ce : 0x987c);
    case 0x987c:
        m68k_write32(PROGRESS + 2, CPU.d[1]);
        save_bar();
        CPU.d[2] = CPU.a[1];
        CPU.a[1] = sprite(PROGRESS);
        m68k_write32(CPU.a[1], CPU.a[0]);
        CPU.a[2] = 0x98d0;
        cmp16(CPU.d[1], CPU.d[0]);
        return resume(142, cond_ge() ? 0x989a : 0x9898);
    case 0x96f6: case 0x9898:
        move_word(0, CPU.d[1]);
        return resume(4, pc + 2);
    case 0x96f8: case 0x989a: return scale_bar(pc == 0x96f8);
    case 0x9704: case 0x98a6:
        word(0, sub16(CPU.d[0], 1));
        return resume(8, pc + 2);
    case 0x9706: case 0x98a8: {
        bool health = pc == 0x9706;
        unsigned last = CPU.d[0] & 31;
        word(6, last & 7);
        word(0, (last & 7) * 4);
        word(1, lsr16(last & 24, 1));
        if (health) CPU.d[2] = m68k_read32(0x973e + (uint16_t)CPU.d[1]);
        CPU.d[3] = CPU.d[4] = CPU.d[5] = CPU.d[2];
        flags_logic32(CPU.d[5]);
        return call(health ? 108 : 90, 0x976e, health ? 0x9724 : 0x98c2);
    }
    case 0x9724: case 0x98c2:
        CPU.a[2] = m68k_read32(CPU.a[2]);
        CPU.a[0] = sprite(CPU.a[2]);
        return call(44, 0x13e4, pc + 8);
    case 0x972c: case 0x98ca:
        for (int i = 2; i <= 6; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return resume(60, pc + 4);
    case 0x9730: case 0x98ce: return return_to_caller(16);
    default: abort();
    }
}

/* $976E builds four adjacent 8-pixel tiles. D2..D5 are the fill
 * scanline and D0/A3..A5 are its border. A6 masks off unused pixels
 * and A0 supplies the end cap. */
static uint32_t segment(unsigned index, unsigned cycles) {
    uint32_t mask = m68k_read32(CPU.a[6]), cap = m68k_read32(CPU.a[0]);
    for (unsigned i = index + 1; i < 4; ++i) {
        CPU.d[2 + i] = 0;
        CPU.a[2 + i] = 0;
    }
    CPU.d[2 + index] = (CPU.d[2 + index] & mask) | cap;
    if (index == 1) word(6, add16(CPU.d[6], 8));
    if (index >= 2) CPU.d[6] = sx8(0xc1);
    result((CPU.d[0] & mask) | cap);
    if (index) {
        uint32_t border = CPU.a[2 + index];
        CPU.a[2 + index] = CPU.d[0];
        CPU.d[0] = border;
    }
    return resume(cycles, 0x9804);
}

static void write_row(bool border) {
    for (int i = 3; i >= 1; --i)
        m68k_write32(CPU.a[1] + 32*i, border ? CPU.a[i+2] : CPU.d[i+2]);
    m68k_write32(CPU.a[1], border ? CPU.d[0] : CPU.d[2]);
    CPU.a[1] += 4;
}

static uint32_t draw_bar(void) {
    switch (m68k_cur_block) {
    case 0x976e:
        for (int i = 6; i >= 3; --i) save(CPU.a[i]);
        CPU.a[6] = 0x974e + sx16(CPU.d[0]);
        CPU.a[0] = 0x979a + sx16(CPU.d[0]);
        result(0xcccccccc);
        CPU.a[3] = CPU.a[4] = CPU.a[5] = CPU.d[0];
        return resume(122, 0x978a + sx16(CPU.d[1]));
    case 0x978a: return resume(10, 0x97ba);
    case 0x978e: return resume(10, 0x97d0);
    case 0x9792: return resume(10, 0x97e6);
    case 0x9796: return resume(10, 0x97f8);
    case 0x97ba: return segment(0, 110);
    case 0x97d0: return segment(1, 112);
    case 0x97e6: return segment(2, 100);
    case 0x97f8: return segment(3, 78);
    case 0x9804:
        CPU.a[0] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        CPU.a[1] = CPU.a[0] + 8;
        write_row(true);
        CPU.d[2] = (CPU.d[2] & 0x0fffffff) | 0xc0000000;
        CPU.d[1] = 3;
        flags_logic32(3);
        return resume(152, 0x9826);
    case 0x9826:
        write_row(false);
        flags_logic32(CPU.d[2]);
        word(1, CPU.d[1] - 1);
        return resume(70, (uint16_t)CPU.d[1] == 65535 ? 0x9838 : 0x9826);
    case 0x9838:
        write_row(true);
        word(6, add16(CPU.d[6], 5));
        CPU.d[1] = m68k_read32(CPU.a[2]);
        CPU.a[2] += 4;
        result(2);
        return call(112, 0x38e, 0x9850);
    case 0x9850:
        for (int i = 3; i <= 6; ++i) CPU.a[i] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn hud_sprite_lookup(uint32_t pc) {
    if (pc >= 0x976e && pc <= 0x9850) return draw_bar;
    if ((pc >= 0x96ac && pc <= 0x9730) || (pc >= 0x9856 && pc <= 0x98ce))
        return bar_value;
    if (pc >= 0x98dc && pc <= 0x99a6) return picture;
    if (pc >= 0x9bc8 && pc <= 0x9cd4) return init_panel;
    if ((pc >= 0x9b80 && pc <= 0x9bbe) || pc == 0x9cdc || pc == 0x9cf0)
        return hide_panel;
    return NULL;
}
