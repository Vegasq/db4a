/* $124D8. Units run every frame. When the update is not interrupted,
 * D3 rotates through team, building, house, building. A transition
 * takes a separate path that rejoins at the mission check. */
#include "skirmish.h"
#include "unit_internal.h"

enum {
    TRACK_TIMER = 0xffc574, REQUEST = 0xffc14c, STAGE = 0xffc050,
    SCENARIO = 0xffc04c, RUNNING = 0xffc19c, MODE = 0xffc264, PENDING = 0xffc268
};

static uint32_t enter_frame(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x124d8: {
        uint32_t fp = link_frame(8);
        m68k_write32(fp - 4, CPU.d[3]);
        CPU.d[3] = 0;
        m68k_write8(0xffc03c, m68k_read8(0x6cfa2));
        slot_long(m68k_read32(fp + 10));
        push_word(m68k_read16(fp + 8));
        return call(142, 0x16ba4, 0x124fa);
    }
    case 0x124fa:
        CPU.a[7] += 2;
        slot_word(1);
        return call(56, 0x2038c, 0x12506);
    case 0x12506:
        slot_word(3);
        return call(40, 0x43c2, 0x12510);
    case 0x12510: case 0x12604:
        slot_long(m68k_read32(0xffc288));
        return call(56, 0x4320, pc + 12);
    case 0x1251c: return call(28, 0x474c, 0x12522);
    case 0x12522:
        CPU.a[1] = m68k_read32(0xffc278);
        m68k_write32(CPU.a[1] + HOUSE_CREDITS, add32(m68k_read32(CPU.a[1] + HOUSE_CREDITS), 1));
        m68k_write32(0xffc054, add32(m68k_read32(0xffc054), 1));
        m68k_write16(TRACK_TIMER, -1);
        flags_logic16(-1);
        return resume(100, 0x1253a);
    case 0x1253a:
        flags_logic16(m68k_read16(TRACK_TIMER));
        return resume(26, CPU.n ? 0x12542 : 0x1255e);
    case 0x12542: case 0x12616:
        slot_word(4);
        push_word(0);
        return call(54, 0x437e, pc + 14);
    case 0x12550: case 0x12624:
        CPU.a[7] += 2;
        CPU.d[0] = add32(sx16(CPU.d[0]), 8);
        slot_word(CPU.d[0]);
        return call(72, 0xa806, pc + 14);
    case 0x1255e: return call(28, 0x4664, 0x12564);
    case 0x12564:
        slot_long(m68k_read32(0x4aa20));
        return call(56, 0x4c88, 0x12570);
    case 0x12570:
        m68k_write16(0xffc02c, 0);
        cmp16(m68k_read16(REQUEST), 2);
        return resume(54, CPU.z ? 0x12582 : 0x125b4);
    case 0x12582:
        if (skirmish.active) {
            m68k_write16(REQUEST, 0);
            return resume(24, 0x126be);
        }
        m68k_write16(PLAYER_HOUSE, 5);
        flags_logic16(5);
        return call(48, 0x26b86, 0x12590);
    case 0x12590:
        m68k_write16(PLAYER_HOUSE, CPU.d[0]);
        word(0, add16(m68k_read16(STAGE), 1));
        m68k_write16(SCENARIO, CPU.d[0]);
        m68k_write8(0xffbf2b, 0);
        m68k_write16(REQUEST, 1);
        flags_logic16(1);
        return resume(96, 0x125b4);
    case 0x125b4:
        word(0, m68k_read16(PENDING));
        cmp16(CPU.d[0], m68k_read16(MODE));
        return resume(42, CPU.z ? 0x125ca : 0x125c2);
    case 0x125c2:
        slot_word(CPU.d[0]);
        return call(36, 0x203dc, 0x125ca);
    case 0x125ca:
        cmp16(m68k_read16(REQUEST), 1);
        return resume(34, CPU.z ? 0x125d4 : 0x12634);
    case 0x125d4:
        slot_word(0);
        return call(40, 0x203dc, 0x125de);
    case 0x125de:
        slot_word(m68k_read16(SCENARIO));
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(70, 0x264f4, 0x125f0);
    case 0x125f0:
        CPU.a[7] += 2;
        m68k_write16(REQUEST, 0);
        slot_word(4);
        return call(76, 0x203dc, 0x12604);
    case 0x12610: return call(28, 0x4764, 0x12616);
    case 0x12632: return resume(10, 0x126a0);
    default: abort();
    }
}

static uint32_t update_world(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x12634: return call(28, 0x43784, 0x1263a);
    case 0x1263a:
        flags_logic16(m68k_read16(0xffc02c));
        return resume(26, CPU.z ? 0x12642 : 0x1267c);
    case 0x12642:
        byte(0, CPU.d[3]);
        flags_logic8(CPU.d[0]);
        return resume(14, CPU.z ? 0x1265a : 0x12646);
    case 0x12646: case 0x1264c: case 0x12652: {
        unsigned phase = (pc - 0x12640) / 6;
        cmp8(CPU.d[0], phase);
        return resume(22, CPU.z ? 0x1265a + phase*8 : pc + 6);
    }
    case 0x12658: case 0x12660: case 0x12668: case 0x12670: return resume(10, 0x1267a);
    case 0x1265a: return call(28, 0x2e444, 0x12660);
    case 0x12662: case 0x12672: return call(28, 0xbcd8, pc + 6);
    case 0x1266a: return call(28, 0x2375c, 0x12670);
    case 0x12678:
        CPU.d[3] = UINT32_MAX;
        flags_logic32(CPU.d[3]);
        return resume(8, 0x1267a);
    case 0x1267a:
        byte(3, add8(CPU.d[3], 1));
        return resume(8, 0x1267c);
    case 0x1267c: return call(28, 0x5124, 0x12682);
    case 0x12682:
        slot_word(0);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(62, 0x11f34, 0x12692);
    case 0x12692:
        CPU.a[7] += 2;
        return call(44, 0xb224, 0x1269a);
    case 0x1269a: return call(28, 0xb1c2, 0x126a0);
    case 0x126a0:
        flags_logic16(m68k_read16(RUNNING));
        return resume(26, CPU.z ? 0x126b4 : 0x126a8);
    case 0x126a8: return call(28, 0x22aae, 0x126ae);
    case 0x126ae:
        m68k_write16(RUNNING, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(16, 0x126b4);
    case 0x126b4:
        flags_logic16(m68k_read16(RUNNING));
        return resume(26, CPU.z ? 0x126be : 0x1253a);
    case 0x126be:
        CPU.d[3] = m68k_read32(CPU.a[6] - 4);
        flags_logic32(CPU.d[3]);
        return leave_frame(44);
    default: abort();
    }
}

native_fn mission_loop_lookup(uint32_t pc) {
    if (pc < 0x124d8 || pc > 0x126be) return NULL;
    return pc < 0x12634 ? enter_frame : update_world;
}
