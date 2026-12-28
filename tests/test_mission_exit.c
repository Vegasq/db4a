#include "unit_fixture.h"
#include "vdp.h"

enum { STAGE = 0xffc050, OPPONENT = 0xffc27c, HIGHLIGHT = 0xffbf7c };

static void selection(bool win, unsigned player, unsigned opponent, bool held, unsigned stage) {
    prepare();
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    CPU.d[1] = 10;
    CPU.d[3] = 9;
    m68k_write16(PLAYER_HOUSE, player);
    m68k_write16(OPPONENT, opponent);
    m68k_write16(STAGE, stage);
    static const unsigned kind[] = {0, 1, 14, 15, 16, 3};
    for (int i = 0; i < 73; ++i) {
        unsigned b = m68k_read32(BUILDING_TABLE + 4*i);
        m68k_write8(b + HOUSE, i < 5 + held ? opponent : 5);
        m68k_write8(b + OBJECT_TYPE, kind[i < 6 ? i : 0]);
    }
    uint32_t pc = win ? 0x2694e : 0x26a96;
    for (int i = 0; pc != 0x26980; ++i) {
        assert(i < 1000);
        pc = unit_test_step(pc);
    }
    unsigned target = win ? player : opponent;
    if (!win && stage == 7 && opponent < 3 && player == (opponent + 2)%3 && !held)
        target = (opponent + 1)%3;
    unsigned track = win ? (player == 3 ? 10 : 5 + (player + 1)%3) :
                     (stage != 7 || player == 3 ? 9 : 2 + (player + 1)%3);
    assert(m68k_read16(CPU.a[7] + 4) == target);
    assert(m68k_read16(CPU.a[7] + 6) == track);
    pc = m68k_read32(CPU.a[7]);
    CPU.a[7] += 4;
    assert(unit_test_step(pc) == BACK && CPU.a[7] == SP + 4);
}

static void finish(void) {
    prepare();
    vdp_reset();
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write8(0xa01b21, 0);
    init_sprites();
    run(0x9c2a);
    run(0x9bda);
    run(0xb064);
    run(0x20608);
    m68k_write8(HIGHLIGHT, 11);
    m68k_write16(PLAYER_HOUSE, 1);
    m68k_write8(self + OBJECT_TYPE, 0);
    m68k_write8(self + LINKED_UNIT, 7);
    m68k_write8(other + OBJECT_TYPE, 5);
    uint32_t visible = m68k_read32(UNIT_TABLE + 12);
    m68k_write16(visible + OBJECT_FLAGS, 3);
    m68k_write32(visible + POSITION, 0x01800280);
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    unsigned frames = 0, tracks = 0;
    for (uint32_t pc = 0x2694e, i = 0; pc != BACK; ++i) {
        assert(i < 400000);
        if (pc == 0x26a38) {
            assert(m68k_read32(0xffe002) == 0xb540 && !m68k_read8(HIGHLIGHT));
            ++frames;
        }
        if (pc == 0x26a60) {
            assert((uint16_t)CPU.d[4] == 7);
            ++tracks;
        }
        uint32_t next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(CPU.a[7] == SP + 4 && tracks == 1 && frames == 180);
    assert(m68k_read8(HIGHLIGHT) == 11 && VDP.reg[1] == 0x24);
}

void mission_exit_tests(void) {
    for (unsigned player = 0; player < 4; ++player) {
        selection(true, player, 0, false, 3);
        selection(false, player, 0, false, 3);
        for (unsigned enemy = 0; enemy < 4; ++enemy) {
            selection(false, player, enemy, false, 7);
            selection(false, player, enemy, true, 7);
        }
    }
    finish();
    prepare();
    CPU.a[2] = self;
    CPU.a[7] = SP;
    m68k_write8(self + LINKED_UNIT, 255);
    assert(unit_test_step(0x26a02) == 0x26a0a);
    assert(unit_test_step(0x26a0a) == 0x434fc);
    assert(m68k_read32(SP) == self && m68k_read32(SP - 4) == 0x26a12);
}
