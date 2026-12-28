#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

static void video_setup(void) {
    prepare();
    vdp_reset();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    for (int i = 0; i < PAD_COUNT; ++i) pad_set(i, 0);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write16(0xffe020, 0xda00);
    m68k_write16(0xc00004, 0x8f02);
}

static void video(void) {
    video_setup();
    m68k_write32(0xffe3b6, UINT32_MAX);
    m68k_write32(0xffe3ba, UINT32_MAX);
    run(0x45c);
    assert(!m68k_read32(0xffe3b6) && !m68k_read32(0xffe3ba));
    for (unsigned i = 0; i <= 640; ++i) {
        VDP.vram[0xda00 + i] = 0xab;
        m68k_write8(0xffe428 + i, 0xcd);
    }
    run_with_frames(0x4c0);
    for (unsigned i = 0; i < 640; ++i)
        assert(!m68k_read8(0xffe428 + i) && !VDP.vram[0xda00 + i]);
    assert(m68k_read8(0xffe428 + 640) == 0xcd && VDP.vram[0xda00 + 640] == 0xab);
    for (unsigned i = 0; i < 12; ++i) m68k_write8(CTX + i, 1 + i);
    CPU.a[0] = CTX;
    CPU.a[1] = 0x4000;
    CPU.d[0] = 0x00030002;
    CPU.d[1] = 0x00020003;
    run(0x7f0);
    run_with_frames(0xfe4);
    for (unsigned i = 0; i < 12; ++i)
        assert(VDP.vram[0x4106 + 128*(i/4) + i%4] == 1 + i);
    run_with_frames(0x19a28);
    for (unsigned i = 0; i < 4096; ++i)
        assert(VDP.vram[0x8000 + i] == m68k_read8(0x4f6c0 + i));

    m68k_write16(CTX, 0);
    m68k_write32(SP + 4, CTX);
    m68k_write16(SP + 8, 0x2000);
    run_with_frames(0x438a);
    words(0x43e6, 0xd000, 0);
    uint16_t sr = get_sr();
    run(0x472a);
    assert(get_sr() == sr && CPU.a[0] == sx16(0xe334));
}

static void waits(void) {
    video_setup();
    words(0x49c4, 0, 0);
    m68k_write16(SP + 4, 1);
    run_with_frames(0x49c4);
    CPU.d[0] = 2;
    run_with_frames(0x271c8);
    assert((uint16_t)CPU.d[7] == 65535);
    run_with_frames(0x2568c);
    pad_set(PAD_B, 1);
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    uint32_t pc = 0x2568c;
    unsigned polls = 0;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 10000);
        if (pc == 0x2569a && ++polls == 2) pad_set(PAD_B, 0);
        unsigned next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(polls == 2 && CPU.a[7] == SP + 4);
}

static void data_access(void) {
    prepare();
    for (unsigned len = 0; len < 40; ++len) {
        CPU.a[0] = CTX;
        assert(run(0xf94) == len && CPU.a[0] == CTX);
        m68k_write8(CTX + len, 'x');
    }
    m68k_write32(SP + 4, 0);
    assert(!run(0x4a04));
    m68k_write32(SP + 4, CTX);
    m68k_write16(SP + 8, 4);
    m68k_write16(CTX + 8, 0x2301);
    assert(run(0x4a04) == CTX + 0x123);
    assert(run(0x4a62) == 0xffff0000);
    m68k_write32(SP + 4, 0x012389ab);
    assert(run(0x4ab4) == 0xab892301);
    assert(run(0x4ac0) == 0xab892301);
    assert(run(0x4aca) == 0x89ab0123);
}

static void queries(void) {
    prepare();
    m68k_write16(0xffc224, 90);
    for (unsigned i = 0; i < 128; ++i) {
        m68k_write8(MAP_CELLS + 0x21c, 2*i + 1);
        assert(words(0x4628, 0x02ff, 0x07ff) == (i < 75 ? 1u : i == 90 ? 0u : UINT32_MAX));
    }
    m68k_write32(0xffbf12, 0x00200031);
    m68k_write32(0xffbf76, 0x00040010);
    assert((uint16_t)words(0x50f4, 0, 0) == 33*64 + 28);
    assert((uint16_t)words(0x50f4, 1, 0) == 32*64 + 30);
    m68k_write32(SP + 4, 0x00070009);
    m68k_write32(SP + 8, 0x0016001a);
    run(0x1154e);
    assert(run(0x11616) == 0x000e0011);
    m68k_write32(SP + 4, 0xffff0000);
    m68k_write32(SP + 8, 0x0003ffff);
    assert(run(0x11616) == 0x00017fff);
    CPU.a[0] = CTX;
    for (unsigned i = 0; i < 64; ++i) {
        CPU.d[0] = i;
        m68k_write8(CTX + (i/8)*32 + (i%8)/2, 0xa7);
        assert(run(0x24ac8) == (i & 1 ? 7 : 10));
    }
}

static void sprites(void) {
    prepare();
    run(0x4e06);
    m68k_write16(0xffbf18, 0xd000);
    m68k_write8(0xffd007, 255);
    run(0x4e06);
    assert(m68k_read8(0xffd007) == 127);
    m68k_write32(0xffbf04, CTX);
    run(0x4e06);
    assert(m68k_read8(0xffbf0c) & 2);
    m68k_write16(0xffc740, 0xd000);
    run(0xa662);
    assert(m68k_read32(0xffd008) == 0x6a7cc && m68k_read8(0xffd007) == 0x57);
    m68k_write16(CTX, 0xd000);
    m68k_write16(CTX + 2, 0xd100);
    m68k_write32(0xffd108, 0x123456);
    m68k_write32(SP + 4, CTX);
    m68k_write32(SP + 8, CTX + 2);
    run(0xa67a);
    assert(m68k_read32(CTX) == 0xd100d000);
    assert(m68k_read32(0xffd108) == 0x6a7cc && m68k_read32(0xffd008) == 0x123456);

    words(0x92b8, 2, 0);
    m68k_write16(0xffbff0, 3);
    m68k_write8(0xffbfcd, 2);
    m68k_write16(0xffbfe0, 0xd000);
    /* This dormant loop scans back from BFF4 through its own count
     * at BFF0. Keep the empty icon at BFEE, before that count. */
    for (unsigned i = 0; i < 4; ++i) {
        m68k_write16(0xffbfe8 + 2*i, 0xd000 + i*32);
        m68k_write32(0xffd008 + i*32, i < 3 ? 0x10000 + i : 0);
    }
    words(0x92b8, 2, 0);
    assert(m68k_read16(0xffbff0) == 2);
    assert(m68k_read32(0xffd008) == 0x10001 && m68k_read32(0xffd028) == 0x10002);
    assert(!m68k_read32(0xffd048) && m68k_read8(0xffd047) == 128);
}

static void pools(void) {
    prepare();
    static const unsigned lists[][3] = {
        {0xb840, 0xffd4b4, 0xffd318}, {0x2281a, 0xffdc24, 0xffdc08},
        {0x2de6a, 0xffdca0, 0xffdc5c}, {0x4320c, 0xffde58, 0xffdcbc}
    };
    for (unsigned i = 0; i < 4; ++i) {
        m68k_write32(lists[i][1], CTX);
        m68k_write16(lists[i][2], 3);
        run(lists[i][0]);
        assert(!m68k_read32(lists[i][1]) && !m68k_read16(lists[i][2]));
    }
    for (unsigned remove = 0; remove <= 5; ++remove) {
        m68k_write16(0xffdc5c, 5);
        for (unsigned j = 0; j < 5; ++j) m68k_write32(0xffdc60 + 4*j, CTX + 32*j);
        m68k_write16(CTX + 32*remove + 2, 9);
        m68k_write32(SP + 4, CTX + 32*remove);
        run(0x2e020);
        assert(!m68k_read16(CTX + 32*remove + 2));
        unsigned count = m68k_read16(0xffdc5c);
        assert(count == (remove == 5 ? 5 : 4));
        for (unsigned j = 0; j < count; ++j)
            assert(m68k_read32(0xffdc60 + 4*j) == CTX + 32*(j + (j >= remove)));
    }
}

void static_services_tests(void) {
    video();
    waits();
    data_access();
    queries();
    sprites();
    pools();
}
