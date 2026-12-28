#include "unit_fixture.h"

void team_tick_tests(void) {
    enum { TICK = 0x2e444, TEAM = 0xff7300, IP = TEAM + 30, CODE = 0xff7400 };
    for (unsigned i = 0; i < 5; ++i) {
        prepare();
        m68k_write32(0xffc598, 30);
        m68k_write16(0xffdc5c, 2);
        m68k_write32(0xffdc60, TEAM);
        m68k_write32(0xffdc64, TEAM + 84);
        m68k_write16(TEAM + 84 + TEAM_HOUSE, 1);
        m68k_write16(TEAM + 84 + 28, 1);
        m68k_write16(HOUSE_BASE + 4, i ? 9 : 1);
        m68k_write16(HOUSE_BASE + 74, 9);
        m68k_write16(0xffc02c, i == 1);
        if (i >= 3) {
            m68k_write32(IP, CODE);
            m68k_write32(IP + 4, INFO);
            m68k_write8(IP + 11, 15);
            m68k_write32(INFO + 4, CODE);
            m68k_write16(CODE, i == 3 ? 0x8001 : 0x5200);
        }
        run(TICK);
        uint32_t due = m68k_read32(0xffdca4);
        assert(due >= 35 && due <= 42);
        bool stop = i == 1 || i == 4;
        assert(m68k_read32(CURRENT_TEAM) == TEAM + (stop ? 0 : 84));
        assert(m68k_read16(TEAM + 84 + 28) == stop);
        assert(m68k_read32(IP) == (i == 3 ? CODE + 2 : 0));
        run(TICK);
        assert(m68k_read32(0xffdca4) == due);
    }
}
