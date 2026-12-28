/* House power, radar sprites and the transition between map displays.
 * $01A7FA decides whether to start the sequence. $005124 advances
 * it a frame at a time and draws one scan line when no image is due. */
#include "unit_internal.h"

enum {
    VIEW = 0xffbf4c, ZOOM = 0xffbf51, VIEW_SPRITE = 0xffbf52,
    RADAR_SPRITE = 0xffbf58, ROW = 0xffbf6a, ONLINE = 0xffbf6c,
    SEQUENCE = 0xffbf6e, DELAY = 0xffbf72, SCREEN_X = 0xffbf76,
    SCREEN_Y = 0xffbf78, DISPLAY = 0xffbf7c,
    SPRITE_POOL = 0xfffff3a8, BUFFER = 0xfffff3b0,
    COLORS = 0x524e, TERRAIN_COLORS = 0x5256, BORDER = 0x54c0,
    ENABLED = 0x10, OWNED_TYPES = 0xe, OUTPOST = 1 << 18,
    PRODUCTION = 0x1a, DEMAND = 0x1c
};

static uint32_t power(void) {
    uint32_t house = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x1a7fa:
        save(house);
        save(CPU.d[3]);
        CPU.a[7] -= 8;
        word(0, m68k_read16(CPU.a[7] + 20));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(82, CPU.z ? 0x1a812 : 0x1a80c);
    case 0x1a80c: case 0x1a8ca:
        result(0);
        return resume(18, 0x1a8d0);
    case 0x1a812:
        slot_word(m68k_read16(CPU.a[7] + 20));
        return call(44, 0x2291e, 0x1a81c);
    case 0x1a81c:
        CPU.a[2] = CPU.a[0];
        CPU.d[3] = 0;
        move_word(0, m68k_read16(CPU.a[2] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & ENABLED);
        return resume(42, CPU.z ? 0x1a84e : 0x1a82a);
    case 0x1a82a: case 0x1a84e:
        result(m68k_read32(house + OWNED_TYPES));
        CPU.z = !(CPU.d[0] & OUTPOST);
        if (m68k_cur_block == 0x1a82a) return resume(34, CPU.z ? 0x1a83e : 0x1a834);
        return resume(34, CPU.z ? 0x1a864 : 0x1a858);
    case 0x1a834: case 0x1a858:
        word(0, m68k_read16(house + DEMAND));
        cmp16(CPU.d[0], m68k_read16(house + PRODUCTION));
        if (m68k_cur_block == 0x1a834) return resume(34, cond_le() ? 0x1a842 : 0x1a83e);
        return resume(34, cond_gt() ? 0x1a864 : 0x1a862);
    case 0x1a83e:
        CPU.d[3] = 2;
        flags_logic32(2);
        return resume(18, 0x1a864);
    case 0x1a842:
        cmp8(m68k_read8(DISPLAY), 2);
        return resume(34, CPU.z ? 0x1a84c : 0x1a864);
    case 0x1a84c:
        return resume(10, 0x1a862);
    case 0x1a862:
        CPU.d[3] = 1;
        flags_logic32(1);
        return resume(8, 0x1a864);
    case 0x1a864:
        word(0, CPU.d[3]);
        cmp16(CPU.d[0], 1);
        return resume(26, CPU.z ? 0x1a874 : 0x1a86c);
    case 0x1a86c:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x1a8a6 : 0x1a872);
    case 0x1a872:
        return resume(10, 0x1a8c4);
    case 0x1a874:
        cmp8(m68k_read8(DISPLAY), 1);
        return resume(34, CPU.z ? 0x1a87e : 0x1a88e);
    case 0x1a87e:
        return call(28, 0x4e2a, 0x1a884);
    case 0x1a884: case 0x1a8ae:
        slot_word(62);
        return call(40, 0xa7d8, m68k_cur_block + 10);
    case 0x1a88e:
        cmp8(m68k_read8(DISPLAY), 2);
        return resume(34, CPU.z ? 0x1a898 : 0x1a89e);
    case 0x1a898:
        return call(28, 0x50bc, 0x1a89e);
    case 0x1a8a6:
        flags_logic8(m68k_read8(DISPLAY));
        return resume(26, CPU.z ? 0x1a8be : 0x1a8ae);
    case 0x1a8b8:
        return call(28, 0x4f40, 0x1a8be);
    case 0x1a89e: case 0x1a8be: {
        bool enable = m68k_cur_block == 0x1a89e;
        uint8_t old = m68k_read8(house + OBJECT_FLAGS + 1);
        CPU.z = !(old & ENABLED);
        m68k_write8(house + OBJECT_FLAGS + 1, enable ? old | ENABLED : old & ~ENABLED);
        return resume(enable ? 30 : 22, 0x1a8c4);
    }
    case 0x1a8c4:
        cmp16(CPU.d[3], 1);
        return resume(22, CPU.z ? 0x1a8ce : 0x1a8ca);
    case 0x1a8ce:
        result(1);
        return resume(8, 0x1a8d0);
    case 0x1a8d0:
        CPU.a[7] += 8;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

static void palette(uint32_t colors) {
    uint16_t player = m68k_read16(PLAYER_HOUSE);
    word(0, add16(player, player));
    word(0, m68k_read16(colors + sx16(CPU.d[0])));
    uint16_t attr = m68k_read16(CPU.a[0] + 6) | CPU.d[0];
    m68k_write16(CPU.a[0] + 6, attr);
    flags_logic16(attr);
}

static uint32_t start(void) {
    switch (m68k_cur_block) {
    case 0x4e2a: case 0x4f40: {
        bool enable = m68k_cur_block == 0x4e2a;
        if (enable) m68k_write8(ONLINE, 255);
        m68k_write32(SEQUENCE, enable ? 0x68c16 : 0x68bca);
        m68k_write16(DELAY, 0);
        CPU.a[0] = sx16(m68k_read16(RADAR_SPRITE));
        m68k_write32(CPU.a[0] + 8, 0x68c66);
        palette(enable ? 0x4e66 : 0x4f38);
        if (!enable) return call(148, 0x4f7c, 0x4f70);
        m68k_write16(ROW, 0);
        flags_logic16(0);
        return return_to_caller(170);
    }
    case 0x4e6e:
        save(CPU.a[2]);
        CPU.a[2] = VIEW;
        m68k_write8(VIEW + 4, 0xfc);
        CPU.d[0] = VIEW;
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[0] = 0x6a82c;
        CPU.a[1] = SPRITE_POOL;
        return call(106, 0x1000, 0x4e8e);
    case 0x4e8e:
        m68k_write16(CPU.a[2] + 6, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(22, CPU.z ? 0x4eee : 0x4e94);
    case 0x4e94: case 0x4eea:
        return call(24, 0x13d4, m68k_cur_block + 4);
    case 0x4e98:
        CPU.d[0] = 2;
        CPU.a[1] = m68k_read32(CPU.a[0] + 8);
        CPU.d[1] = ((uint32_t)lsl16(m68k_read16(CPU.a[1] + 10), 5) << 16) | 16;
        flags_logic16(16);
        CPU.a[0] = 0x6a80c;
        return call(98, 0x38e, 0x4eb4);
    case 0x4eb4:
        m68k_write16(SCREEN_X, 240);
        m68k_write16(SCREEN_Y, 144);
        m68k_write16(SCREEN_Y + 2, 0xfb00);
        CPU.d[0] = SCREEN_X;
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[0] = 0x6a83a;
        CPU.a[1] = SPRITE_POOL;
        return call(124, 0x1000, 0x4ee2);
    case 0x4ee2:
        m68k_write16(RADAR_SPRITE, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(26, CPU.z ? 0x4eee : 0x4eea);
    case 0x4eee:
        CPU.a[2] = restore();
        return return_to_caller(28);
    case 0x4f70: case 0x50e2:
        m68k_write8(ONLINE, 0);
        return call(26, 0x54e4, m68k_cur_block + 10);
    case 0x4f7a:
        return return_to_caller(16);
    case 0x50bc:
        m68k_write8(ONLINE, 255);
        m68k_write16(ROW, 0);
        flags_logic16(0);
        return return_to_caller(40);
    case 0x50ca:
        move_word(0, m68k_read16(RADAR_SPRITE));
        return return_to_caller(32);
    case 0x50d2: {
        uint8_t zoom = m68k_read8(CPU.a[7] + 5);
        m68k_write8(ZOOM, zoom);
        flags_logic8(zoom);
        save(CPU.a[2]);
        save(CPU.d[2]);
        return call(70, 0x4f7c, 0x50e2);
    }
    case 0x50ec:
        CPU.d[2] = restore();
        CPU.a[2] = restore();
        return resume(44, 0xfe4);
    default: abort();
    }
}
/* DBRA decrements just the low word and leaves the flags intact. */
static bool again(unsigned reg) {
    word(reg, CPU.d[reg] - 1);
    return (uint16_t)CPU.d[reg] != 0xffff;
}

static void save_row(void) {
    save(CPU.a[3]);
    save(CPU.a[2]);
    save(CPU.d[3]);
    save(CPU.d[2]);
}

static void restore_row(void) {
    CPU.d[2] = restore();
    CPU.d[3] = restore();
    CPU.a[2] = restore();
    CPU.a[3] = restore();
}

/* The off image is a solid field of color 12 with a house border.
 * The temporary buffer is also used by live map rows. */
static uint32_t clear(void) {
    switch (m68k_cur_block) {
    case 0x4f7c:
        save_row();
        CPU.a[3] = BUFFER;
        CPU.d[2] = 63;
        word(3, lsl16(m68k_read16(PLAYER_HOUSE), 2));
        return resume(98, 0x4f8e);
    case 0x4f8e:
        CPU.a[0] = CPU.a[3];
        m68k_write16(ROW, CPU.d[2]);
        flags_logic16(CPU.d[2]);
        return resume(34, CPU.z ? 0x4fa0 : 0x4f9a);
    case 0x4f9a:
        cmp16(CPU.d[2], 63);
        return resume(22, cond_lt() ? 0x4fba : 0x4fa0);
    case 0x4fa0:
        CPU.d[0] = m68k_read32(0x4fae + sx16(CPU.d[3]));
        CPU.d[1] = 7;
        flags_logic32(7);
        return resume(26, 0x4fa6);
    case 0x4fba:
        CPU.d[0] = 0xcccccccc;
        CPU.d[1] = 7;
        flags_logic32(7);
        return resume(20, 0x4fc2);
    case 0x4fa6: case 0x4fc2: case 0x545e:
        m68k_write32(CPU.a[0], CPU.d[0]);
        CPU.a[0] += 4;
        flags_logic32(CPU.d[0]);
        return resume(22, m68k_cur_block + (again(1) ? 0 : 6));
    case 0x4fac:
        return resume(10, 0x4fe4);
    case 0x4fc8: {
        uint16_t color = m68k_read16(0x4fae + sx16(CPU.d[3]));
        word(0, (color & 0xf000) | 0xccc);
        move_word(1, (color & 0x000f) | 0xccc0);
        m68k_write16(CPU.a[3], CPU.d[0]);
        m68k_write16(CPU.a[3] + 30, CPU.d[1]);
        return resume(86, 0x4fe4);
    }
    case 0x4fe4:
        CPU.a[2] = CPU.a[3];
        return call(22, 0x504a, 0x4fe8);
    case 0x4fe8:
        return resume(10, again(2) ? 0x4f8e : 0x4fec);
    case 0x4fec:
        restore_row();
        return return_to_caller(60);
    default: abort();
    }
}

/* An 8x8 pattern occupies 32 bytes. A scan line crosses eight
 * patterns, 128 bytes apart, in one interrupt-masked burst. */
static uint32_t upload(void) {
    switch (m68k_cur_block) {
    case 0x504a: {
        uint16_t row = m68k_read16(ROW);
        CPU.d[0] = lsl16(row & 31, 2);
        move_word(1, row & 32);
        return resume(76, CPU.z ? 0x5064 : 0x5060);
    }
    case 0x5060:
        word(0, add16(CPU.d[0], 0x400));
        return resume(12, 0x5064);
    case 0x5064: {
        CPU.cycles += 472;
        uint32_t shifted = lsl32(CPU.d[0] | 0xd000, 2);
        uint16_t first = lsr16(shifted, 2) | 0x4000;
        CPU.d[0] = (uint32_t)first << 16 | (shifted >> 16);
        CPU.d[1] = (uint32_t)add16(64, 64) << 16;
        flags_logic32(CPU.d[1]);
        mask_interrupts();
        CPU.a[0] = 0xc00004;
        CPU.a[1] = 0xc00000;
        for (int i = 0; i < 8; ++i) {
            if (i) CPU.d[0] = add32(CPU.d[0], CPU.d[1]);
            m68k_write32(CPU.a[0], CPU.d[0]);
            uint32_t pixels = m68k_read32(CPU.a[2]);
            CPU.a[2] += 4;
            m68k_write32(CPU.a[1], pixels);
            flags_logic32(pixels);
        }
        restore_sr();
        return restore();
    }
    default: abort();
    }
}

static void advance_row(void) {
    m68k_write16(ROW, add16(m68k_read16(ROW), 1));
}

static uint32_t update(void) {
    switch (m68k_cur_block) {
    case 0x5124:
        result(m68k_read32(SEQUENCE));
        return resume(30, CPU.z ? 0x519c : 0x512c);
    case 0x512c:
        word(1, m68k_read16(0xfffffe));
        m68k_write16(DELAY, sub16(m68k_read16(DELAY), CPU.d[1]));
        return resume(38, cond_le() ? 0x513a : 0x5138);
    case 0x5138:
        return return_to_caller(16);
    case 0x513a:
        CPU.a[1] = CPU.d[0];
        word(1, sx8(m68k_read8(CPU.a[1])));
        m68k_write16(DELAY, CPU.d[1]);
        result(m68k_read32(CPU.a[1]));
        CPU.a[1] += 4;
        return resume(54, CPU.z ? 0x515e : 0x514a);
    case 0x514a:
        /* The high byte gives the delay. Enqueue masks it off when
         * storing the source address in the transfer list. */
        m68k_write32(SEQUENCE, CPU.a[1]);
        CPU.a[0] = CPU.d[0];
        CPU.d[0] = 2;
        CPU.d[1] = 0xd0000100;
        flags_logic32(CPU.d[1]);
        return resume(60, 0x38e);
    case 0x515e:
        result(0);
        m68k_write32(SEQUENCE, 0);
        CPU.a[0] = sx16(m68k_read16(RADAR_SPRITE));
        mask_interrupts();
        m68k_write32(CPU.a[0] + 8, 0x6a83a);
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[0] + 6) & 0x9fff);
        CPU.a[1] = 0x4e66;
        palette(CPU.a[1]);
        restore_sr();
        m68k_write16(DELAY, 0);
        flags_logic16(0);
        return resume(196, 0x519c);
    case 0x519c:
        CPU.d[1] = 63;
        result(m68k_read16(ROW) & 63);
        return resume(42, CPU.z ? 0x5448 : 0x51aa);
    case 0x51aa:
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(14, cond_ge() ? 0x5448 : 0x51b0);
    case 0x51b0:
        flags_logic8(m68k_read8(ONLINE));
        return resume(26, CPU.z ? 0x53be : 0x51ba);
    case 0x5448:
        save(CPU.a[2]);
        word(1, lsl16(m68k_read16(PLAYER_HOUSE), 2));
        CPU.d[0] = m68k_read32(0x543c + sx16(CPU.d[1]));
        CPU.a[0] = BUFFER;
        CPU.d[1] = 7;
        flags_logic32(7);
        return resume(92, 0x545e);
    case 0x5464:
        CPU.a[2] = BUFFER;
        return call(34, 0x504a, 0x546c);
    case 0x546c:
        CPU.a[2] = restore();
        advance_row();
        return return_to_caller(56);
    default: abort();
    }
}
/* When power is lost only owned buildings are shown. Online, positive
 * overlay colors take precedence over objects and the terrain below.
 * Lookup helpers own D0 across the call, even on the offline path. */
static uint32_t scan(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x51ba: case 0x53be:
        if (pc == 0x51ba) save_row();
        else {
            save(CPU.a[4]);
            save(CPU.a[3]);
            save(CPU.a[2]);
            save(CPU.d[3]);
            CPU.a[4] = COLORS;
        }
        CPU.a[3] = MAP_CELLS;
        flags_logic8(m68k_read8(ZOOM));
        if (pc == 0x51ba) return resume(90, CPU.z ? 0x51d4 : 0x51cc);
        return resume(106, CPU.z ? 0x53dc : 0x53d4);
    case 0x51cc: case 0x53d4:
        CPU.a[3] += 0x1040;
        word(0, lsr16(CPU.d[0], 1));
        CPU.d[1] = 31;
        flags_logic32(31);
        return resume(38, pc + 8);
    case 0x51d4: case 0x53dc:
        word(0, lsl16(CPU.d[0], 8));
        CPU.a[3] += CPU.d[0];
        CPU.a[2] = BUFFER;
        move_word(3, CPU.d[1]);
        CPU.a[7] -= 2;
        return resume(50, pc + 12);
    case 0x51e0:
        word(2, m68k_read16(CPU.a[3]));
        word(0, rol16(CPU.d[2], 7) & 127);
        byte(0, m68k_read8(TERRAIN_COLORS + sx16(CPU.d[0])));
        flags_logic8(CPU.d[0]);
        return resume(62, cond_gt() ? 0x522c : 0x51f0);
    case 0x51f0: case 0x53f2:
        CPU.d[1] = m68k_read8(CPU.a[3] + 3);
        flags_logic8(CPU.d[1]);
        if (pc == 0x51f0) return resume(30, CPU.z ? 0x5224 : 0x51f8);
        return resume(30, CPU.z ? 0x541a : 0x53fa);
    case 0x51f8:
        word(1, sub16(CPU.d[1], 1));
        slot_word(CPU.d[1]);
        byte(0, m68k_read8(CPU.a[3] + 2));
        flags_logic8(CPU.d[0]);
        CPU.z = !(CPU.d[0] & 16);
        return resume(46, CPU.z ? 0x520e : 0x5206);
    case 0x5206:
        return call(28, 0x43656, 0x520c);
    case 0x520c:
        return resume(10, 0x5214);
    case 0x520e:
        return call(28, 0xbafe, 0x5214);
    case 0x5214:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x5224 : 0x5218);
    case 0x5218:
        result(m68k_read8(COLORS + m68k_read8(CPU.a[0] + HOUSE)));
        flags_logic8(CPU.d[0]);
        return resume(44, 0x522c);
    case 0x5224:
        word(2, CPU.d[2] & 511);
        byte(0, m68k_read8(TERRAIN_COLORS + sx16(CPU.d[2])));
        flags_logic8(CPU.d[0]);
        return resume(26, 0x522c);
    case 0x53e8:
        result(12);
        CPU.z = !(m68k_read8(CPU.a[3] + 2) & 32);
        return resume(34, CPU.z ? 0x541a : 0x53f2);
    case 0x53fa:
        word(1, sub16(CPU.d[1], 1));
        slot_word(CPU.d[1]);
        return call(44, 0xbafe, 0x5404);
    case 0x5404:
        CPU.d[1] = CPU.a[0];
        flags_logic32(CPU.d[1]);
        return resume(14, CPU.z ? 0x541a : 0x5408);
    case 0x5408:
        CPU.d[1] = m68k_read8(CPU.a[0] + HOUSE);
        cmp16(CPU.d[1], m68k_read16(PLAYER_HOUSE));
        return resume(46, CPU.z ? 0x5416 : 0x541a);
    case 0x5416:
        byte(0, m68k_read8(CPU.a[4] + sx16(CPU.d[1])));
        flags_logic8(CPU.d[0]);
        return resume(14, 0x541a);
    case 0x522c: case 0x541a:
        m68k_write8(CPU.a[2]++, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        CPU.a[3] += 4;
        return resume(26, again(3) ? (pc == 0x522c ? 0x51e0 : 0x53e8) : pc + 8);
    case 0x5234: case 0x5422:
        CPU.a[7] += 2;
        CPU.a[2] = BUFFER;
        return call(42, 0x5478, pc + 10);
    case 0x523e: case 0x542c:
        return call(18, 0x504a, pc + 4);
    case 0x5242:
        restore_row();
        advance_row();
        return return_to_caller(80);
    case 0x5430:
        advance_row();
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[4] = restore();
        return return_to_caller(80);
    default: abort();
    }
}

/* Zoom duplicates each 4-bit color. The unzoomed loop really does
 * 64 iterations, even though only the first 32 bytes are uploaded. */
static uint32_t pack(void) {
    switch (m68k_cur_block) {
    case 0x5478:
        word(0, m68k_read16(PLAYER_HOUSE));
        byte(2, m68k_read8(BORDER + sx16(CPU.d[0])));
        CPU.a[0] = CPU.a[2];
        flags_logic8(m68k_read8(ZOOM));
        return resume(60, CPU.z ? 0x54a8 : 0x548c);
    case 0x548c:
        result(31);
        return resume(8, 0x548e);
    case 0x548e: {
        uint8_t pixel = m68k_read8(CPU.a[0]);
        byte(1, lsl8(pixel, 4));
        pixel |= CPU.d[1];
        m68k_write8(CPU.a[0]++, pixel);
        flags_logic8(pixel);
        return resume(40, again(0) ? 0x548e : 0x5498);
    }
    case 0x5498: {
        CPU.a[0]--;
        m68k_write8(CPU.a[0], (m68k_read8(CPU.a[0]) & 0xf0) | CPU.d[2]);
        byte(2, lsl8(CPU.d[2], 4));
        uint8_t pixel = (m68k_read8(CPU.a[2]) & 15) | CPU.d[2];
        m68k_write8(CPU.a[2], pixel);
        flags_logic8(pixel);
        return return_to_caller(80);
    }
    case 0x54a8:
        m68k_write8(CPU.a[2], CPU.d[2]);
        m68k_write8(CPU.a[2] + 63, CPU.d[2]);
        CPU.a[1] = CPU.a[0];
        result(63);
        return resume(32, 0x54b2);
    case 0x54b2: {
        uint8_t high = lsl8(m68k_read8(CPU.a[0]++), 4);
        byte(1, high | m68k_read8(CPU.a[0]++));
        m68k_write8(CPU.a[1]++, CPU.d[1]);
        flags_logic8(CPU.d[1]);
        return resume(48, again(0) ? 0x54b2 : 0x54be);
    }
    case 0x54be:
        return return_to_caller(16);
    default: abort();
    }
}
static void visibility(uint32_t sprite, bool show) {
    uint8_t flags = m68k_read8(sprite + 7);
    CPU.z = !(flags & 128);
    m68k_write8(sprite + 7, show ? flags & 127 : flags | 128);
}

static uint16_t offset(unsigned axis) {
    uint16_t scroll = sub16(m68k_read16(0xffe3ec + axis), m68k_read16(0xffbf54 + axis));
    return lsr16(add16(scroll, m68k_read16(0xffbf12 + axis)) & 0x7f0, 4);
}

static uint32_t view(void) {
    switch (m68k_cur_block) {
    case 0x54c8:
        flags_logic16(m68k_read16(RADAR_SPRITE));
        return resume(26, CPU.z ? 0x54e2 : 0x54d0);
    case 0x54d0:
        return call(18, 0x515e, 0x54d4);
    case 0x54d4:
        save(CPU.d[3]);
        CPU.d[3] = 64;
        flags_logic32(64);
        return resume(22, 0x54d8);
    case 0x54d8:
        return call(18, 0x5124, 0x54dc);
    case 0x54dc:
        return resume(10, again(3) ? 0x54d8 : 0x54e0);
    case 0x54e0:
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return resume(12, 0x54e2);
    case 0x54e2: case 0x5568:
        return return_to_caller(16);
    case 0x54e4:
        move_word(0, m68k_read16(VIEW_SPRITE));
        return resume(26, CPU.z ? 0x5568 : 0x54ee);
    case 0x54ee:
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = sx16(m68k_read16(RADAR_SPRITE));
        flags_logic8(m68k_read8(DISPLAY));
        return resume(46, CPU.z ? 0x550c : 0x54fe);
    case 0x54fe: case 0x550c: {
        bool show = m68k_cur_block == 0x54fe;
        visibility(CPU.a[0], show);
        visibility(CPU.a[1], show);
        return resume(show ? 54 : 40, 0x5518);
    }
    case 0x5518:
        word(0, offset(0));
        word(1, offset(2));
        flags_logic8(m68k_read8(ZOOM));
        return resume(166, CPU.z ? 0x554c : 0x5550);
    case 0x554c:
        word(0, lsr16(CPU.d[0], 1));
        word(1, lsr16(CPU.d[1], 1));
        return resume(28, 0x5550);
    case 0x5550:
        word(0, add16(CPU.d[0], m68k_read16(SCREEN_X)));
        move_word(1, add16(CPU.d[1], m68k_read16(SCREEN_Y)));
        m68k_write16(VIEW, CPU.d[0]);
        m68k_write16(VIEW + 2, CPU.d[1]);
        return resume(64, 0x5568);
    default: abort();
    }
}

native_fn radar_lookup(uint32_t pc) {
    if (pc >= 0x1a7fa && pc <= 0x1a8d0) return power;
    if ((pc >= 0x4e2a && pc <= 0x4eee) || (pc >= 0x4f40 && pc <= 0x4f7a) ||
        (pc >= 0x50bc && pc <= 0x50ec)) return start;
    if ((pc >= 0x4f7c && pc <= 0x4fec) || pc == 0x545e) return clear;
    if (pc >= 0x504a && pc <= 0x5064) return upload;
    if ((pc >= 0x5124 && pc <= 0x51b0) || (pc >= 0x5448 && pc <= 0x546c)) return update;
    if (pc >= 0x51ba && pc <= 0x5430) return scan;
    if (pc >= 0x5478 && pc <= 0x54be) return pack;
    if (pc >= 0x54c8 && pc <= 0x5568) return view;
    return NULL;
}
