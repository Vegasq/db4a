#include "unit_fixture.h"
#include "vdp.h"
#include <string.h>

enum { TOP = 0xffffe0, TERRAIN = 0xff6c98, CELLS = 0xff7d9c };

static void terrain(unsigned id) {
    prepare();
    uint32_t source = m68k_read32(0x1b276 + 4*(id-1));
    bool small = source >> 31;
    m68k_write16(0xffc224, 3);
    m68k_write8(TERRAIN, 0xb0);
    m68k_write8(TERRAIN + 1, 0xc0);
    m68k_write32(CELLS, 0x12345678);
    CPU.d[0] = id;
    run_frame_stack(0x1b1d4, TOP);
    if (small) {
        assert(m68k_read32(CELLS) == 0x127f5678);
        assert(m68k_read8(TERRAIN + 1) == 0xbf);
    }
    unsigned border = small ? 16 : 0;
    for (unsigned y = border; y < 64-border; ++y) {
        for (unsigned x = border; x < 64-border; ++x) {
            unsigned pos = 64*y + x;
            uint8_t t = m68k_read8(source++);
            if (t == 0xb0) t = 0x7f;
            if (t == 0xc0) t = 0xbf;
            assert(m68k_read8(TERRAIN + pos) == t);
            assert(m68k_read32(CELLS + 4*pos) == (0x06000000u | ((uint32_t)t << 16)));
        }
    }
}

static void planes(uint16_t start, unsigned x, unsigned y) {
    prepare();
    vdp_reset();
    memset(VDP.vram, 0x55, sizeof VDP.vram);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe022, 0xc000);
    m68k_write16(0xffe024, 0xe000);
    m68k_write16(0xffe00a, 320);
    m68k_write16(0xffc238, start);
    m68k_write32(CTX, 0x00100010);
    m68k_write32(CTX + 4, 0x00200020);
    m68k_write32(SP + 4, CTX);
    run_with_frames(0x5a7a);
    assert(m68k_read16(0xffe3be) == x && m68k_read16(0xffe3c0) == y);
    assert(m68k_read16(0xffe3ec) == x && m68k_read16(0xffe3ee) == y);
    assert(m68k_read32(0xffe3d6) == 0xffff7d9c && m68k_read32(0xffe404) == CELLS);
    for (unsigned base = 0xc000; base <= 0xe000; base += 0x2000) {
        assert(VDP.vram[base - 1] == 0x55 && VDP.vram[base + 4096] == 0x55);
        for (unsigned i = 0; i < 4096; ++i) assert(!VDP.vram[base + i]);
    }
}

void scenario_map_tests(void) {
    terrain(1);
    terrain(27);
    planes(0, 512, 512);
    planes(4095, 1216, 1312);
    planes(65*20, 647, 647);
    prepare();
    init_sprites();
    run(0x4ad2);
    assert(m68k_read16(0xffbf60) && m68k_read8(0xffbf5e) == 250);
    m68k_write32(0xffc85a, -1);
    run(0x962c);
    assert(!m68k_read32(0xffc85a));
    prepare();
    vdp_reset();
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write8(0xa01b21, 0);
    run_with_frames(0xa41e);
    assert(VDP.dma_transfers);
}
