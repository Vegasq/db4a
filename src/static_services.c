/* Routines between known callers, checked through their guest entry
 * points. The replay audit tracks execution separately from this set. */
#include "unit_internal.h"

static uint32_t video(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x45c: case 0x4c0:
        CPU.d[0] = 0;
        CPU.a[0] = sx16(pc == 0x45c ? 0xe3b6 : 0xe428);
        move_word(1, pc == 0x45c ? 0 : 159);
        return resume(32, pc + 10);
    case 0x466: case 0x472: case 0x4ca:
        m68k_write32(CPU.a[0], CPU.d[0]);
        CPU.a[0] += 4;
        flags_logic32(CPU.d[0]);
        return resume(22, dbra_word(1) ? pc : pc + 6);
    case 0x46c:
        CPU.a[0] = sx16(0xe3ba);
        CPU.d[1] = 0;
        flags_logic32(0);
        return resume(24, 0x472);
    case 0x478: case 0x7ee: return return_to_caller(16);
    case 0x4d0:
        CPU.d[0] = 2;
        CPU.d[1] = (uint32_t)m68k_read16(0xffe020) << 16;
        move_word(1, 320);
        CPU.a[0] = sx16(0xe428);
        return call(66, 0x38e, 0x4e4);
    case 0x4e4: return resume(16, 0xfe4);
    case 0x49c4:
        CPU.d[0] = lsl16(m68k_read16(CPU.a[7] + 4), 6);
        return resume(50, 0x7e0);
    case 0x7e0:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x7ee : 0x7e4);
    case 0x7e4:
        word(0, sub16(CPU.d[0], 1));
        return resume(8, 0x7e6);
    case 0x7e6: return call(18, 0xfd4, 0x7ea);
    case 0x7ea: return resume(10, dbra_word(0) ? 0x7e6 : 0x7ee);

    /* Rectangular transfer. X and Y share D0, width and height share D1. */
    case 0x7f0:
        save_regs(2, 3, 2, 3);
        CPU.a[2] = CPU.a[0];
        CPU.a[3] = sx16(CPU.a[1]);
        word(0, CPU.d[0] << 6);
        CPU.d[0] = swap32(CPU.d[0]);
        word(0, add16(CPU.d[0], CPU.d[0] >> 16));
        word(0, add16(CPU.d[0], CPU.d[0]));
        CPU.a[3] += sx16(CPU.d[0]);
        word(3, CPU.d[1]);
        CPU.d[1] = swap32(CPU.d[1]);
        word(2, CPU.d[1]);
        word(3, sub16(CPU.d[3], 1));
        return resume(110, 0x80c);
    case 0x80c:
        CPU.d[0] = 2;
        CPU.a[0] = CPU.a[2];
        CPU.d[1] = (CPU.a[3] << 16) | (uint16_t)CPU.d[2];
        flags_logic16(CPU.d[1]);
        return call(48, 0x38e, 0x81a);
    case 0x81a:
        word(0, add16(CPU.d[2], CPU.d[2]));
        CPU.a[2] += sx16(CPU.d[0]);
        CPU.a[3] += 128;
        return resume(42, dbra_word(3) ? 0x80c : 0x828);
    case 0x828:
        restore_regs(2, 3, 2, 3);
        return return_to_caller(60);
    case 0x438a:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        CPU.a[1] = sx16(m68k_read16(CPU.a[7] + 8));
        return resume(44, 0xcd8);
    case 0x43e6:
        CPU.a[0] = sx16(m68k_read16(CPU.a[7] + 4));
        CPU.a[1] = sx16(0xf3a8);
        return resume(36, 0x13f4);

    /* Capture all 64 CRAM words while the display interrupt is masked. */
    case 0x472a:
        CPU.cycles += 62;
        mask_interrupts();
        CPU.d[0] = 0;
        CPU.d[1] = 32;
        flags_logic32(32);
        return call(0, 0xf78, 0x4738);
    case 0x4738:
        CPU.a[0] = sx16(0xe2b4);
        result(63);
        return resume(24, 0x473e);
    case 0x473e: {
        CPU.cycles += 30;
        uint16_t color = m68k_read16(0xc00000);
        flags_logic16(color);
        m68k_write16(CPU.a[0], color);
        CPU.a[0] += 2;
        return dbra_word(0) ? 0x473e : 0x4748;
    }
    case 0x4748:
        CPU.cycles += 24;
        restore_sr();
        return restore();
    case 0x19a28:
        save_regs(0, 1, 0, 0);
        CPU.a[0] = 0x4f6be;
        word(0, 2);
        CPU.d[1] = 0x80000000 | lsr16(m68k_read16(CPU.a[0]), 1);
        CPU.a[0] += 2;
        return call(122, 0x38e, 0x19a44);
    case 0x19a44: return call(24, 0xfe4, 0x19a48);
    case 0x19a48:
        restore_regs(0, 1, 0, 0);
        return return_to_caller(52);
    default: abort();
    }
}

static uint32_t data_access(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0xf94:
        result(CPU.a[0]);
        return resume(4, 0xf96);
    case 0xf96:
        flags_logic8(m68k_read8(CPU.a[0]++));
        return resume(18, CPU.z ? 0xf9a : 0xf96);
    case 0xf9a: {
        uint32_t end = CPU.a[0];
        CPU.a[0] = CPU.d[0];
        CPU.d[0] = sub32(end, CPU.a[0]);
        word(0, sub16(CPU.d[0], 1));
        return return_to_caller(38);
    }
    case 0x4a04:
        CPU.a[0] = m68k_read32(sp + 4);
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x4a1e : 0x4a0c);
    case 0x4a0c: {
        uint16_t index = m68k_read16(sp + 8);
        uint32_t slot = CPU.a[0] + sx16(add16(index, index));
        CPU.a[0] += rol16(m68k_read16(slot), 8);
        result(CPU.a[0]);
        return resume(64, 0x4a1e);
    }
    case 0x4a1e: return return_to_caller(16);
    case 0x4a62:
        CPU.a[0] = 0xffff0000;
        result(CPU.a[0]);
        return return_to_caller(32);
    case 0x4ab4:
        CPU.d[0] = m68k_read32(sp + 4);
        word(0, ror16(CPU.d[0], 8));
        CPU.d[0] = swap32(CPU.d[0]);
        word(0, ror16(CPU.d[0], 8));
        return return_to_caller(64);
    case 0x4ac0:
        word(0, ror16(m68k_read16(sp + 4), 8));
        return return_to_caller(42);
    case 0x4aca:
        result(swap32(m68k_read32(sp + 4)));
        return return_to_caller(36);
    default: abort();
    }
}
/* Packed cell and pixel queries. The 68000 does the averaging in
 * word registers, so an overflow wraps before the logical shift. */
static uint32_t query(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x110fe:
        move_word(0, m68k_read16(0xffc04c));
        return return_to_caller(32);
    case 0x12a7c:
        word(1, add16(m68k_read16(sp + 4), m68k_read16(sp + 6)) & 7);
        move_word(0, CPU.d[1]);
        return return_to_caller(56);
    case 0x2e2ee:
        word(0, rol16(m68k_read16(sp + 4) & 0xc000, 2));
        return return_to_caller(54);
    case 0x4628: {
        uint16_t off = m68k_read16(sp + 4) & 0xff00;
        off |= lsl8(m68k_read8(sp + 6), 2);
        CPU.a[0] = m68k_read32(0x4aa1c);
        result(m68k_read8(CPU.a[0] + sx16(off)) >> 1);
        return resume(116, CPU.z ? 0x4660 : 0x4646);
    }
    case 0x4646:
        word(1, m68k_read16(0xffc224));
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(30, CPU.z ? 0x465c : 0x4650);
    case 0x4650:
        word(1, sub16(CPU.d[1], 15));
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(26, cond_lt() ? 0x4660 : 0x4658);
    case 0x4658: case 0x465c: case 0x4660:
        result(m68k_cur_block == 0x4658 ? UINT32_MAX : m68k_cur_block == 0x4660);
        return return_to_caller(24);
    case 0x50f4:
        word(1, m68k_read16(0xffbf12) - m68k_read16(0xffbf76));
        word(0, sub16(m68k_read16(0xffbf14), m68k_read16(0xffbf78)));
        flags_logic16(m68k_read16(sp + 4));
        return resume(86, CPU.z ? 0x511e : 0x5112);
    case 0x5112:
        word(0, ((uint16_t)CPU.d[0] >> 1) + 16);
        word(1, add16((uint16_t)CPU.d[1] >> 1, 16));
        return resume(52, 0x511e);
    case 0x511e:
        word(0, add16(CPU.d[0] << 6, CPU.d[1]));
        return return_to_caller(34);
    case 0x1154e:
        CPU.d[0] = sx16(m68k_read16(sp + 4));
        CPU.d[1] = sx16(m68k_read16(sp + 6));
        CPU.a[0] = sx16(m68k_read16(sp + 8));
        CPU.a[1] = sx16(m68k_read16(sp + 10));
        return resume(28, 0x11554);
    case 0x11616: {
        uint16_t x = m68k_read16(sp + 4) + m68k_read16(sp + 8);
        uint16_t y = m68k_read16(sp + 6) + m68k_read16(sp + 10);
        CPU.d[0] = ((uint32_t)(x >> 1) << 16) | lsr16(y, 1);
        return return_to_caller(96);
    }
    case 0x24ac8:
        word(1, (CPU.d[0] & 0xfff8) << 2);
        word(0, lsr16(CPU.d[0] & 7, 1));
        return resume(52, CPU.c ? 0x24ae2 : 0x24ad8);
    case 0x24ad8: case 0x24ae2: {
        word(1, add16(CPU.d[1], CPU.d[0]));
        uint8_t pixels = m68k_read8(CPU.a[0] + sx16(CPU.d[1]));
        if (m68k_cur_block == 0x24ad8) {
            byte(0, lsr8(pixels, 4));
            return return_to_caller(48);
        }
        byte(0, pixels & 15);
        flags_logic8(CPU.d[0]);
        return return_to_caller(46);
    }
    default: abort();
    }
}

static uint32_t hud(void) {
    switch (m68k_cur_block) {
    case 0xa5ac:
        CPU.d[0] = 0;
        CPU.a[0] = sx16(m68k_read16(0xffbf12));
        cmp32(CPU.a[0], 272);
        return resume(44, cond_lt() ? 0xa5d4 : 0xa5ba);
    case 0xa5ba:
        cmp32(CPU.a[0], 304);
        return resume(20, cond_ge() ? 0xa5d4 : 0xa5c0);
    case 0xa5c0:
        CPU.a[1] = sx16(m68k_read16(0xffbf14));
        cmp32(CPU.a[1], 48);
        return resume(36, cond_lt() ? 0xa5d4 : 0xa5cc);
    case 0xa5cc:
        cmp32(CPU.a[1], 72);
        return resume(20, cond_ge() ? 0xa5d4 : 0xa5d2);
    case 0xa5d2:
        result(1);
        return resume(8, 0xa5d4);
    case 0xa5d4: return return_to_caller(16);
    case 0x4e06:
        move_word(0, m68k_read16(0xffbf18));
        return resume(26, CPU.z ? 0x4e28 : 0x4e0e);
    case 0x4e0e:
        flags_logic32(m68k_read32(0xffbf04));
        return resume(30, CPU.z ? 0x4e22 : 0x4e18);
    case 0x4e18:
        CPU.z = !(m68k_read8(0xffbf0c) & 2);
        m68k_write8(0xffbf0c, m68k_read8(0xffbf0c) | 2);
        return return_to_caller(40);
    case 0x4e22:
        CPU.a[0] = sx16(CPU.d[0]);
        return resume(20, 0x13e4);
    case 0xa662:
        CPU.a[0] = sx16(m68k_read16(0xffc740));
        m68k_write32(CPU.a[0] + 8, 0x6a7cc);
        flags_logic32(0x6a7cc);
        CPU.z = !(m68k_read8(CPU.a[0] + 7) & 8);
        m68k_write8(CPU.a[0] + 7, m68k_read8(CPU.a[0] + 7) & ~8);
        return resume(78, 0x13b0);
    case 0xa67a: {
        uint32_t sp = CPU.a[7];
        save_regs(2, 2, 2, 3);
        CPU.a[2] = m68k_read32(sp + 4);
        CPU.a[0] = sx16(m68k_read16(CPU.a[2]));
        CPU.a[3] = m68k_read32(sp + 8);
        CPU.a[1] = sx16(m68k_read16(CPU.a[3]));
        for (unsigned i = 0; i < 3; ++i) CPU.d[i] = sx16(m68k_read16(CPU.a[0] + 6 + 2*i));
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[1] + 6));
        m68k_write32(CPU.a[0] + 8, m68k_read32(CPU.a[1] + 8));
        for (unsigned i = 0; i < 3; ++i) m68k_write16(CPU.a[1] + 6 + 2*i, CPU.d[i]);
        m68k_write16(CPU.a[2], CPU.a[1]);
        m68k_write16(CPU.a[3], CPU.a[0]);
        flags_logic16(CPU.a[0]);
        restore_regs(2, 2, 2, 3);
        return return_to_caller(252);
    }
    default: abort();
    }
}
/* This unused icon loop treats BFF0 as a count while scanning past
 * it. The live Starport uses BFF4 for its total. Preserve both layouts. */
static uint32_t remove_order(void) {
    switch (m68k_cur_block) {
    case 0x92b8:
        flags_logic16(m68k_read16(0xffbff0));
        return resume(26, CPU.z ? 0x931a : 0x92c2);
    case 0x92c2:
        word(0, m68k_read16(CPU.a[7] + 4));
        CPU.d[1] = UINT32_MAX;
        CPU.a[0] = 0xffbfcc;
        flags_logic32(CPU.d[1]);
        return resume(40, 0x92ce);
    case 0x92ce:
        word(1, add16(CPU.d[1], 1));
        cmp8(CPU.d[0], m68k_read8(CPU.a[0]++));
        return resume(26, CPU.z ? 0x92d4 : 0x92ce);
    case 0x92d4:
        word(1, add16(CPU.d[1], CPU.d[1]));
        CPU.a[1] = sx16(m68k_read16(0xffbfde + sx16(CPU.d[1])));
        CPU.a[1] = m68k_read32(CPU.a[1] + 8);
        CPU.a[2] = 0xffbff4;
        return resume(74, 0x92ea);
    case 0x92ea:
        CPU.a[2] -= 2;
        CPU.a[0] = sx16(m68k_read16(CPU.a[2]));
        cmp32(CPU.a[1], m68k_read32(CPU.a[0] + 8));
        return resume(38, CPU.z ? 0x92f2 : 0x92ea);
    case 0x92f2:
        CPU.a[3] = CPU.a[2] + 2;
        return resume(16, 0x92f6);
    case 0x92f6:
        cmp32(CPU.a[2], 0xffbff4);
        return resume(24, cond_ge() ? 0x930a : 0x92fe);
    case 0x92fe: {
        CPU.a[0] = sx16(m68k_read16(CPU.a[2]));
        CPU.a[2] += 2;
        CPU.a[1] = sx16(m68k_read16(CPU.a[3]));
        CPU.a[3] += 2;
        uint32_t icon = m68k_read32(CPU.a[1] + 8);
        m68k_write32(CPU.a[0] + 8, icon);
        flags_logic32(icon);
        return resume(54, CPU.z ? 0x930a : 0x92f6);
    }
    case 0x930a:
        m68k_write32(CPU.a[0] + 8, 0);
        m68k_write8(CPU.a[0] + 7, m68k_read8(CPU.a[0] + 7) | 128);
        m68k_write16(0xffbff0, sub16(m68k_read16(0xffbff0), 1));
        return resume(58, 0x931a);
    case 0x931a: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t wait_buttons(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2568c: case 0x2569a: case 0x271ca: return call(24, 0xfd4, pc + 4);
    case 0x25690: case 0x2569e: case 0x271ce: return call(24, 0xec0, pc + 4);
    case 0x25694: case 0x256a2: case 0x271d2:
        move_word(0, CPU.d[0] & 0xf0);
        if (pc == 0x271d2) return resume(22, CPU.z ? 0x271d8 : 0x271dc);
        return resume(22, CPU.z ? (pc == 0x25694 ? 0x2568a : 0x256a8) : 0x2569a);
    case 0x271c8:
        move_word(7, CPU.d[0]);
        return resume(4, 0x271ca);
    case 0x271d8: return resume(10, dbra_word(7) ? 0x271ca : 0x271dc);
    case 0x256a8: case 0x271dc: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t reset_list(uint32_t head, uint32_t count) {
    result(0);
    m68k_write32(head, 0);
    m68k_write16(count, 0);
    return return_to_caller(60);
}

static uint32_t pool(void) {
    enum { COUNT = 0xffdc5c, TEAMS = 0xffdc60 };
    switch (m68k_cur_block) {
    case 0xb840: return reset_list(0xffd4b4, 0xffd318);
    case 0x2281a: return reset_list(0xffdc24, 0xffdc08);
    case 0x2de6a: return reset_list(0xffdca0, COUNT);
    case 0x4320c: return reset_list(0xffde58, 0xffdcbc);
    case 0x2e020:
        save_regs(3, 3, 2, 4);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        CPU.d[3] = 0;
        m68k_write16(CPU.a[2] + 2, 0);
        CPU.a[3] = TEAMS;
        result(4);
        CPU.a[4] = TEAMS + 4;
        return resume(130, 0x2e072);
    case 0x2e03c:
        cmp32(CPU.a[2], m68k_read32(CPU.a[3]));
        return resume(24, CPU.z ? 0x2e040 : 0x2e06c);
    case 0x2e040:
        m68k_write16(COUNT, sub16(m68k_read16(COUNT), 1));
        cmp16(CPU.d[3], m68k_read16(COUNT));
        return resume(46, cond_ge() ? 0x2e06c : 0x2e04e);
    case 0x2e04e:
        CPU.d[3] = sx16(CPU.d[3]);
        CPU.d[0] = lsl32(sx16(m68k_read16(COUNT)) - CPU.d[3], 2);
        push_long(CPU.d[0]);
        push_long(CPU.a[4]);
        push_long(CPU.a[3]);
        return call(118, 0x49db0, 0x2e068);
    case 0x2e068:
        CPU.a[7] += 12;
        return resume(16, 0x2e06c);
    case 0x2e06c:
        CPU.a[3] += 4;
        CPU.a[4] += 4;
        word(3, add16(CPU.d[3], 1));
        return resume(40, 0x2e072);
    case 0x2e072:
        cmp16(CPU.d[3], m68k_read16(COUNT));
        return resume(26, cond_lt() ? 0x2e03c : 0x2e07a);
    case 0x2e07a:
        restore_regs(3, 3, 2, 4);
        return return_to_caller(60);
    default: abort();
    }
}

/* The expired timer refreshes six consecutive tiles. Each source
 * address is a word read from the five-element table at $85E0. */
static uint32_t refresh_tiles(void) {
    switch (m68k_cur_block) {
    case 0x85ec:
        m68k_write16(0xffbfa4, sub16(m68k_read16(0xffbfa4), 1));
        return resume(30, cond_gt() ? 0x8632 : 0x85f4);
    case 0x85f4:
        save(CPU.d[2]);
        CPU.d[0] = 30;
        CPU.d[1] = 60;
        flags_logic32(60);
        return call(54, 0xc0c, 0x85fe);
    case 0x85fe:
        word(0, add16(CPU.d[0], CPU.d[0]));
        m68k_write16(0xffbfa4, CPU.d[0]);
        CPU.d[2] = 5;
        flags_logic32(5);
        return resume(28, 0x8608);
    case 0x8608:
        CPU.d[0] = 0;
        CPU.d[1] = 4;
        flags_logic32(4);
        return call(40, 0xc0c, 0x8610);
    case 0x8610:
        word(0, CPU.d[0] + CPU.d[0]);
        CPU.a[0] = sx16(m68k_read16(0x85e0 + sx16(CPU.d[0])));
        CPU.d[1] = ((uint32_t)add16(CPU.d[2] << 5, 0x7e00) << 16) | 32;
        move_word(0, 0x401);
        return call(92, 0x38e, 0x862c);
    case 0x862c: return resume(10, dbra_word(2) ? 0x8608 : 0x8630);
    case 0x8630:
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return resume(12, 0x8632);
    case 0x8632: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t adapters(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1082: case 0x13ce: case 0x13dc: {
        uint8_t mask = 1u << (pc == 0x13dc ? 6 : CPU.d[0] & 7);
        uint8_t flags = m68k_read8(CPU.a[0] + 7);
        CPU.z = !(flags & mask);
        m68k_write8(CPU.a[0] + 7, pc == 0x13ce ? flags | mask : flags & ~mask);
        return return_to_caller(pc == 0x1082 ? 34 : pc == 0x13ce ? 32 : 38);
    }
    case 0x13ee:
        m68k_write32(CPU.a[0] + 8, CPU.a[1]);
        flags_logic32(CPU.a[1]);
        return return_to_caller(32);
    case 0x4300: return resume(16, 0x496);
    case 0x47ca:
        CPU.a[0] = sx16(0xf3b0);
        result(CPU.a[0]);
        return return_to_caller(28);
    case 0x4c4a: case 0x4c4e: case 0x4c52: case 0x4cb6: case 0x4cba:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

native_fn static_services_lookup(uint32_t pc) {
    if ((pc >= 0x1082 && pc <= 0x13ee) || pc == 0x4300 || pc == 0x47ca ||
        (pc >= 0x4c4a && pc <= 0x4cba)) return adapters;
    if (pc >= 0x85ec && pc <= 0x8632) return refresh_tiles;
    if (pc >= 0xa5ac && pc <= 0xa5d4) return hud;
    if (pc == 0x110fe || pc == 0x12a7c || pc == 0x2e2ee) return query;
    if (pc == 0xb840 || pc == 0x2281a || pc == 0x4320c || pc == 0x2de6a ||
        (pc >= 0x2e020 && pc <= 0x2e07a)) return pool;
    if (pc >= 0x2568c) return wait_buttons;
    if (pc >= 0x92b8 && pc <= 0x931a) return remove_order;
    if (pc == 0xa662 || pc == 0xa67a || (pc >= 0x4e06 && pc <= 0x4e22)) return hud;
    if ((pc >= 0x4628 && pc <= 0x4660) || pc == 0x1154e || pc == 0x11616 ||
        (pc >= 0x50f4 && pc <= 0x511e) || pc >= 0x24ac8) return query;
    if ((pc >= 0xf94 && pc <= 0xf9a) || (pc >= 0x4a04 && pc <= 0x4aca)) return data_access;
    return video;
}
