#include "unit_fixture.h"
#include "vdp.h"

static void icons(void) {
    const uint32_t show[] = {0x9ad6, 0x9a62, 0x9b26};
    const uint32_t hide[] = {0x9a32, 0x9a2e, 0x9a36};
    for (unsigned i = 0; i < 3; i++) {
        prepare();
        m68k_write32(SP + 4, building);
        m68k_write16(SP + 8, 3);
        run(show[i]);
        /* An empty pool returns the incoming A2, the latch address.
         * The cartridge accepts its low word as a nonzero handle. */
        assert(m68k_read16(building + 16) == 0xc868 && m68k_read8(0xffc868) == (1u << i));
        m68k_write16(building + 16, 0);
        m68k_write8(0xffc868, 0);
        init_sprites();
        run(show[i]);
        uint16_t handle = m68k_read16(building + 16);
        assert(handle && m68k_read8(0xffc868) == (1u << i));
        assert(m68k_read8(building + 14) == 3);
        m68k_write16(SP + 8, 6);
        run(show[i]);
        uint32_t frame = i == 0 ? 0x658e0 : m68k_read32((i == 1 ? 0x9ab6 : 0x659f6) + 24);
        assert(m68k_read16(building + 16) == handle && m68k_read32(sx16(handle) + 8) == frame);
        run(hide[(i + 1) % 3]);
        assert(m68k_read16(building + 16) == handle);
        run(hide[i]);
        assert(!m68k_read16(building + 16) && !m68k_read8(0xffc868));
        assert(m68k_read16(0xfff3aa) == handle);
        m68k_write8(0xffc868, 1 << i);
        run(hide[i]);
        assert(!m68k_read8(0xffc868));
    }
}

static void flag(unsigned x, unsigned y, unsigned layout, unsigned rows) {
    prepare();
    vdp_reset();
    m68k_write32(SP + 4, y << 24 | x << 8);
    m68k_write16(SP + 8, layout);
    m68k_write16(SP + 10, 2);
    m68k_write32(SP + 12, building + OBJECT_FLAGS2);
    uint32_t tile = MAP_CELLS + 256 * (y + (layout >= 6 ? 2 : 1)) + 4*x;
    m68k_write16(tile, 0xbfff);
    m68k_write16(0xffe00a, 320);
    m68k_write16(0xffe3b6, 32);
    m68k_write16(0xffe022, 0x3f00);
    CPU.d[1] = 0;
    uint32_t result = run(0xb3e0);
    assert(result == (rows == 2 ? 0x62c062c1 : rows == 1 ? 0x62be62bf : 0));
    assert(m68k_read16(tile) == 0x31ff && m68k_read8(building + 7) == 16);
    assert(VDP.vram_writes == rows * 2 && CPU.imask == 3);
    unsigned base = 0x3f00 + ((y * 32 + (layout == 6 ? 80 : 16)) * 16 & 0xffc) +
                    ((x * 8 + 120) & 127);
    for (unsigned i = 0; i < rows; ++i) {
        unsigned column = base + i * 128;
        assert(VDP.vram[column] == 0x62 && VDP.vram[column + 1] == 0xbe + 2*i);
        assert(VDP.vram[column + 2] == 0x62 && VDP.vram[column + 3] == 0xbf + 2*i);
    }
    run(0xb3e0);
    assert(VDP.vram_writes == rows * 2);
}

void building_sprite_tests(void) {
    icons();
    flag(0, 0, 0, 2);
    flag(1, 2, 6, 2);
    flag(2, 7, 0, 1);
    flag(3, 8, 0, 0);
    flag(11, 0, 0, 0);
}
