/* The menu cursor and the three scripted title sprites share one
 * descriptor. Its first two words are X and Y, followed by a sprite
 * handle, animation frame and sequence number. */
#include "unit_internal.h"

enum { ITEM = 0xffd70c, POOL = 0xfffff5b0, FRAMES = 0x19576, SCRIPTS = 0x19636 };

static void set_bit(uint32_t addr, unsigned mask) {
    uint8_t flags = m68k_read8(addr);
    CPU.z = !(flags & mask);
    m68k_write8(addr, flags | mask);
}

static uint32_t choose(void) {
    uint32_t pc = m68k_cur_block, y = CPU.a[0] + 2;
    switch (pc) {
    case 0x17a9a:
        word(0, m68k_read16(CPU.a[7] + 4));
        CPU.a[0] = ITEM;
        cmp8(CPU.d[0], 'U');
        return resume(54, CPU.z ? 0x17aac : 0x17ac8);
    case 0x17aac:
        cmp16(m68k_read16(y), 160);
        return resume(30, cond_le() ? 0x17abe : 0x17ab6);
    case 0x17ab6:
        m68k_write16(y, sub16(m68k_read16(y), 8));
        return resume(26, 0x17ae8);
    case 0x17abe: case 0x17ae2:
        m68k_write16(y, pc == 0x17abe ? 176 : 160);
        flags_logic16(160);
        return resume(pc == 0x17abe ? 26 : 16, 0x17ae8);
    case 0x17ac8:
        cmp8(CPU.d[0], 'D');
        return resume(22, CPU.z ? 0x17ad0 : 0x17b02);
    case 0x17ad0:
        cmp16(m68k_read16(y), 176);
        return resume(30, cond_ge() ? 0x17ae2 : 0x17ada);
    case 0x17ada:
        m68k_write16(y, add16(m68k_read16(y), 8));
        return resume(26, 0x17ae8);
    case 0x17ae8:
        save_regs(0, 7, 0, 6);
        push_long(11);
        return call(182, 0x2ddae, 0x17af8);
    case 0x17af8:
        CPU.a[7] += 4;
        restore_regs(0, 7, 0, 6);
        return resume(158, 0x17b56);
    case 0x17b02: case 0x17b0a: case 0x17b12: case 0x17b1a:
        cmp8(CPU.d[0], pc == 0x17b1a ? 'S' : 'A' + (pc - 0x17b02)/8);
        return resume(22, CPU.z ? 0x17b22 : pc == 0x17b1a ? 0x17b56 : pc + 8);
    case 0x17b22:
        word(0, m68k_read16(y));
        cmp16(CPU.d[0], 160);
        return resume(34, CPU.z ? 0x17b2e : 0x17b36);
    case 0x17b36: case 0x17b46:
        cmp16(CPU.d[0], pc == 0x17b36 ? 168 : 176);
        return resume(22, CPU.z ? pc + 8 : pc + 16);
    case 0x17b2e: case 0x17b3e: case 0x17b4e:
        move_word(0, 'A' + (pc - 0x17b2e)/16);
        return return_to_caller(28);
    case 0x17b56:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

static uint32_t cursor(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x17a1c: case 0x17d98:
        if (pc == 0x17a1c) {
            push_long(CPU.a[2]);
            CPU.a[2] = ITEM;
        }
        CPU.a[0] = sx16(0xf3b0);
        CPU.a[1] = POOL;
        if (pc == 0x17a1c) return call(90, 0x131e, 0x17a30);
        return call(56, 0x131e, 0x17da4);
    case 0x17a30:
        CPU.d[0] = CPU.a[2];
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[0] = 0x17b5a;
        CPU.a[1] = POOL;
        return call(64, 0x1000, 0x17a42);
    case 0x17a42: case 0x17f12: {
        bool menu = pc == 0x17a42;
        m68k_write16(CPU.a[2] + 4, CPU.a[0]);
        set_bit(CPU.a[0] + 7, 64);
        m68k_write16(CPU.a[2], menu ? 120 : 40);
        m68k_write16(CPU.a[2] + 2, menu ? 160 : 40);
        flags_logic16(menu ? 160 : 40);
        CPU.a[2] = restore();
        return return_to_caller(88);
    }
    case 0x17a5a: case 0x17ec4:
        save(CPU.a[2]);
        CPU.a[2] = ITEM;
        move_word(0, m68k_read16(ITEM + 4));
        if (pc == 0x17a5a) return resume(56, CPU.z ? 0x17a84 : 0x17a6a);
        return resume(56, CPU.z ? 0x17ede : 0x17ed4);
    case 0x17a6a:
        CPU.a[0] = sx16(CPU.d[0]);
        set_bit(CPU.a[0] + 7, 128);
        CPU.a[0] = sx16(m68k_read16(POOL));
        return call(60, 0x1088, 0x17a7a);
    case 0x17a7a: case 0x17a90: case 0x17da8:
        return call(24, 0xfd4, pc + 4);
    case 0x17a7e: return call(28, 0x4500, 0x17a84);
    case 0x17a84:
        CPU.a[2] = restore();
        return return_to_caller(28);
    case 0x17a88:
        CPU.a[0] = sx16(m68k_read16(POOL));
        return call(36, 0x1088, 0x17a90);
    case 0x17a94: return resume(20, 0x4500);
    case 0x17da4:
        save(CPU.d[2]);
        CPU.d[2] = 60;
        flags_logic32(60);
        return resume(22, 0x17da8);
    case 0x17dac: return resume(10, dbra_word(2) ? 0x17da8 : 0x17db0);
    case 0x17db0:
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        CPU.a[0] = 0x17f2a;
        CPU.a[1] = 0x6200;
        return call(68, 0xcd8, 0x17dc2);
    case 0x17dc2: return return_to_caller(16);
    case 0x17ed4:
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = POOL;
        return call(36, 0x1360, 0x17ede);
    case 0x17ede: {
        uint32_t frames = m68k_read32(FRAMES + 4*m68k_read8(CPU.a[2] + 7));
        unsigned frame = m68k_read8(CPU.a[2] + 6) + 1;
        m68k_write8(CPU.a[2] + 6, frame);
        word(0, add16(frame*2, frame*2));
        CPU.a[0] = m68k_read32(frames + sx16(CPU.d[0]));
        CPU.d[0] = CPU.a[2];
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[1] = POOL;
        return call(176, 0x1000, 0x17f12);
    }
    default: abort();
    }
}

static uint32_t wait_input(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x17d16: case 0x17e8a: case 0x17e9a: case 0x17eaa:
        return call(24, 0xfd4, pc + 4);
    case 0x17d1a: case 0x17e8e: case 0x17e9e: case 0x17eae:
        return call(24, 0xec0, pc + 4);
    case 0x17d1e:
        move_word(0, CPU.d[0] & 240);
        return resume(22, CPU.z ? 0x17d2a : 0x17d26);
    case 0x17d26: case 0x17d3c: case 0x17d40:
        result(pc == 0x17d26 ? 2 : pc == 0x17d40);
        return return_to_caller(24);
    case 0x17d2a:
        CPU.d[0] = m68k_read32(0xffd700);
        CPU.d[1] = m68k_read32(0xffd6fc);
        cmp32(CPU.d[1], CPU.d[0]);
        return resume(56, cond_le() ? 0x17d40 : 0x17d3c);
    case 0x17d44:
        m68k_write8(0xffd70b, 0);
        flags_logic8(0);
        return return_to_caller(36);
    case 0x17e82:
        CPU.a[0] = sx16(m68k_read16(POOL));
        return call(36, 0x1088, 0x17e8a);
    case 0x17e92: case 0x17ea2: case 0x17eb2:
        move_word(0, CPU.d[0] & 240);
        return resume(22, CPU.z ? pc + 8 : 0x17ec2);
    case 0x17eba: return call(28, 0x4500, 0x17ec0);
    case 0x17ec0:
        result(0);
        return resume(8, 0x17ec2);
    case 0x17ec2: return return_to_caller(16);
    default: abort();
    }
}

/* Commands 1 and 2 move and replace the sprite. A button interrupts
 * the three-frame hold, removes the sprite and flushes the list. */
static uint32_t sequence(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x17dc4: {
        save_regs(1, 0, 2, 3);
        uint16_t id = m68k_read16(CPU.a[7] + 12);
        CPU.a[2] = ITEM;
        m68k_write8(ITEM + 7, id);
        m68k_write8(ITEM + 6, 0);
        uint32_t offset = sx16(add16(id * 2, id * 2));
        CPU.a[3] = m68k_read32(SCRIPTS + offset);
        CPU.a[0] = m68k_read32(m68k_read32(FRAMES + offset));
        CPU.d[0] = ITEM;
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[1] = POOL;
        return call(240, 0x1000, 0x17e08);
    }
    case 0x17e08:
        m68k_write16(CPU.a[2] + 4, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        set_bit(CPU.a[0] + 7, 64);
        return resume(32, 0x17e12);
    case 0x17e12:
        move_word(0, m68k_read16(CPU.a[3]));
        CPU.a[3] += 2;
        return resume(18, CPU.z ? 0x17e64 : 0x17e18);
    case 0x17e18:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x17e20 : 0x17e58);
    case 0x17e20:
        m68k_write16(CPU.a[2], m68k_read16(CPU.a[3]));
        m68k_write16(CPU.a[2] + 2, m68k_read16(CPU.a[3] + 2));
        flags_logic16(m68k_read16(CPU.a[2] + 2));
        CPU.a[3] += 4;
        return call(46, 0x17e82, 0x17e2a);
    case 0x17e2a:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x17e12 : 0x17e2e);
    case 0x17e2e: case 0x17e64:
        move_word(0, m68k_read16(CPU.a[2] + 4));
        return resume(22, CPU.z ? 0x17e7c : pc + 8);
    case 0x17e36: case 0x17e6c:
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.a[1] = POOL;
        return call(36, 0x1360, pc + 10);
    case 0x17e40:
        m68k_write16(CPU.a[2] + 4, 0);
        flags_logic16(0);
        CPU.a[0] = 0;
        return call(48, 0x1088, 0x17e4c);
    case 0x17e4c: return call(28, 0x4500, 0x17e52);
    case 0x17e52:
        result(1);
        return resume(18, 0x17e7c);
    case 0x17e58:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x17e5e : 0x17e12);
    case 0x17e5e: return call(18, 0x17ec4, 0x17e62);
    case 0x17e62: return resume(10, 0x17e12);
    case 0x17e76:
        result(0);
        m68k_write16(CPU.a[2] + 4, 0);
        return resume(20, 0x17e7c);
    case 0x17e7c:
        restore_regs(1, 0, 2, 3);
        return return_to_caller(44);
    default: abort();
    }
}

native_fn title_menu_lookup(uint32_t pc) {
    if (pc >= 0x17a9a && pc <= 0x17b56) return choose;
    if ((pc >= 0x17a1c && pc <= 0x17a94) || (pc >= 0x17d98 && pc <= 0x17dc2) ||
        (pc >= 0x17ec4 && pc <= 0x17f12)) return cursor;
    if ((pc >= 0x17d16 && pc <= 0x17d44) || (pc >= 0x17e82 && pc <= 0x17ec2))
        return wait_input;
    if (pc >= 0x17dc4 && pc <= 0x17e7c) return sequence;
    return NULL;
}
