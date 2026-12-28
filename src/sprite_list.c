/* Sprite storage is separate from both the unit and animation pools.
 * Each 16-byte node has a position pointer, attributes, a descriptor
 * and short links. A header immediately following the pool holds the
 * base address, free head and first active node. */
#include "unit_internal.h"

enum { FREE = 2, ACTIVE = 4, PREV = 12, NEXT = 14 };

static uint32_t initialize(void) {
    uint32_t node = CPU.a[0], following = CPU.a[1];
    switch (m68k_cur_block) {
    case 0x131e:
        m68k_write16(following, node);
        m68k_write16(following + FREE, node);
        CPU.d[0] = 0;
        m68k_write32(following + ACTIVE, 0);
        CPU.d[1] = following;
        m68k_write16(node + PREV, 0);
        flags_logic16(0);
        CPU.a[1] = node + 16;
        return resume(76, 0x1334);
    case 0x1334: case 0x1350:
        for (int i = 0; i < 3; i++) m68k_write32(node + 4*i, CPU.d[0]);
        if (m68k_cur_block == 0x1350) {
            m68k_write16(node + NEXT, CPU.d[0]);
            flags_logic16(CPU.d[0]);
            return return_to_caller(72);
        }
        m68k_write16(node + NEXT, following);
        m68k_write16(following + PREV, node);
        CPU.a[0] = following;
        CPU.a[1] = following + 16;
        cmp16(CPU.d[1], CPU.a[1]);
        return resume(102, CPU.z ? 0x1350 : 0x1334);
    default: abort();
    }
}

/* Insert after the head, then reorder by layer and vertical position.
 * The first node skips sorting. The exhausted path at $001000 jumps
 * straight to the common return with the incoming A2 still live. */
static uint32_t insert(void) {
    uint32_t node = CPU.a[2], pool = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x1000:
        save(pool);
        save(node);
        CPU.a[3] = CPU.a[1];
        flags_logic16(m68k_read16(CPU.a[3] + FREE));
        return resume(54, CPU.z ? 0x1078 : 0x100c);
    case 0x100c:
        CPU.a[2] = node = sx16(m68k_read16(pool + FREE));
        m68k_write16(pool + FREE, m68k_read16(node + NEXT));
        m68k_write32(node, CPU.d[0]);
        m68k_write32(node + 4, CPU.d[1]);
        m68k_write32(node + 8, CPU.a[0]);
        CPU.a[0] = node;
        byte(0, m68k_read8(node + 5));
        flags_logic8(CPU.d[0]);
        return resume(102, CPU.z ? 0x1030 : 0x1028);
    case 0x1028:
        return call(28, 0x13b8, 0x102e);
    case 0x102e:
        return resume(10, 0x1036);
    case 0x1030:
        return call(28, 0x13b0, 0x1036);
    case 0x1036: {
        set_sr(0x2700);
        uint16_t head = m68k_read16(pool + ACTIVE);
        m68k_write16(node + PREV, head);
        flags_logic16(head);
        return resume(38, CPU.z ? 0x1042 : 0x1050);
    }
    case 0x1042:
        m68k_write16(node + NEXT, 0);
        m68k_write16(pool + ACTIVE, node);
        set_sr(0x2000);
        return resume(42, 0x1078);
    case 0x1050:
        CPU.a[1] = sx16(m68k_read16(pool + ACTIVE));
        m68k_write16(node + NEXT, m68k_read16(CPU.a[1] + NEXT));
        m68k_write16(CPU.a[1] + NEXT, node);
        move_word(0, m68k_read16(node + NEXT));
        return resume(66, CPU.z ? 0x106a : 0x1064);
    case 0x1064:
        CPU.a[0] = sx16(CPU.d[0]);
        m68k_write16(CPU.a[0] + PREV, node);
        flags_logic16(node);
        return resume(16, 0x106a);
    case 0x106a:
        set_sr(0x2000);
        CPU.a[0] = node;
        CPU.a[1] = pool;
        return call(44, 0x13f4, 0x1078);
    case 0x1078:
        CPU.a[0] = node;
        result(node);
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

static uint32_t release(void) {
    uint32_t node = CPU.a[2], before = CPU.a[1], after = CPU.a[3], pool = CPU.a[4];
    switch (m68k_cur_block) {
    case 0x1360:
        for (int i = 4; i >= 1; --i) save(CPU.a[i]);
        save(CPU.d[0]);
        CPU.a[2] = sx16(CPU.a[0]);
        CPU.a[4] = sx16(before);
        CPU.a[1] = sx16(m68k_read16(CPU.a[2] + PREV));
        CPU.a[3] = sx16(m68k_read16(CPU.a[2] + NEXT));
        set_sr(0x2700);
        move_word(0, CPU.a[1]);
        return resume(106, CPU.z ? 0x137e : 0x1378);
    case 0x1378:
        m68k_write16(before + NEXT, after);
        flags_logic16(after);
        return resume(22, 0x1384);
    case 0x137e: {
        uint16_t head = m68k_read16(node + NEXT);
        m68k_write16(pool + ACTIVE, head);
        flags_logic16(head);
        return resume(20, 0x1384);
    }
    case 0x1384:
        move_word(0, after);
        return resume(14, CPU.z ? 0x138c : 0x1388);
    case 0x1388:
        m68k_write16(after + PREV, before);
        flags_logic16(before);
        return resume(12, 0x138c);
    case 0x138c: {
        m68k_write16(node + PREV, 0);
        uint16_t head = m68k_read16(pool + FREE);
        m68k_write16(node + NEXT, head);
        flags_logic16(head);
        return resume(42, CPU.z ? 0x13a0 : 0x1398);
    }
    case 0x1398:
        CPU.a[3] = sx16(m68k_read16(pool + FREE));
        m68k_write16(CPU.a[3] + PREV, node);
        flags_logic16(node);
        return resume(24, 0x13a0);
    case 0x13a0:
        set_sr(0x2000);
        m68k_write16(pool + FREE, node);
        m68k_write32(node, 0);
        flags_logic32(0);
        CPU.d[0] = restore();
        for (int i = 1; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(102);
    default: abort();
    }
}

static uint32_t sprite_flags(void) {
    uint32_t pc = m68k_cur_block, attr = CPU.a[0] + 7;
    switch (pc) {
    case 0x1316: case 0x13e4: {
        uint8_t value = m68k_read8(attr);
        if (pc == 0x1316) value |= 128;
        else {
            word(0, 0xff7f);
            value &= 127;
        }
        m68k_write8(attr, value);
        flags_logic8(value);
        return return_to_caller(36);
    }
    case 0x13b8:
        flags_logic8(CPU.d[0]);
        return resume(14, CPU.z ? 0x13c0 : 0x13bc);
    case 0x13bc:
        m68k_write8(CPU.a[0] + 5, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(12, 0x13c0);
    case 0x13c0:
        flags_logic8(m68k_read8(CPU.a[0] + 5));
        return resume(22, CPU.z ? 0x13cc : 0x13c6);
    case 0x13b0: case 0x13c6: case 0x13d4: {
        uint8_t flags = m68k_read8(attr), bit = pc == 0x13d4 ? 64 : 32;
        CPU.z = !(flags & bit);
        m68k_write8(attr, pc == 0x13b0 ? flags & ~bit : flags | bit);
        if (pc == 0x13c6) return resume(20, 0x13cc);
        return return_to_caller(pc == 0x13b0 ? 38 : 36);
    }
    case 0x13cc:
        return return_to_caller(16);
    default: abort();
    }
}

/* $0012F6 packs the layer and the vertical coordinate plus the
 * first piece's Y offset into a signed comparison key. */
static uint32_t sort_key(void) {
    save(CPU.a[1]);
    CPU.a[1] = m68k_read32(CPU.a[0]);
    CPU.d[0] = ((uint32_t)m68k_read8(CPU.a[1] + 4) << 16) | m68k_read16(CPU.a[1]);
    CPU.a[1] = m68k_read32(CPU.a[0] + 8) + 2;
    word(0, add16(CPU.d[0], m68k_read16(CPU.a[1] + 4)));
    CPU.a[1] = restore();
    return return_to_caller(144);
}

/* Swap the node with one neighbor at a time, rechecking both
 * neighbors after every swap. Equal keys move toward the tail.
 * The final backwards walk repairs the active head in the header. */
static uint32_t reorder(void) {
    uint32_t pc = m68k_cur_block, node = CPU.a[2], prev = CPU.a[3], next = CPU.a[4];
    switch (pc) {
    case 0x13f4:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 2; --i) save(CPU.d[i]);
        CPU.a[2] = CPU.a[0];
        CPU.a[5] = CPU.a[1];
        flags_logic32(m68k_read32(CPU.a[0]));
        return resume(122, CPU.z ? 0x14aa : 0x1402);
    case 0x1402: case 0x141a: case 0x1430:
        CPU.a[0] = pc == 0x1402 ? node : pc == 0x141a ? prev : next;
        return call(28, 0x12f6, pc + 6);
    case 0x1408: case 0x1420: case 0x1436:
        CPU.d[pc == 0x1408 ? 2 : pc == 0x1420 ? 3 : 4] = CPU.d[0];
        flags_logic32(CPU.d[0]);
        return resume(4, pc + 2);
    case 0x140a:
        set_sr(0x2000);
        CPU.d[3] = ror32(0xfffffffcu, 2);
        CPU.a[3] = sx16(m68k_read16(node + PREV));
        move_word(0, CPU.a[3]);
        return resume(58, CPU.z ? 0x1422 : 0x141a);
    case 0x1422:
        CPU.d[4] = 0x80000000u;
        CPU.a[4] = sx16(m68k_read16(node + NEXT));
        move_word(0, CPU.a[4]);
        return resume(38, CPU.z ? 0x1438 : 0x1430);
    case 0x1438:
        cmp32(CPU.d[2], CPU.d[4]);
        return resume(16, cond_gt() ? 0x1466 : 0x143c);
    case 0x143c: case 0x146a: {
        bool forward = pc == 0x143c;
        unsigned link = forward ? NEXT : PREV;
        set_sr(0x2700);
        CPU.a[0] = sx16(m68k_read16((forward ? next : prev) + link));
        m68k_write16(node + link, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        return resume(42, CPU.z ? pc + 18 : pc + 14);
    }
    case 0x144a: case 0x1478:
        m68k_write16(CPU.a[0] + (pc == 0x144a ? PREV : NEXT), node);
        flags_logic16(node);
        return resume(12, pc + 4);
    case 0x144e: case 0x147c: {
        bool forward = pc == 0x144e;
        uint32_t other = forward ? next : prev;
        m68k_write16(node + (forward ? PREV : NEXT), other);
        flags_logic16(other);
        return resume(22, CPU.z ? pc + 14 : pc + 6);
    }
    case 0x1454: case 0x1482:
        if (pc == 0x1454) {
            m68k_write16(next + NEXT, node);
            m68k_write16(next + PREV, prev);
            flags_logic16(prev);
        } else {
            m68k_write16(prev + NEXT, next);
            m68k_write16(prev + PREV, node);
            flags_logic16(node);
        }
        return resume(24, pc + 8);
    case 0x145c:
        move_word(0, prev);
        return resume(14, CPU.z ? 0x140a : 0x1460);
    case 0x1460:
        m68k_write16(prev + NEXT, next);
        flags_logic16(next);
        return resume(22, 0x140a);
    case 0x1466:
        cmp32(CPU.d[2], CPU.d[3]);
        return resume(16, cond_le() ? 0x1498 : 0x146a);
    case 0x148a:
        /* CMP.W A4,D0 uses the low word left by the key calculation. */
        cmp16(CPU.d[0], next);
        return resume(14, CPU.z ? 0x140a : 0x1490);
    case 0x1490:
        m68k_write16(next + PREV, prev);
        flags_logic16(prev);
        return resume(22, 0x140a);
    case 0x1498:
        CPU.a[0] = sx16(m68k_read16(CPU.a[5] + ACTIVE));
        return resume(12, 0x149c);
    case 0x149c:
        move_word(0, m68k_read16(CPU.a[0] + PREV));
        return resume(22, CPU.z ? 0x14a6 : 0x14a2);
    case 0x14a2:
        CPU.a[0] = sx16(CPU.d[0]);
        return resume(14, 0x149c);
    case 0x14a6:
        m68k_write16(CPU.a[5] + ACTIVE, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        return resume(12, 0x14aa);
    case 0x14aa:
        for (int i = 2; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

native_fn sprite_list_lookup(uint32_t pc) {
    if (pc >= 0x1000 && pc <= 0x1078) return insert;
    if (pc == 0x12f6) return sort_key;
    if (pc >= 0x131e && pc <= 0x1350) return initialize;
    if (pc >= 0x1360 && pc <= 0x13a0) return release;
    if (pc == 0x1316 || (pc >= 0x13b0 && pc <= 0x13e4)) return sprite_flags;
    if (pc >= 0x13f4 && pc <= 0x14aa) return reorder;
    return NULL;
}
