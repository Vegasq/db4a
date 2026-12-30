/* $8462 uses the directional nibble as a bytecode index into a row
 * of BRA instructions. Vertical movement wins on diagonals. */
#include "unit_internal.h"
#include "buildmenu.h"

enum { LOCATION = 0xffbf8a, GRID = 0xffbf8e, CURSOR = 0xffbf80,
       CHOICE = 0xffbfa1, PULSE = 0xffbfa8, PREVIEW = 0xffbfba,
       EVENT = 0xffbf2b, TIMER = 0xffc574, ACTIVE = 0xffc578 };

static void point(uint32_t at, unsigned reg) {
    CPU.d[reg] = sx16(m68k_read16(at));
    CPU.d[reg+1] = sx16(m68k_read16(at + 2));
}

static uint32_t direction(void) {
    uint32_t pc = m68k_cur_block;
    /* The command rows have the same instruction spacing. */
    bool port = pc >= 0x916c;
    unsigned offset = port ? 0x916c - 0x8462 : 0;
    switch (pc) {
    case 0x8462: case 0x916c: {
        unsigned input = m68k_read8(0xffe41a) & 15;
        CPU.a[0] = add16(input, input);
        CPU.a[1] -= sx16(CPU.a[1]);
        point(port ? 0xffbfc8 : LOCATION, 0);
        return resume(86, offset + 0x847e + CPU.a[0]);
    }
    case 0x847e: case 0x9188: case 0x8484: case 0x918e: case 0x848c: case 0x9196: case 0x8494: case 0x919e:
    case 0x8496: case 0x91a0: case 0x8498: case 0x91a2: return resume(10, offset + 0x849c);
    case 0x8480: case 0x918a: case 0x8488: case 0x9192: case 0x8490: case 0x919a: return resume(10, offset + 0x84b6);
    case 0x8482: case 0x918c: case 0x848a: case 0x9194: case 0x8492: case 0x919c: return resume(10, offset + 0x84be);
    case 0x8486: case 0x9190: return resume(10, offset + 0x84a4);
    case 0x848e: case 0x9198: return resume(10, offset + 0x84aa);
    case 0x849a: case 0x91a4: return resume(4, pc + 2);
    case 0x849c: case 0x91a6: return call(18, port ? 0x88d6 : 0x7f8c, pc + 4);
    case 0x84a0: case 0x91aa: return resume(10, port ? 0x9266 : 0x8592);
    case 0x84a4: case 0x91ae: case 0x84b6: case 0x91c0: {
        unsigned i = pc == offset + 0x84a4 ? 0 : 1;
        word(i, sub16(CPU.d[i], 1));
        return resume(18, cond_lt() ? offset + 0x849c : pc + 4);
    }
    case 0x84a8: case 0x91b2: return resume(10, offset + 0x84c8);
    case 0x84aa: case 0x91b4: case 0x84be: case 0x91c8: {
        unsigned i = pc == offset + 0x84aa ? 0 : 1;
        word(i, add16(CPU.d[i], 1));
        cmp16(CPU.d[i], i ? (port ? 4 : 6) : 3);
        return resume(30, cond_ge() ? offset + 0x849c : pc + 8);
    }
    case 0x84b2: case 0x91bc: case 0x84ba: case 0x91c4: case 0x84c6: case 0x91d0:
        CPU.a[1] += pc == offset + 0x84b2 ? 2 : pc == offset + 0x84ba ? 4 : 6;
        return resume(pc == offset + 0x84c6 ? 8 : 18, offset + 0x84c8);
    default: abort();
    }
}

/* Look up the offer first, then interpolate toward the coordinates
 * in the icon table. Empty slots leave the selection untouched. */
static uint32_t motion(void) {
    uint32_t pc = m68k_cur_block;
    bool port = pc >= 0x91d2;
    unsigned offset = port ? 0x9204 - 0x8510 : 0;
    switch (pc) {
    case 0x84c8: case 0x91d2:
        save_regs(2, 4, 2, 2);
        word(2, add16(CPU.d[1] * 3, CPU.d[0]));
        CPU.a[0] = port ? 0xffbfcc : GRID;
        CPU.d[3] = m68k_read8(CPU.a[0] + sx16(CPU.d[2]));
        cmp8(CPU.d[3], port ? 255 : 128);
        return resume(124, CPU.z ? offset + 0x856e : pc + 32);
    case 0x91f2:
        m68k_write16(0xffbfc8, CPU.d[0]);
        m68k_write16(0xffbfca, CPU.d[1]);
        CPU.d[4] = CPU.a[1];
        CPU.d[0] = CPU.d[3];
        move_word(0, sx8(CPU.d[0]));
        return call(50, 0x905a, 0x9204);
    case 0x84e8:
        m68k_write16(LOCATION, CPU.d[0]);
        m68k_write16(LOCATION + 2, CPU.d[1]);
        CPU.d[4] = CPU.a[1];
        CPU.d[0] = CPU.d[3];
        m68k_write8(CHOICE, CPU.d[0]);
        cmp8(CPU.d[0], m68k_read8(0xffc618));
        return resume(70, CPU.z ? 0x8502 : 0x8508);
    case 0x8502:
        byte(0, m68k_read8(0xffbfa0));
        flags_logic8(CPU.d[0]);
        return resume(16, 0x8508);
    case 0x8508:
        word(0, sx8(CPU.d[0]));
        CPU.d[1] = 1;
        flags_logic32(1);
        return call(30, 0x8302, 0x8510);
    case 0x8510: case 0x9204:
        CPU.a[0] = sx16(m68k_read16(port ? 0xffbfc6 : CURSOR + 6));
        CPU.a[2] = m68k_read32(CPU.a[0]);
        word(2, lsl16(CPU.d[2], 3));
        CPU.a[1] = port ? 0x4a56e : 0x4a14a;
        point(CPU.a[1] + sx16(CPU.d[2]), 2);
        return resume(82, pc + 22);
    case 0x8526: case 0x921a:
        /* Pointer navigation has no directional interpolation. */
        if (CPU.d[4] == 8) return resume(38, offset + 0x8568);
        point(CPU.a[2], 0);
        return resume(38, pc + 8 + sx16(CPU.d[4]));
    case 0x852e: case 0x9222: return resume(10, offset + 0x854c);
    case 0x8530: case 0x9224: return resume(10, offset + 0x8544);
    case 0x8532: case 0x9226: return resume(10, offset + 0x853c);
    case 0x8534: case 0x9228:
        word(1, add16(CPU.d[1], 3));
        cmp16(CPU.d[1], CPU.d[3]);
        return resume(22, cond_lt() ? offset + 0x8552 : pc + 6);
    case 0x853c: case 0x9230:
        word(1, sub16(CPU.d[1], 3));
        cmp16(CPU.d[1], CPU.d[3]);
        return resume(22, cond_gt() ? offset + 0x8552 : pc + 6);
    case 0x8544: case 0x9238:
        word(0, add16(CPU.d[0], 4));
        cmp16(CPU.d[0], CPU.d[2]);
        return resume(22, cond_lt() ? offset + 0x8552 : pc + 6);
    case 0x853a: case 0x922e: case 0x8542: case 0x9236: case 0x854a: case 0x923e:
        return resume(10, offset + 0x8568);
    case 0x854c: case 0x9240:
        word(0, sub16(CPU.d[0], 4));
        cmp16(CPU.d[0], CPU.d[2]);
        return resume(22, offset + (cond_lt() ? 0x8568 : 0x8552));
    case 0x8552: case 0x9246:
        m68k_write16(CPU.a[2], CPU.d[0]);
        m68k_write16(CPU.a[2] + 2, CPU.d[1]);
        return call(38, port ? 0x8896 : 0x7f4a, pc + 8);
    case 0x855a: case 0x924e:
        m68k_write8(EVENT, -1);
        flags_logic8(-1);
        return call(38, port ? 0x88d6 : 0x7f8c, pc + 12);
    case 0x8566: case 0x925a: return resume(10, offset + 0x8526);
    case 0x8568: case 0x925c:
        m68k_write16(CPU.a[2], CPU.d[2]);
        m68k_write16(CPU.a[2] + 2, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(20, pc + 6);
    case 0x9262:
        restore_regs(2, 4, 2, 2);
        return resume(44, 0x9266);
    case 0x856e:
        restore_regs(2, 4, 2, 2);
        CPU.a[0] = sx16(m68k_read16(PREVIEW));
        m68k_write8(CPU.a[0] + 7, m68k_read8(CPU.a[0] + 7) | 128);
        CPU.d[0] = m68k_read32(CURSOR);
        cmp32(CPU.d[0], m68k_read32(0x4a152));
        return resume(132, CPU.z ? 0x858c : 0x8592);
    case 0x858c:
        CPU.z = !(m68k_read8(CPU.a[0] + 7) & 128);
        m68k_write8(CPU.a[0] + 7, m68k_read8(CPU.a[0] + 7) & 127);
        return resume(22, 0x8592);
    default: abort();
    }
}

static uint32_t pulse(void) {
    uint32_t pc = m68k_cur_block;
    bool port = pc >= 0x9266;
    switch (pc) {
    case 0x8592: case 0x9266: {
        uint32_t counter = port ? 0xffc008 : PULSE;
        uint16_t tick = m68k_read16(counter) + 1;
        m68k_write16(counter, tick);
        uint8_t color = m68k_read8((port ? 0x92b4 : 0x85dc) + ((tick >> 3) & 3));
        word(0, add16(color, color << 4));
        CPU.a[0] = 0x49fbc;
        CPU.a[1] = 0xff0000;
        move_word(1, 383);
        return resume(146, pc + 44);
    }
    case 0x85be: case 0x9292:
        byte(2, m68k_read8(CPU.a[0]++));
        flags_logic8(CPU.d[2]);
        return resume(18, pc + (CPU.z ? 6 : 4));
    case 0x85c2: case 0x9296:
        byte(2, CPU.d[0]);
        flags_logic8(CPU.d[2]);
        return resume(4, pc + 2);
    case 0x85c4: case 0x9298:
        m68k_write8(CPU.a[1]++, CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(18, dbra_word(1) ? pc - 6 : pc + 6);
    case 0x85ca: case 0x929e:
        CPU.a[0] = 0xff0000;
        CPU.d[0] = 2;
        CPU.d[1] = 0x7c0000c0;
        flags_logic32(CPU.d[1]);
        if (port) return call(64, 0x38e, 0x92b0);
        return resume(56, 0x38e);
    case 0x92b0: return resume(10, 0x8896);
    default: abort();
    }
}

native_fn catalog_input_lookup(uint32_t pc) {
    if (pc >= 0x916c && pc <= 0x91d0) return direction;
    if (pc >= 0x91d2 && pc <= 0x9262) return motion;
    if (pc >= 0x9266 && pc <= 0x92b0) return pulse;
    if (pc >= 0x8462 && pc <= 0x84c6) return direction;
    if (pc >= 0x84c8 && pc <= 0x858c) return motion;
    if (pc >= 0x8592 && pc <= 0x85ca) return pulse;
    return NULL;
}

/* The caller retains the palette and VBlank hook across this modal
 * screen. Subtract time spent in both transitions from the music timer. */
static uint32_t modal(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x287d8:
        save_regs(3, 5, 2, 3);
        CPU.a[7] -= 8;
        return call(96, 0x433c, 0x287e4);
    case 0x287e4: case 0x28968:
        CPU.d[4] = CPU.d[0];
        flags_logic32(CPU.d[4]);
        return call(32, 0x4330, pc + 8);
    case 0x287ec: case 0x28970: return call(28, 0x4342, pc + 6);
    case 0x287f2:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x4792, 0x287fc);
    case 0x287fc:
        CPU.d[5] = CPU.d[0];
        flags_logic32(CPU.d[5]);
        return call(32, 0x20060, 0x28804);
    case 0x28804:
        slot_word(30);
        push_word(20);
        return call(54, 0xc7e82, 0x28812);
    case 0x28812:
        CPU.a[7] += 2;
        slot_word(1);
        return call(56, 0x43a2, 0x2881e);
    case 0x2881e:
        slot_word(5);
        return call(40, 0xc7d0e, 0x28828);
    case 0x28828:
        CPU.a[2] = CPU.a[0];
        slot_long(CPU.a[2]);
        return call(44, 0x809c, 0x28832);
    case 0x28832: case 0x28948: return call(28, 0x7f4a, pc + 6);
    case 0x28838:
        slot_word(0);
        return call(40, 0x7e8e, 0x28842);
    case 0x28842: return call(28, 0x4352, 0x28848);
    case 0x28848:
        slot_long(CPU.a[2]);
        return call(40, 0x43ce, 0x28850);
    case 0x28850:
        menus_open(MENU_BUILD);
        slot_word(240);
        return call(40, 0x439a, 0x2885a);
    case 0x2885a: case 0x288f4:
        CPU.d[0] = pc == 0x2885a ? 44 : 25;
        slot_long(CPU.d[0]);
        return call(48, 0x2ddae, pc + 10);
    case 0x28864: case 0x28962: case 0x289fc:
        return call(28, 0x433c, pc + 6);
    case 0x2886a: case 0x28a02:
        CPU.d[4] -= CPU.d[0];
        m68k_write16(TIMER, add16(m68k_read16(TIMER), CPU.d[4]));
        if (pc == 0x2886a) return resume(24, 0x28872);
        move_word(0, CPU.d[3]);
        CPU.a[7] += 8;
        restore_regs(3, 5, 2, 3);
        return return_to_caller(112);
    case 0x28872: return call(28, 0x4d46, 0x28878);
    case 0x28878: {
        uint32_t next = buildmenu_input(MENU_BUILD);
        if (next) return next;
        word(0, m68k_read8(EVENT));
        cmp16(CPU.d[0], 'A');
        return resume(42, CPU.z ? 0x28894 : 0x28886);
    }
    case 0x28886: case 0x2888c:
        cmp16(CPU.d[0], pc == 0x28886 ? 'B' : 'C');
        return resume(22, CPU.z ? 0x288fe : pc + 6);
    case 0x28892: return resume(10, 0x288e4);
    case 0x28894: return call(28, 0x7f6e, 0x2889a);
    case 0x2889a:
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], -4);
        return resume(26, CPU.z ? 0x288a2 : 0x288aa);
    case 0x288a2: case 0x288b0:
        flags_logic8(m68k_read8(pc == 0x288a2 ? 0xffbfb4 : 0xffbfb5));
        return resume(26, CPU.z ? 0x288d8 : pc + 8);
    case 0x288aa:
        cmp16(CPU.d[3], -5);
        return resume(22, CPU.z ? 0x288b0 : 0x288b8);
    case 0x288b8:
        CPU.a[1] = m68k_read32(ACTIVE);
        cmp8(m68k_read8(CPU.a[1] + OBJECT_TYPE), 5);
        return resume(50, CPU.z ? 0x288c6 : 0x28906);
    case 0x288c6:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x288d0 : 0x288ca);
    case 0x288ca:
        cmp16(CPU.d[3], 1);
        return resume(22, CPU.z ? 0x288d0 : 0x28906);
    case 0x288d0:
        flags_logic16(m68k_read16(0xffc728));
        return resume(26, CPU.z ? 0x288d8 : 0x28906);
    case 0x288d8:
        slot_word(47);
        return call(40, 0xa7d8, 0x288e2);
    case 0x288e2: return resume(10, 0x288fe);
    case 0x288e4: return call(28, 0x8462, 0x288ea);
    case 0x288ea:
        cmp8(m68k_read8(EVENT), 255);
        return resume(34, CPU.z ? 0x288f4 : 0x288fe);
    case 0x288fe:
        m68k_write8(EVENT, 0);
        flags_logic8(0);
        return resume(20, 0x28906);
    case 0x28906:
        flags_logic16(m68k_read16(TIMER));
        return resume(26, CPU.n ? 0x2890e : 0x2892a);
    case 0x2890e:
        slot_word(4);
        push_word(0);
        return call(54, 0x437e, 0x2891c);
    case 0x2891c:
        CPU.a[7] += 2;
        CPU.d[0] = add32(sx16(CPU.d[0]), 8);
        slot_word(CPU.d[0]);
        return call(72, 0xa806, 0x2892a);
    case 0x2892a:
        slot_word(0);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(62, 0x11f34, 0x2893a);
    case 0x2893a:
        CPU.a[7] += 2;
        return call(44, 0x7f8c, 0x28942);
    case 0x28942: return call(28, 0x85ea, 0x28948);
    case 0x2894e:
        flags_logic8(m68k_read8(EVENT));
        return resume(26, CPU.z ? 0x28872 : 0x28958);
    case 0x28958:
        menus_close();
        slot_word(38);
        return call(40, 0xa7d8, 0x28962);
    case 0x28976:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, 0x28982);
    case 0x28982:
        CPU.a[7] += 2;
        m68k_write8(0xffbf7f, 1);
        slot_long(CPU.d[5]);
        return call(76, 0x4792, 0x28994);
    case 0x28994: return call(28, 0xa41e, 0x2899a);
    case 0x2899a:
        flags_logic32(m68k_read32(0xffc260));
        return resume(30, CPU.z ? 0x289aa : 0x289a2);
    case 0x289a2:
        slot_long(CPU.a[3]);
        return call(40, 0x1220c, 0x289aa);
    case 0x289aa:
        flags_logic32(m68k_read32(ACTIVE));
        return resume(30, CPU.z ? 0x289d6 : 0x289b2);
    case 0x289b2:
        CPU.a[1] = m68k_read32(ACTIVE);
        cmp8(m68k_read8(CPU.a[1] + OBJECT_TYPE), 8);
        return resume(50, CPU.z ? 0x289c0 : 0x289d6);
    case 0x289c0: case 0x289c6:
        cmp16(CPU.d[3], pc == 0x289c0 ? 1 : 14);
        return resume(22, CPU.z ? 0x289d0 : pc + 6);
    case 0x289cc:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x289d0 : 0x289d6);
    case 0x289d0: return call(28, 0x9cdc, 0x289d6);
    case 0x289d6:
        CPU.d[0] = 0;
        m68k_write8(0xffbf7f, 0);
        m68k_write8(EVENT, 0);
        slot_word(4);
        return call(80, 0xc7d0e, 0x289ee);
    case 0x289ee:
        slot_long(CPU.a[0]);
        return call(40, 0x4320, 0x289f6);
    case 0x289f6: return call(28, 0x4764, 0x289fc);
    default: abort();
    }
}

native_fn catalog_modal_lookup(uint32_t pc) {
    return pc >= 0x287d8 && pc <= 0x28a02 ? modal : NULL;
}
