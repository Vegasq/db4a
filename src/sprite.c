/* Cartridge sprite descriptors. Keep the interrupt-masked list
 * operations and the graphics transfer at their guest call boundaries. */
#include "unit_internal.h"

enum { SPRITES = 0x60e84, PALETTES = 0x9584, SPRITE_POOL = 0xfffff3a8 };

static uint32_t transfer(uint32_t lookup, unsigned cycles, uint32_t back) {
    uint16_t count = lsl16(m68k_read16(CPU.a[1] + 10), 5);
    uint8_t bank = m68k_read8(CPU.a[1] + 8);
    CPU.d[1] = ((uint32_t)count << 16) | m68k_read16(lookup + add16(bank, bank));
    result(2);
    return call(cycles, 0x38e, back);
}

static uint32_t attach_sprite(void) {
    switch (m68k_cur_block) {
    case 0x950c:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[2]);
        CPU.a[2] = SPRITES;
        word(2, lsl16(m68k_read16(CPU.a[7] + 20), 3));
        result(m68k_read32(SPRITES + sx16(CPU.d[2])));
        return resume(110, CPU.z ? 0x957e : 0x9522);
    case 0x9522:
        return resume(10, cond_gt() ? 0x9544 : 0x9524);
    case 0x9524:
        CPU.a[0] = CPU.d[0];
        CPU.a[1] = m68k_read32(CPU.a[2] + 4 + sx16(CPU.d[2]));
        return transfer(0x94ec, 118, 0x9544);
    case 0x9544:
        CPU.a[2] += 4 + sx16(CPU.d[2]);
        CPU.a[0] = m68k_read32(CPU.a[2]);
        CPU.a[3] = m68k_read32(CPU.a[7] + 16);
        m68k_write8(CPU.a[3] + 4, m68k_read8(CPU.a[2]));
        CPU.d[0] = CPU.a[3];
        CPU.d[1] = 0;
        cmp8(m68k_read8(CPU.a[2]), 11);
        return resume(100, CPU.z ? 0x956a : 0x955c);
    case 0x955c: {
        uint16_t palette = m68k_read16(CPU.a[7] + 22) & 7;
        move_word(1, m68k_read16(PALETTES + add16(palette, palette)));
        return resume(42, 0x956a);
    }
    case 0x956a:
        flags_logic8(m68k_read8(CPU.a[2]));
        return resume(18, CPU.n ? 0x9572 : 0x956e);
    case 0x956e:
        CPU.z = !(CPU.d[1] & 2);
        CPU.d[1] |= 2;
        return resume(12, 0x9572);
    case 0x9572:
        CPU.a[1] = SPRITE_POOL;
        return call(32, 0x1000, 0x957a);
    case 0x957a:
        m68k_write16(CPU.a[3] + 6, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(12, 0x957e);
    case 0x957e:
        CPU.d[2] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* $009594 changes the descriptor and bits 11..14. Descriptor kind
 * 11 suppresses the palette lookup. Bits 15 and 0..10 survive. */
static uint32_t refresh_sprite(void) {
    switch (m68k_cur_block) {
    case 0x9594:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        save(CPU.d[2]);
        for (int i = 0; i <= 3; ++i) CPU.d[i] = sx16(m68k_read16(CPU.a[7] + 20 + 2*i));
        flags_logic16(CPU.d[0]);
        return resume(86, CPU.z ? 0x9606 : 0x95a2);
    case 0x95a2:
        CPU.a[2] = sx16(CPU.d[0]);
        CPU.d[1] = sx16(CPU.d[1]);
        word(1, lsl16(CPU.d[1], 3));
        CPU.a[3] = SPRITES + sx16(CPU.d[1]);
        result(m68k_read32(CPU.a[3] + 4));
        return resume(76, cond_le() ? 0x9606 : 0x95b6);
    case 0x95b6:
        m68k_write32(CPU.a[2] + 8, CPU.d[0]);
        CPU.d[1] = m68k_read32(CPU.a[3]);
        flags_logic32(CPU.d[1]);
        return resume(38, CPU.n ? 0x95be : 0x95dc);
    case 0x95be:
        CPU.a[0] = CPU.d[1];
        CPU.a[1] = CPU.d[0];
        return transfer(0x960c, 104, 0x95dc);
    case 0x95dc:
        word(2, ror16(CPU.d[2] & 3, 5));
        cmp8(m68k_read8(CPU.a[3] + 4), 11);
        return resume(56, CPU.z ? 0x95f8 : 0x95ea);
    case 0x95ea:
        word(3, (CPU.d[3] & 7)*2);
        CPU.x = 0;
        CPU.a[1] = PALETTES;
        move_word(2, CPU.d[2] | m68k_read16(PALETTES + sx16(CPU.d[3])));
        return resume(46, 0x95f8);
    case 0x95f8:
        move_word(3, (m68k_read16(CPU.a[2] + 6) & 0x87ff) | CPU.d[2]);
        m68k_write16(CPU.a[2] + 6, CPU.d[3]);
        return resume(40, 0x9606);
    case 0x9606:
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

static uint32_t detach_sprite(void) {
    switch (m68k_cur_block) {
    case 0x9660:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(22, CPU.z ? 0x9676 : 0x9666);
    case 0x9666:
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = m68k_read32(CPU.a[0]);
        m68k_write16(CPU.a[1] + 6, 0);
        flags_logic16(0);
        CPU.a[1] = SPRITE_POOL;
        return call(60, 0x1360, 0x9676);
    case 0x9676:
        return return_to_caller(16);
    default: abort();
    }
}

/* $12386 and $43B90 pass three words: auxiliary sprite handle,
 * body direction and harvesting phase. Each phase has eight pointers
 * ordered clockwise, with direction rounded to the nearest octant. */
static uint32_t harvester_effect(void) {
    enum { HARVEST_FRAMES = 0x641e6 };
    switch (m68k_cur_block) {
    case 0x9678:
        /* MOVEM.W preserves the caller's Z flag, including on this
         * single-register load. */
        CPU.d[0] = sx16(m68k_read16(CPU.a[7] + 4));
        return resume(26, CPU.z ? 0x96aa : 0x9680);
    case 0x9680: {
        CPU.a[0] = sx16(CPU.d[0]);
        word(0, lsr16(add16(m68k_read16(CPU.a[7] + 6), 16) & 0xe0, 3));
        word(1, lsl16(m68k_read16(CPU.a[7] + 8), 5));
        word(0, add16(CPU.d[0], CPU.d[1]));
        CPU.a[1] = HARVEST_FRAMES;
        uint32_t descriptor = m68k_read32(CPU.a[1] + sx16(CPU.d[0]));
        m68k_write32(CPU.a[0] + 8, descriptor);
        flags_logic32(descriptor);
        uint8_t flags = m68k_read8(CPU.a[0] + 7);
        CPU.z = !(flags & 128);
        m68k_write8(CPU.a[0] + 7, flags & 127);
        return resume(156, 0x96aa);
    }
    case 0x96aa:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn sprite_lookup(uint32_t pc) {
    if (pc >= 0x950c && pc <= 0x957e) return attach_sprite;
    if (pc >= 0x9594 && pc <= 0x9606) return refresh_sprite;
    if (pc >= 0x9660 && pc <= 0x9676) return detach_sprite;
    if (pc >= 0x9678 && pc <= 0x96aa) return harvester_effect;
    return NULL;
}
