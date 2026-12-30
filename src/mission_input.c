/* Frame timing and the two input readers. Mission input consumes the
 * action staged by VBlank. Menus poll both controllers directly. */
#include "unit_internal.h"
#include "battle.h"

enum {
    HANDLER = 0xffe002, FRAME = 0xffe006, PREVIOUS = 0xffe008, ELAPSED = 0xfffffe,
    COUNTDOWN = 0xffc574, HIGHLIGHT = 0xffbf88, BLOCKED = 0xffbe9c,
    PENDING = 0xffbf2a, BUTTON = 0xffbf2b, CURSOR = 0xffbf12, VIEW = 0xffe3be,
    SCROLL = 0xffe3ec, VELOCITY = 0xffbf32, OUTLINE = 0x608e, PLAY = 0x6d0c
};

/* $4664. BGE compares two signed words, including overflow. In particular
 * $7fff -> $8000 leaves $10001 in D0 and one in the elapsed word. */
static uint32_t frame_time(void) {
    switch (m68k_cur_block) {
    case 0x4664:
        word(0, m68k_read16(PREVIOUS));
        cmp16(CPU.d[0], m68k_read16(FRAME));
        return resume(34, CPU.z ? 0x466e : 0x4672);
    case 0x466e: return call(24, 0xfd4, 0x4672);
    case 0x4672:
        CPU.d[0] = sub16(m68k_read16(FRAME), m68k_read16(PREVIOUS));
        return resume(42, cond_ge() ? 0x4684 : 0x467e);
    case 0x467e:
        CPU.d[0] = add32(CPU.d[0], 0x10000);
        return resume(24, 0x4684);
    case 0x4684:
        m68k_write16(ELAPSED, CPU.d[0]);
        m68k_write16(COUNTDOWN, sub16(m68k_read16(COUNTDOWN), CPU.d[0]));
        flags_logic16(m68k_read16(HIGHLIGHT));
        return resume(54, cond_le() ? 0x469c : 0x4696);
    case 0x4696:
        m68k_write16(HIGHLIGHT, sub16(m68k_read16(HIGHLIGHT), CPU.d[0]));
        return resume(16, 0x469c);
    case 0x469c: {
        uint16_t frame = m68k_read16(FRAME);
        m68k_write16(PREVIOUS, frame);
        flags_logic16(frame);
        return return_to_caller(36);
    }
    default: abort();
    }
}

static uint32_t consume_input(void) {
    switch (m68k_cur_block) {
    case 0x4c88:
        flags_logic8(m68k_read8(BLOCKED));
        return resume(26, CPU.z ? 0x4c90 : 0x4cae);
    case 0x4c90: return call(28, 0xe260, 0x4c96);
    case 0x4c96:
        /* Complete one native command and targeting pass per recipient.
         * Consume the physical button latch just once for the group. */
        if (battle_next_order()) return call(28, 0xe260, 0x4c96);
        {
            uint32_t unit;
            uint16_t arg;
            uint32_t routine = battle_followup(&unit, &arg);
            if (routine) {
                push_word(arg);
                push_long(unit);
                return call(64, routine, 0x4c96);
            }
        }
        CPU.cycles += 70;
        CPU.a[7] -= 2;
        m68k_write16(CPU.a[7], get_sr());
        set_sr(0x2700);
        m68k_write8(BUTTON, m68k_read8(PENDING));
        m68k_write8(PENDING, 0);
        restore_sr();
        return 0x4cae;
    case 0x4cae: return call(28, 0x294be, 0x4cb4);
    case 0x4cb4: return return_to_caller(16);
    default: abort();
    }
}

/* Switching to the building outline snaps the world position to the
 * 32-pixel grid. A second request leaves the cursor and velocity alone. */
static uint32_t select_handler(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x4cbe:
        cmp32(m68k_read32(HANDLER), OUTLINE);
        return resume(44, CPU.z ? 0x4d14 : 0x4cc8);
    case 0x4d16:
        cmp32(m68k_read32(HANDLER), PLAY);
        return resume(44, CPU.z ? 0x4d44 : 0x4d20);
    case 0x4cc8: case 0x4d20: {
        bool place = pc == 0x4cc8;
        CPU.cycles += place ? 322 : 130;
        if (place) {
            save(CPU.a[6]);
            save(CPU.a[5]);
            save(CPU.d[7]);
        }
        mask_interrupts();
        if (place) {
            uint32_t view = m68k_read32(VIEW);
            uint32_t world = m68k_read32(CURSOR) + view;
            m68k_write32(CURSOR, (world & 0xffe0ffe0u) - view);
        }
        CPU.d[0] = 0;
        CPU.a[0] = VELOCITY + 10;
        m68k_write16(VELOCITY, 0);
        m68k_write32(VELOCITY + 2, 0);
        m68k_write32(VELOCITY + 6, 0);
        if (place) m68k_write16(0xffbf26, 0);
        m68k_write8(PENDING, 0);
        m68k_write32(HANDLER, place ? OUTLINE : PLAY);
        restore_sr();
        if (place) {
            CPU.d[7] = restore();
            CPU.a[5] = restore();
            CPU.a[6] = restore();
        }
        return place ? 0x4d14 : 0x4d44;
    }
    case 0x4d14: case 0x4d44: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t pressed(unsigned bit, uint32_t yes, uint32_t no) {
    CPU.z = !(CPU.d[0] & (1 << bit));
    return resume(18, CPU.z ? no : yes);
}

static uint32_t key(unsigned code, unsigned cycles) {
    result(code);
    return resume(cycles, 0x4da0);
}

/* $4D46. Convert the first active bit in menu priority order to ASCII. */
static uint32_t menu_button(void) {
    switch (m68k_cur_block) {
    case 0x4d46: return call(24, 0xec0, 0x4d4a);
    case 0x4d4a: return pressed(7, 0x4d50, 0x4d54);
    case 0x4d50: return key('S', 18);
    case 0x4d54: return pressed(6, 0x4d5a, 0x4d5e);
    case 0x4d5a: return key('A', 18);
    case 0x4d5e: return pressed(4, 0x4d64, 0x4d68);
    case 0x4d64: return key('B', 18);
    case 0x4d68: return pressed(5, 0x4d6e, 0x4d72);
    case 0x4d6e: return key('C', 18);
    case 0x4d72: return pressed(0, 0x4d7a, 0x4d7e);
    case 0x4d7a: return key('U', 18);
    case 0x4d7e: return pressed(1, 0x4d86, 0x4d8a);
    case 0x4d86: return key('D', 18);
    case 0x4d8a: return pressed(2, 0x4d92, 0x4d96);
    case 0x4d92: return key('L', 18);
    case 0x4d96: return pressed(3, 0x4d9e, 0x4da0);
    case 0x4d9e: return key('R', 8);
    case 0x4da0:
        m68k_write8(BUTTON, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return return_to_caller(32);
    default: abort();
    }
}

static uint32_t cursor_state(void) {
    switch (m68k_cur_block) {
    case 0x4da8:
        CPU.d[0] = m68k_read32(CPU.a[7] + 4);
        CPU.d[1] = m68k_read32(CPU.a[7] + 8);
        CPU.a[0] = CURSOR;
        m68k_write32(CURSOR + 8, CPU.d[0]);
        m68k_write32(CURSOR + 12, CPU.d[1]);
        flags_logic32(CPU.d[1]);
        return return_to_caller(100);
    case 0x4dc2: {
        unsigned cell = m68k_read16(CPU.a[7] + 4);
        uint32_t world = ((cell & 63u) << 21) | ((cell & 0xfc0u) >> 1);
        CPU.d[0] = sub32(world, m68k_read32(SCROLL));
        m68k_write32(CURSOR, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return return_to_caller(136);
    }
    case 0x4de4:
        move_word(0, m68k_read16(0xffbf60));
        return resume(26, CPU.z ? 0x4e28 : 0x4dec);
    case 0x4dec:
        flags_logic32(m68k_read32(0xffbf08));
        return resume(30, CPU.z ? 0x4e00 : 0x4df6);
    case 0x4df6: {
        uint8_t flags = m68k_read8(0xffbf0d);
        CPU.z = !(flags & 2);
        m68k_write8(0xffbf0d, flags | 2);
        return return_to_caller(40);
    }
    case 0x4e00:
        CPU.a[0] = sx16(CPU.d[0]);
        return resume(20, 0x13e4);
    case 0x4e28: return return_to_caller(16);
    default: abort();
    }
}

native_fn mission_input_lookup(uint32_t pc) {
    if (pc >= 0x4664 && pc <= 0x469c) return frame_time;
    if (pc >= 0x4c88 && pc <= 0x4cb4) return consume_input;
    if (pc >= 0x4cbe && pc <= 0x4d44) return select_handler;
    if (pc >= 0x4d46 && pc <= 0x4da0) return menu_button;
    if (pc >= 0x4da8 && pc <= 0x4e28) return cursor_state;
    return NULL;
}
