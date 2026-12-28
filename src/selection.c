/* $0203DC changes interaction mode. Transitions can save a tile,
 * snap to a building origin, preview placement or release a unit. */
#include "unit_internal.h"

enum {
    TILE = 0xffc248, PREVIOUS = 0xffc188, MODE = 0xffc264,
    MODE_COPY = 0xffc268, PREVIEW_TYPE = 0xffc170, VALID = 0xffc180,
    ENABLE = 0xffc59b, FOG = 0xffc224
};

static uint32_t switch_flag(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x49d0: case 0x49e8: {
        CPU.d[1] = m68k_read16(CPU.a[7] + 4);
        CPU.a[0] = ENABLE + CPU.d[1];
        CPU.d[0] = m68k_read8(CPU.a[0]);
        uint8_t next = pc == 0x49d0 ? 0 : 255;
        m68k_write8(CPU.a[0], next);
        flags_logic8(next);
        return return_to_caller(92);
    }
    case 0x2038c: case 0x203b4:
        save(CPU.d[3]);
        flags_logic16(m68k_read16(CPU.a[7] + 8));
        return resume(36, pc + (CPU.z ? 20 : 8));
    case 0x20394: case 0x203bc: case 0x203a0: case 0x203c8:
        push_word(pc < 0x203b4 ? 2 : 1);
        return call(42, pc == 0x20394 || pc == 0x203bc ? 0x49e8 : 0x49d0, pc + 10);
    case 0x2039e: case 0x203c6:
        return resume(10, pc + 12);
    case 0x203aa: case 0x203d2:
        CPU.a[7] += 2;
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(52);
    default: abort();
    }
}

static uint32_t select_tile(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x11e78:
        save(CPU.a[2]);
        save(CPU.d[3]);
        word(3, m68k_read16(CPU.a[7] + 12));
        cmp16(m68k_read16(MODE), 1);
        return resume(74, CPU.z ? 0x11e8a : 0x11e8e);
    case 0x11e8a:
        return resume(10, 0x11f26);
    case 0x11e8e:
        cmp16(m68k_read16(MODE), 2);
        return resume(34, CPU.z ? 0x11e98 : 0x11eb0);
    case 0x11e98:
        push_word(m68k_read16(PREVIEW_TYPE));
        push_word(CPU.d[3]);
        return call(60, 0xf0fc, 0x11ea6);
    case 0x11ea6:
        CPU.a[7] += 4;
        m68k_write16(VALID, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(42, 0x11f20);
    case 0x11eb0:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.d[2] = 9;
        word(0, lsr16(m68k_read16(CPU.a[0] + CPU.d[0]), 9) & 127);
        cmp16(CPU.d[0], m68k_read16(FOG));
        return resume(118, CPU.z ? 0x11f20 : 0x11ed0);
    case 0x11ed0: case 0x11f08:
        push_word(CPU.d[3]);
        return call(38, pc == 0x11ed0 ? 0x1a96e : 0x1a934, pc + 8);
    case 0x11ed8: case 0x11f10:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        if (pc == 0x11ed8) return resume(34, CPU.z ? 0x11efe : 0x11ee0);
        return resume(34, CPU.z ? 0x11f1a : 0x11f18);
    case 0x11ee0:
        CPU.d[3] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        return resume(124, 0x11efe);
    case 0x11efe:
        cmp16(m68k_read16(MODE), 1);
        return resume(34, CPU.z ? 0x11f20 : 0x11f08);
    case 0x11f18:
        return resume(10, 0x11f20);
    case 0x11f1a:
        flags_logic32(m68k_read32(SELECTED_UNIT));
        return resume(20, 0x11f20);
    case 0x11f20:
        m68k_write16(TILE, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(16, 0x11f26);
    case 0x11f26:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t change_mode(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x203dc:
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 12;
        word(3, m68k_read16(CPU.a[7] + 24));
        cmp16(CPU.d[3], 3);
        return resume(78, CPU.z ? 0x203ee : 0x203f8);
    case 0x203ee:
        flags_logic32(m68k_read32(SELECTED_UNIT));
        return resume(30, CPU.z ? 0x203f6 : 0x203f8);
    case 0x203f6:
        CPU.d[3] = 4;
        flags_logic32(4);
        return resume(8, 0x203f8);
    case 0x203f8:
        cmp16(CPU.d[3], 4);
        return resume(22, CPU.z ? 0x203fe : 0x20414);
    case 0x203fe:
        flags_logic32(m68k_read32(SELECTED_UNIT));
        return resume(30, CPU.z ? 0x20414 : 0x20406);
    case 0x20406:
        return call(28, 0x4c58, 0x2040c);
    case 0x2040c:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return resume(28, 0x20414);
    case 0x20414:
        cmp16(CPU.d[3], m68k_read16(MODE));
        return resume(26, CPU.z ? 0x204c2 : 0x2041e);
    case 0x2041e:
        word(4, m68k_read16(MODE));
        slot_word(0);
        return call(52, 0x2038c, 0x2042c);
    case 0x2042c:
        m68k_write16(MODE, CPU.d[3]);
        m68k_write16(MODE_COPY, CPU.d[3]);
        move_word(0, CPU.d[4]);
        return resume(46, CPU.z ? 0x20490 : 0x2043c);
    case 0x2043c: case 0x20442:
        cmp16(CPU.d[0], pc == 0x2043c ? 1 : 2);
        return resume(22, CPU.z ? 0x20450 : pc + 6);
    case 0x20448:
        cmp16(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x2045c : 0x2044e);
    case 0x2044e:
        return resume(10, 0x20490);
    case 0x20450:
        slot_word(m68k_read16(PREVIOUS));
        return call(48, 0x11e78, 0x2045c);
    case 0x2045c:
        flags_logic32(m68k_read32(SELECTED_UNIT));
        return resume(30, CPU.z ? 0x20490 : 0x20464);
    case 0x20464: case 0x2046a:
        cmp16(CPU.d[3], pc == 0x20464 ? 3 : 1);
        return resume(22, CPU.z ? 0x20490 : pc + 6);
    case 0x20470:
        slot_long(m68k_read32(SELECTED_UNIT));
        push_word(2);
        return call(70, 0x19b48, 0x20480);
    case 0x20480:
        CPU.a[7] += 2;
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(72, 0x4c58, 0x20490);
    case 0x20490:
        word(0, m68k_read16(MODE));
        cmp16(CPU.d[0], 1);
        return resume(38, CPU.z ? 0x204b0 : 0x2049c);
    case 0x2049c: case 0x204a2: case 0x204a8:
        cmp16(CPU.d[0], 2 + (pc - 0x2049c) / 6);
        return resume(22, CPU.z ? 0x204ba : pc + 6);
    case 0x204ae:
        return resume(10, 0x204c2);
    case 0x204b0: {
        uint16_t tile = m68k_read16(TILE);
        m68k_write16(PREVIOUS, tile);
        flags_logic16(tile);
        return resume(28, 0x204ba);
    }
    case 0x204ba:
        slot_word(1);
        return call(36, 0x2038c, 0x204c2);
    case 0x204c2:
        result(0);
        CPU.a[7] += 12;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

native_fn selection_lookup(uint32_t pc) {
    if (pc == 0x49d0 || pc == 0x49e8 || (pc >= 0x2038c && pc <= 0x203d2)) return switch_flag;
    if (pc >= 0x203dc && pc <= 0x204c2) return change_mode;
    if (pc >= 0x11e78 && pc <= 0x11f26) return select_tile;
    return NULL;
}
