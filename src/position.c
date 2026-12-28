/* Cartridge coordinates are two independent 8.8 fixed-point words.
 * X is the low word, Y the high one. */
#include "unit_internal.h"

enum { X_SCALE = 0x6cfa4, Y_SCALE = 0x6d0a4, TILE_DX = 0x714c6, TILE_DY = 0x714d6 };

/* $01162E moves a packed position. The two component helpers at
 * $011720 and $01175E return signed offsets in D0. Their intermediate
 * sums are longs, whereas the packed version rounds as words. */
static uint32_t displacement(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t sp = CPU.a[7];
    switch (pc) {
    case 0x1162e: case 0x11720: case 0x1175e:
        CPU.d[0] = pc == 0x1162e ? m68k_read32(sp + 4) : 0;
        move_word(1, m68k_read16(sp + 10));
        if (pc == 0x1162e) return resume(38, CPU.z ? 0x11686 : 0x11638);
        return resume(30, CPU.z ? (pc == 0x11720 ? 0x1175c : 0x11798) : pc + 8);
    case 0x11638: case 0x11728: case 0x11766: {
        save(CPU.d[3]);
        save(CPU.d[2]);
        unsigned direction = m68k_read16(sp + 8) & 255;
        /* SNE.B replaces only the low byte. Above 255 the original
         * high byte is retained, including its sign. */
        if ((uint16_t)CPU.d[1] > 255) byte(1, 255);
        int distance = (int16_t)CPU.d[1];
        int x = (int8_t)m68k_read8(X_SCALE + direction);
        int y = -(int8_t)m68k_read8(Y_SCALE + direction);
        CPU.a[0] = pc == 0x11728 ? Y_SCALE : X_SCALE;
        if (pc == 0x11638) {
            uint16_t dy = asr16(y * distance + 64, 7);
            uint16_t dx = asr16(x * distance + 64, 7);
            uint16_t row = (CPU.d[0] >> 16) + dy;
            CPU.d[0] = ((uint32_t)row << 16) | add16(CPU.d[0], dx);
        } else {
            CPU.d[0] = asr32((pc == 0x11728 ? y : x) * distance + 64, 7);
        }
        CPU.d[2] = restore();
        CPU.d[3] = restore();
        if (pc == 0x11638) return resume(392, 0x11686);
        return pc == 0x11728 ? resume(256, 0x1175c) : resume(252, 0x11798);
    }
    case 0x11686: case 0x1175c: case 0x11798:
        return return_to_caller(16);
    case 0x1179a: {
        uint32_t position = m68k_read32(sp + 4);
        uint16_t y = (position >> 16) + m68k_read16(sp + 10);
        uint16_t x = add16(position, m68k_read16(sp + 8));
        result((((uint32_t)y << 16) | x) & 0x3fff3fff);
        return return_to_caller(88);
    }
    default: abort();
    }
}

/* $019AD8. Round the bearing to the nearest of eight neighbour
 * offsets. The upper bound includes exactly 0x4000 on either axis. */
static uint32_t neighbour(void) {
    switch (m68k_cur_block) {
    case 0x19ad8: {
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[1] = CPU.d[5];
        CPU.d[1] = m68k_read32(CPU.a[7] + 12);
        uint16_t bearing = m68k_read16(CPU.a[7] + 16);
        unsigned index = ((bearing + 16) & 255) >> 5;
        word(0, index * 2);
        word(2, CPU.d[1] + m68k_read16(TILE_DX + index * 2));
        word(4, CPU.d[2]);
        CPU.a[0] = TILE_DY;
        CPU.d[5] = add16(CPU.d[1] >> 16, m68k_read16(TILE_DY + index * 2));
        word(3, CPU.d[5]);
        cmp16(CPU.d[4], 0x4000);
        return resume(248, cond_hi() ? 0x19b2c : 0x19b26);
    }
    case 0x19b26:
        cmp16(CPU.d[3], 0x4000);
        return resume(22, cond_ls() ? 0x19b30 : 0x19b2c);
    case 0x19b2c:
        result(CPU.d[1]);
        return resume(14, 0x19b40);
    case 0x19b30:
        CPU.d[4] &= 0xffff;
        CPU.d[0] = add32(CPU.d[3] << 16, CPU.d[4]);
        return resume(40, 0x19b40);
    case 0x19b40:
        CPU.d[5] = CPU.a[1];
        flags_logic32(CPU.d[5]);
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        return return_to_caller(48);
    default: abort();
    }
}

native_fn position_lookup(uint32_t pc) {
    if ((pc >= 0x1162e && pc <= 0x11686) || (pc >= 0x11720 && pc <= 0x1179a))
        return displacement;
    if (pc >= 0x19ad8 && pc <= 0x19b40) return neighbour;
    return NULL;
}
