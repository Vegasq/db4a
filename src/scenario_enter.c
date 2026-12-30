/* $264F4..$2694C. The campaign caller passes house then mission.
 * The loader itself expects mission then house. While the world is
 * being built, nonzero LOAD_DEPTH suppresses normal visibility rules. */
#include "skirmish.h"
#include "unit_internal.h"

enum { LOAD_DEPTH = 0xffc148, MODE = 0xffc264, CURSOR = 0xffc248,
       ACTIVE_TYPE = 0xffc170, ACTIVE_ID = 0xffc178, ACTIVE_OBJECT = 0xffc174 };

static uint32_t enter(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x264f4:
        save_regs(3, 4, 1, 0);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[7] + 16));
        word(4, m68k_read16(CPU.a[7] + 18));
        cmp16(CPU.d[4], 9);
        return resume(90, cond_hi() ? 0x26522 : 0x26508);
    case 0x26508: case 0x26512:
        if (pc == 0x26512) CPU.a[7] += 2;
        slot_word(CPU.d[4]);
        push_word(CPU.d[3]);
        /* Skip the campaign briefing, but keep its video reset. Otherwise
         * the title's 128-cell planes corrupt Options and the HUD. */
        if (pc == 0x26508) return call(46, skirmish.active ? 0x24484 : 0x1f3e6, 0x26512);
        return call(62, 0x2653c, 0x2651e);
    case 0x2651e:
        CPU.a[7] += 2;
        return resume(26, 0x26534);
    case 0x26522:
        slot_word(CPU.d[3]);
        return call(36, 0x12730, 0x2652a);
    case 0x2652a:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x4a00, 0x26534);
    case 0x26534:
        CPU.a[7] += 4;
        restore_regs(3, 4, 1, 0);
        return return_to_caller(60);
    case 0x2653c:
        link_frame(4);
        push_word(-2);
        return call(62, 0xa8de, 0x2654a);
    case 0x2654a:
        CPU.a[7] += 2;
        return call(44, 0x2687a, 0x26552);
    case 0x26552:
        m68k_write16(LOAD_DEPTH, add16(m68k_read16(LOAD_DEPTH), 1));
        push_word(m68k_read16(CPU.a[6] + 8));
        push_word(m68k_read16(CPU.a[6] + 10));
        return call(84, 0x16098, 0x26566);
    case 0x26566:
        CPU.a[7] += 4;
        return call(44, 0x26578, 0x2656e);
    case 0x2656e:
        m68k_write16(LOAD_DEPTH, sub16(m68k_read16(LOAD_DEPTH), 1));
        return leave_frame(48);
    default: abort();
    }
}

static uint32_t reset(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2687a:
        CPU.d[0] = 0;
        push_long(0);
        return call(64, 0x4313c, 0x26886);
    case 0x26886: case 0x26890: case 0x2689a:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, pc == 0x26886 ? 0xb7fe : pc == 0x26890 ? 0x2de28 : 0x227b4, pc + 10);
    case 0x268a4: return call(28, 0x45fc, 0x268aa);
    case 0x268aa: return call(28, 0x45de, 0x268b0);
    case 0x268b0:
        m68k_write32(0xffc054, 0);
        m68k_write16(0xffbf88, 0);
        slot_long(56);
        CPU.d[0] = UINT32_MAX;
        push_long(CPU.d[0]);
        save(0xffc2a0);
        return call(142, 0x49cd4, 0x268d2);
    case 0x268d2: case 0x268e8:
        CPU.a[7] += 8;
        slot_long(pc == 0x268d2 ? 108 : 73);
        CPU.d[0] = pc == 0x268d2 ? UINT32_MAX : 0;
        push_long(CPU.d[0]);
        save(pc == 0x268d2 ? 0xffc2d8 : 0xffc868);
        return call(114, 0x49cd4, pc + 22);
    case 0x268fe:
        CPU.a[7] += 8;
        slot_word(-2);
        return call(56, 0xa8de, 0x2690a);
    case 0x2690a:
        result(0);
        m68k_write16(0xffc1a4, 0);
        m68k_write32(0xffc1a0, 0);
        m68k_write32(0xffc18c, 0);
        m68k_write16(0xffc190, -1);
        m68k_write16(ACTIVE_TYPE, -1);
        m68k_write32(ACTIVE_OBJECT, 0);
        m68k_write16(0xffc180, 0);
        m68k_write16(0xffc184, -1);
        m68k_write16(0xffc188, 0);
        CPU.a[7] += 4;
        return return_to_caller(216);
    default: abort();
    }
}

/* Reconcile cell occupancy with the active lists before resuming
 * object scripts. Bit 3 requests a visibility update for this cell. */
static uint32_t cells(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26578:
        save_regs(3, 5, 2, 2);
        CPU.a[7] -= 4;
        m68k_write16(LOAD_DEPTH, add16(m68k_read16(LOAD_DEPTH), 1));
        word(5, m68k_read16(MODE));
        m68k_write16(MODE, 0);
        flags_logic16(0);
        return call(144, 0xb790, 0x26598);
    case 0x26598: return call(28, 0x4318e, 0x2659e);
    case 0x2659e: return call(28, 0x2dde4, 0x265a4);
    case 0x265a4:
        CPU.d[4] = CPU.d[3] = 0;
        flags_logic32(0);
        return resume(12, 0x265a8);
    case 0x265a8: case 0x265ce:
        slot_word(CPU.d[3]);
        return call(36, pc == 0x265a8 ? 0x1a934 : 0x1a96e, pc + 8);
    case 0x265b0: case 0x265d6:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? pc + 18 : pc + 6);
    case 0x265b6: case 0x265dc:
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 1);
        return resume(38, CPU.z ? pc + 12 : pc + 24);
    case 0x265c2: case 0x265e8: case 0x265f4: {
        CPU.a[1] = m68k_read32(TILE_MAP);
        uint32_t addr = CPU.a[1] + CPU.d[4] + 2;
        uint8_t mask = pc == 0x265c2 ? 16 : pc == 0x265e8 ? 32 : 8;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & mask);
        if (pc == 0x265f4) return resume(48, CPU.z ? 0x26612 : 0x26602);
        m68k_write8(addr, flags & ~mask);
        return resume(44, pc + 12);
    }
    case 0x26602:
        slot_word(m68k_read16(PLAYER_HOUSE));
        push_word(CPU.d[3]);
        return call(58, 0x1a9a8, 0x26610);
    case 0x26610:
        CPU.a[7] += 2;
        return resume(16, 0x26612);
    case 0x26612:
        CPU.d[4] += 4;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 4096);
        return resume(46, cond_lt() ? 0x265a8 : 0x2661c);
    default: abort();
    }
}

/* Restart visible objects, validate starport links and choose each
 * house's rally position. Update the saved pointer on the guest stack
 * too, since that scratch slot remains visible after the return. */
static uint32_t objects(void) {
    uint32_t pc = m68k_cur_block, object = CPU.a[2];
    switch (pc) {
    case 0x2661c: case 0x26670:
        slot_word(-1);
        push_word(-1);
        CPU.d[0] = 0;
        push_long(0);
        return call(76, pc == 0x2661c ? 0x4321c : 0xb850, pc + 16);
    case 0x2662c: case 0x26680:
        CPU.a[7] += 6;
        return resume(26, pc == 0x2662c ? 0x2666a : 0x2677e);
    case 0x26630: case 0x26686:
        test_word_bit(object + OBJECT_FLAGS, 4);
        if (pc == 0x26630) return resume(38, CPU.z ? 0x2663c : 0x26660);
        return resume(38, CPU.z ? 0x26694 : 0x26774);
    case 0x2663c:
        word(0, sx8(m68k_read8(object + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x2664a : 0x26660);
    case 0x2664a:
        slot_long(object);
        return call(40, 0x4870a, 0x26652);
    case 0x26652:
        slot_long(object);
        push_word(1);
        return call(54, 0x19b48, 0x2665e);
    case 0x2665e:
        CPU.a[7] += 2;
        return resume(16, 0x26660);
    case 0x26660: case 0x26774:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, pc == 0x26660 ? 0x43246 : 0xb87a, pc + 10);
    case 0x2666a: case 0x2677e:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        if (pc == 0x2666a) return resume(18, CPU.z ? 0x26670 : 0x26630);
        return resume(18, CPU.z ? 0x26786 : 0x26686);
    case 0x26694:
        slot_long(object);
        return call(40, 0x1086c, 0x2669c);
    case 0x2669c:
        cmp8(m68k_read8(object + OBJECT_TYPE), 11);
        return resume(30, CPU.z ? 0x266a4 : 0x26704);
    case 0x266a4:
        cmp8(m68k_read8(object + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x26704 : 0x266ac);
    case 0x266ac:
        word(0, sx8(m68k_read8(object + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, 0x43656, 0x266ba);
    case 0x266ba:
        CPU.d[0] = m68k_read16(CPU.a[0] + OBJECT_FLAGS) & 5;
        cmp32(CPU.d[0], 5);
        return resume(68, CPU.z ? 0x266da : 0x266cc);
    case 0x266cc:
        m68k_write8(object + LINKED_UNIT, -1);
        m68k_write16(object + 86, 0);
        flags_logic16(0);
        return resume(42, 0x26704);
    case 0x266da:
        slot_word(2);
        push_long(object);
        return call(54, 0xfa0e, 0x266e6);
    case 0x266e6:
        CPU.a[7] += 4;
        flags_logic16(m68k_read16(object + 86));
        return resume(38, CPU.z ? 0x26704 : 0x266ee);
    case 0x266ee:
        word(0, m68k_read16(object + 86));
        cmp16(CPU.d[0], 1);
        return resume(34, cond_le() ? 0x266fe : 0x266f8);
    case 0x266f8:
        move_word(2, m68k_read16(object + 86));
        return resume(22, 0x26700);
    case 0x266fe:
        CPU.d[2] = 1;
        flags_logic32(1);
        return resume(8, 0x26700);
    case 0x26700:
        m68k_write16(object + 86, CPU.d[2]);
        flags_logic16(CPU.d[2]);
        return resume(12, 0x26704);
    case 0x26704:
        word(0, sx8(m68k_read8(object + OBJECT_TYPE)));
        slot_word(CPU.d[0]);
        save(object + 22);
        return call(76, 0x16e9c, 0x26716);
    case 0x26716:
        CPU.a[7] += 4;
        cmp8(m68k_read8(object + OBJECT_TYPE), 2);
        return resume(46, CPU.z ? 0x26720 : 0x26740);
    case 0x26720: case 0x26754:
        save(object);
        word(0, sx8(m68k_read8(object + HOUSE)));
        push_word(CPU.d[0]);
        return call(68, 0x2291e, pc + 16);
    case 0x26730: case 0x26764: {
        CPU.a[7] += 2;
        CPU.a[1] = CPU.a[0];
        slot_long(add32(m68k_read32(CPU.a[7]), POSITION));
        CPU.a[0] = restore();
        uint32_t pos = m68k_read32(CPU.a[0]);
        m68k_write32(CPU.a[1] + 34, pos);
        flags_logic32(pos);
        return resume(88, pc + 16);
    }
    case 0x26740:
        word(0, sx8(m68k_read8(object + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0x2674e);
    case 0x2674e:
        flags_logic32(m68k_read32(CPU.a[0] + 34));
        return resume(26, CPU.z ? 0x26754 : 0x26774);
    default: abort();
    }
}

static uint32_t finish(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26786: case 0x267ae:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, pc == 0x26786 ? 0x2295a : 0x2297a, pc + 10);
    case 0x26790:
        return resume(10, 0x267b8);
    case 0x26792:
        slot_word(m68k_read16(CPU.a[2]));
        return call(40, 0xfa28, 0x2679a);
    case 0x2679a:
        m68k_write32(CPU.a[2] + 14, CPU.d[0]);
        slot_word(m68k_read16(CPU.a[2]));
        return call(56, 0x235de, 0x267a6);
    case 0x267a6:
        slot_word(m68k_read16(CPU.a[2]));
        return call(40, 0x1048c, 0x267ae);
    case 0x267b8:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x267be : 0x26792);
    case 0x267be:
        m68k_write8(0xffbe9c, 0);
        m68k_write16(0xffc05c, 0x2ab);
        slot_word(m68k_read16(CURSOR));
        return call(88, 0x11e78, 0x267da);
    case 0x267da:
        cmp16(m68k_read16(ACTIVE_ID), -1);
        return resume(34, CPU.z ? 0x267f8 : 0x267e4);
    case 0x267e4:
        slot_word(m68k_read16(ACTIVE_ID));
        return call(48, 0xbafe, 0x267f0);
    case 0x267f0:
        m68k_write32(ACTIVE_OBJECT, CPU.a[0]);
        flags_logic32(CPU.a[0]);
        return resume(30, 0x26800);
    case 0x267f8:
        result(0);
        m68k_write32(ACTIVE_OBJECT, 0);
        return resume(28, 0x26800);
    case 0x26800:
        cmp16(m68k_read16(ACTIVE_TYPE), -1);
        return resume(34, CPU.z ? 0x2680a : 0x26818);
    case 0x2680a:
        slot_word(m68k_read16(CURSOR));
        return call(48, 0x1a96e, 0x26816);
    case 0x26816:
        result(CPU.a[0]);
        return resume(4, 0x26818);
    case 0x26818:
        CPU.d[0] = 0;
        m68k_write16(0xffc348, 0);
        m68k_write32(SELECTED_UNIT, 0);
        m68k_write32(0xffc578, 0);
        m68k_write32(0xffc260, 0);
        CPU.d[2] = add32(m68k_read32(0xffc598), 70);
        m68k_write32(0xffc150, CPU.d[2]);
        m68k_write16(0xffc26c, 1);
        m68k_write32(0xffc058, 65535);
        slot_word(2);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(258, 0x11f34, 0x26866);
    case 0x26866:
        CPU.a[7] += 6;
        m68k_write16(MODE, CPU.d[5]);
        m68k_write16(LOAD_DEPTH, sub16(m68k_read16(LOAD_DEPTH), 1));
        restore_regs(3, 5, 2, 2);
        return return_to_caller(112);
    default: abort();
    }
}

native_fn scenario_enter_lookup(uint32_t pc) {
    if (pc < 0x264f4 || pc > 0x2690a) return NULL;
    if (pc < 0x26578) return enter;
    if (pc < 0x2661c) return cells;
    if (pc < 0x26786) return objects;
    if (pc < 0x2687a) return finish;
    return reset;
}
