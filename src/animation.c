/* $00AE58..$00B392. A pool of 163 short-linked nodes is shared by
 * tile animations and sprite effects. The former store a tile and a
 * frame pointer. The latter store a packed position, sprite handle
 * and two separated words of the frame pointer. */
#include "unit_internal.h"

enum {
    POOL = 0xffc8c8, FREE = 0xffd2f8, TILES = 0xffd2fa, EFFECTS = 0xffd2fc,
    PREV = 12, NEXT = 14, STEP = 0xfffffffe,
    TILE_SEQUENCES = 0x6a9b4, SPRITE_SEQUENCES = 0xc80a2,
    TILE_CLOCK = 0xffd2fe, TILE_FRAME = 0xffd300,
    GROUP_CLOCK = 0xffd302, GROUP_FRAME = 0xffd304
};

static uint32_t init_animations(void) {
    switch (m68k_cur_block) {
    case 0xb064:
        CPU.a[0] = POOL;
        m68k_write16(FREE, POOL & 0xffff);
        CPU.d[0] = 0;
        m68k_write32(TILES, 0);
        CPU.a[1] = POOL + 16;
        m68k_write16(POOL + PREV, 0);
        move_word(1, 161);
        return resume(100, 0xb084);
    case 0xb084:
        m68k_write16(CPU.a[1] + PREV, CPU.a[0]);
        m68k_write16(CPU.a[0] + NEXT, CPU.a[1]);
        flags_logic16(CPU.a[1]);
        CPU.a[0] = CPU.a[1];
        CPU.a[1] += 16;
        word(1, CPU.d[1] - 1);
        return resume(54, (uint16_t)CPU.d[1] == 0xffff ? 0xb096 : 0xb084);
    case 0xb096:
        m68k_write16(CPU.a[0] + NEXT, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return return_to_caller(28);
    default: abort();
    }
}

/* Take the free head and prepend it to either active list. When
 * consuming the last entry the original still clears 12(A1). */
static void prepend(uint32_t node, uint32_t list) {
    CPU.a[1] = sx16(m68k_read16(node + NEXT));
    m68k_write16(CPU.a[1] + PREV, 0);
    m68k_write16(FREE, CPU.a[1]);
    m68k_write16(node + PREV, 0);
    CPU.a[1] = sx16(m68k_read16(list));
    m68k_write16(list, node);
    m68k_write16(node + NEXT, CPU.a[1]);
    flags_logic16(CPU.a[1]);
}

/* $00AEDA. The caller receives A0 through D0. A successful insert
 * into an empty list leaves D0 zero. Only $00AF56 copies the node. */
static uint32_t spawn_effect(void) {
    uint32_t node = CPU.a[2], sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0xaeda:
        CPU.d[0] = m68k_read16(FREE);
        flags_logic16(CPU.d[0]);
        return resume(34, CPU.z ? 0xaf60 : 0xaee6);
    case 0xaee6: {
        save(node);
        CPU.a[2] = sx16(CPU.d[0]);
        word(1, lsl16(m68k_read16(sp + 4), 2));
        CPU.a[0] = m68k_read32(SPRITE_SEQUENCES + sx16(CPU.d[1]));
        word(1, m68k_read16(CPU.a[0]));
        uint16_t time = m68k_read16(CPU.a[0] + 2);
        CPU.a[0] += 4;
        m68k_write16(CPU.a[2] + 10, time);
        flags_logic16(time);
        return resume(122, cond_le() ? 0xaf5c : 0xaf04);
    }
    case 0xaf04:
        m68k_write32(node + 6, CPU.a[0]);
        m68k_write16(node + 4, m68k_read16(node + 6) & 0x7fff);
        m68k_write32(node, m68k_read32(sp + 10));
        word(0, m68k_read16(sp + 14));
        push_word(CPU.d[0]);
        push_word(CPU.d[1]);
        save(node);
        return call(160, 0x950c, 0xaf28);
    case 0xaf28:
        CPU.a[7] += 8;
        result(sx16(CPU.d[0]));
        return resume(30, CPU.z ? 0xaf5c : 0xaf2e);
    case 0xaf2e:
        CPU.d[0] = 0;
        prepend(node, EFFECTS);
        return resume(114, CPU.z ? 0xaf5c : 0xaf56);
    case 0xaf56:
        m68k_write16(CPU.a[1] + PREV, node);
        result(node);
        return resume(16, 0xaf5c);
    case 0xaf5c:
        CPU.a[2] = restore();
        return resume(20, 0xaf60);
    case 0xaf60:
        CPU.a[0] = CPU.d[0];
        return return_to_caller(20);
    case 0xaf64:
        CPU.d[0] = m68k_read32(sp + 4);
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xaf74 : 0xaf6c);
    case 0xaf6c: {
        CPU.a[0] = CPU.d[0];
        uint16_t time = m68k_read16(sp + 8);
        m68k_write16(CPU.a[0] + 10, time);
        flags_logic16(time);
        return resume(24, 0xaf74);
    }
    case 0xaf74:
        return return_to_caller(16);
    default: abort();
    }
}

/* Each active tile has at most one animation. D2..D6 are the
 * sequence, starting pair, tile, footprint and house arguments. */
static uint32_t animate_tile(void) {
    uint32_t node = CPU.a[0];
    switch (m68k_cur_block) {
    case 0xae58:
        for (int i = 6; i >= 2; --i) save(CPU.d[i]);
        for (int i = 2; i <= 6; ++i) CPU.d[i] = sx16(m68k_read16(CPU.a[7] + 20 + 2*i));
        move_word(0, CPU.d[4]);
        return call(106, 0xb2be, 0xae68);
    case 0xae68:
        move_word(0, m68k_read16(FREE));
        return resume(26, CPU.z ? 0xaed4 : 0xae72);
    case 0xae72:
        CPU.a[0] = sx16(CPU.d[0]);
        CPU.d[1] = 0;
        prepend(CPU.a[0], TILES);
        return resume(118, CPU.z ? 0xaea0 : 0xae9c);
    case 0xae9c:
        m68k_write16(CPU.a[1] + PREV, node);
        flags_logic16(node);
        return resume(12, 0xaea0);
    case 0xaea0:
        CPU.a[1] = m68k_read32(TILE_SEQUENCES + 4*(CPU.d[2] & 63));
        CPU.d[0] = lsl16(CPU.d[3], 3);
        CPU.a[1] += CPU.d[0];
        m68k_write16(node + 6, m68k_read16(CPU.a[1]));
        m68k_write16(node + 8, m68k_read16(CPU.a[1] + 2));
        CPU.a[1] += 4;
        m68k_write32(node, CPU.a[1]);
        m68k_write16(node + 4, CPU.d[4]);
        m68k_write8(node + 10, CPU.d[5]);
        m68k_write8(node + 11, CPU.d[6]);
        flags_logic8(CPU.d[6]);
        return call(200, 0xb0a4, 0xaed4);
    case 0xaed4:
        for (int i = 2; i <= 6; ++i) CPU.d[i] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* $00B0A4. Some small frame numbers replace the upper bits of
 * just one map cell. Others draw consecutive icons over a footprint
 * and preserve existing overlays outside the two cleared ranges. */
static uint32_t draw_tiles(void) {
    uint32_t node = CPU.a[2];
    switch (m68k_cur_block) {
    case 0xb0a4:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 4; i >= 2; --i) save(CPU.d[i]);
        CPU.a[2] = CPU.a[0];
        CPU.a[3] = MAP_CELLS;
        move_word(0, m68k_read16(CPU.a[2] + 6));
        return resume(106, CPU.z ? 0xb13c : 0xb0b8);
    case 0xb0b8:
        cmp16(CPU.d[0], 128);
        return resume(22, cond_ge() ? 0xb0c8 : 0xb0be);
    case 0xb0be:
        CPU.a[0] = 0xb142;
        byte(1, m68k_read8(CPU.a[0] + sx16(CPU.d[0])));
        flags_logic8(CPU.d[1]);
        return resume(40, CPU.z ? 0xb11c : 0xb0c8);
    case 0xb0c8:
        CPU.d[2] = m68k_read8(node + 10);
        CPU.d[0] = 18*CPU.d[2];
        CPU.x = 0;
        CPU.a[4] = FOOTPRINT_CELLS + CPU.d[0];
        word(4, m68k_read16(node + 6));
        byte(2, m68k_read8(0xb09c + CPU.d[2]));
        flags_logic8(CPU.d[2]);
        return resume(100, 0xb0e6);
    case 0xb0e6:
        word(3, m68k_read16(node + 4) + m68k_read16(CPU.a[4]));
        CPU.a[4] += 2;
        word(0, lsl16(CPU.d[3], 2));
        word(1, m68k_read16(CPU.a[3] + sx16(CPU.d[0])) & 0xfe00);
        cmp16(CPU.d[1], 0x4200);
        return resume(86, CPU.z ? 0xb104 : 0xb0fe);
    case 0xb0fe:
        cmp16(CPU.d[1], 0x2600);
        return resume(22, cond_hi() ? 0xb106 : 0xb104);
    case 0xb104:
        move_word(1, 0);
        return resume(4, 0xb106);
    case 0xb106:
        word(1, CPU.d[1] | CPU.d[4]);
        m68k_write16(CPU.a[3] + sx16(CPU.d[0]), CPU.d[1]);
        word(4, add16(CPU.d[4], 1));
        move_word(0, CPU.d[3]);
        return call(58, 0x5ee2, 0xb116);
    case 0xb116:
        word(2, CPU.d[2] - 1);
        return resume(10, (uint16_t)CPU.d[2] == 0xffff ? 0xb11a : 0xb0e6);
    case 0xb11a:
        return resume(10, 0xb13c);
    case 0xb11c: {
        word(3, m68k_read16(node + 4) << 2);
        uint32_t cell = CPU.a[3] + sx16(CPU.d[3]);
        byte(1, m68k_read8(cell) & 1);
        word(0, add16(CPU.d[0], CPU.d[0]));
        word(1, add16(CPU.d[1], CPU.d[0]));
        m68k_write8(cell, CPU.d[1]);
        move_word(0, m68k_read16(node + 4));
        return call(114, 0x5ee2, 0xb13c);
    }
    case 0xb13c:
        for (int i = 2; i <= 4; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* Two independent three-frame cycles. One submits a fixed-size
 * transfer, the other submits three address/size pairs. */
static uint32_t cycle_tiles(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xafca: case 0xb028: {
        bool group = pc == 0xafca;
        uint32_t clock = group ? GROUP_CLOCK : TILE_CLOCK;
        word(0, m68k_read16(STEP));
        m68k_write16(clock, sub16(m68k_read16(clock), CPU.d[0]));
        return resume(38, cond_gt() ? (group ? 0xb01a : 0xb062) : pc + 12);
    }
    case 0xafd6: case 0xb034: {
        bool group = pc == 0xafd6;
        m68k_write16(group ? GROUP_CLOCK : TILE_CLOCK, 10);
        if (group) save(CPU.a[2]);
        CPU.d[0] = m68k_read16(group ? GROUP_FRAME : TILE_FRAME);
        flags_logic16(CPU.d[0]);
        return resume(group ? 68 : 54, cond_gt() ? (group ? 0xafec : 0xb048) :
                                                   (group ? 0xafea : 0xb046));
    }
    case 0xafea: case 0xb046:
        result(3);
        return resume(8, pc + 2);
    case 0xb048:
        word(0, sub16(CPU.d[0], 1));
        m68k_write16(TILE_FRAME, CPU.d[0]);
        CPU.a[0] = m68k_read32(0xb01c + sx16(lsl16(CPU.d[0], 2)));
        CPU.d[0] = 2;
        CPU.d[1] = 0xdf200060;
        flags_logic32(CPU.d[1]);
        return call(100, 0x38e, 0xb062);
    case 0xafec: case 0xb004: case 0xb00e:
        if (pc == 0xafec) {
            word(0, sub16(CPU.d[0], 1));
            m68k_write16(GROUP_FRAME, CPU.d[0]);
            CPU.a[2] = m68k_read32(0xafbe + sx16(lsl16(CPU.d[0], 2)));
        }
        CPU.a[0] = m68k_read32(CPU.a[2]);
        CPU.d[0] = 2;
        CPU.d[1] = m68k_read32(CPU.a[2] + 4);
        CPU.a[2] += 8;
        flags_logic32(CPU.d[1]);
        return call(pc == 0xafec ? 112 : 56, 0x38e, pc == 0xafec ? 0xb004 : pc + 10);
    case 0xb018:
        CPU.a[2] = restore();
        return resume(12, 0xb01a);
    case 0xb01a: case 0xb062:
        return return_to_caller(16);
    default: abort();
    }
}

/* Remove by tile ($00B2BE) or by effect node ($00B326).
 * The two routines splice the same links using different registers.
 * Preserve their separate exits, including the sprite detach. */
static uint32_t unlink_node(void) {
    uint32_t pc = m68k_cur_block;
    bool effect = pc >= 0xb326;
    uint32_t list = effect ? EFFECTS : TILES;
    uint32_t node = CPU.a[effect ? 1 : 2];
    unsigned prev = effect ? 0 : 1, next = effect ? 2 : 3;
    switch (pc) {
    case 0xb2ba:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(12, 0xb2be);
    case 0xb2be: case 0xb326:
        move_word(1, m68k_read16(list));
        return resume(26, CPU.z ? (effect ? 0xb392 : 0xb324) : pc + 10);
    case 0xb2c8:
        CPU.a[0] = sx16(CPU.d[1]);
        for (int i = 3; i >= 1; --i) save(CPU.a[i]);
        move_word(1, CPU.a[0]);
        return resume(44, 0xb2d0);
    case 0xb2d0:
        CPU.a[2] = sx16(CPU.d[1]);
        cmp16(CPU.d[0], m68k_read16(CPU.a[2] + 4));
        return resume(26, CPU.z ? 0xb2e2 : 0xb2d8);
    case 0xb330:
        CPU.a[1] = sx16(CPU.d[1]);
        cmp32(CPU.a[0], CPU.a[1]);
        return resume(20, CPU.z ? 0xb340 : 0xb336);
    case 0xb2d8: case 0xb336:
        move_word(1, m68k_read16(node + NEXT));
        return resume(22, CPU.z ? pc + 6 : (effect ? 0xb330 : 0xb2d0));
    case 0xb2de: case 0xb33c:
        return resume(10, effect ? 0xb392 : 0xb320);
    case 0xb2e2: case 0xb340:
        if (effect) save(CPU.a[2]);
        CPU.a[prev] = sx16(m68k_read16(node + PREV));
        CPU.a[next] = sx16(m68k_read16(node + NEXT));
        move_word(1, CPU.a[prev]);
        if (effect) return resume(58, CPU.z ? 0xb356 : 0xb350);
        return resume(38, CPU.z ? 0xb2f4 : 0xb2ee);
    case 0xb2ee: case 0xb350:
        m68k_write16(CPU.a[prev] + NEXT, CPU.a[next]);
        flags_logic16(CPU.a[next]);
        return resume(22, pc + 12);
    case 0xb2f4: case 0xb356:
        m68k_write16(list, CPU.a[next]);
        flags_logic16(CPU.a[next]);
        return resume(16, pc + 6);
    case 0xb2fa: case 0xb35c:
        move_word(1, CPU.a[next]);
        return resume(14, CPU.z ? pc + 8 : pc + 4);
    case 0xb2fe: case 0xb360:
        m68k_write16(CPU.a[next] + PREV, CPU.a[prev]);
        flags_logic16(CPU.a[prev]);
        return resume(12, pc + 4);
    case 0xb302: case 0xb364: {
        m68k_write16(node + PREV, 0);
        uint16_t head = m68k_read16(FREE);
        m68k_write16(node + NEXT, head);
        flags_logic16(head);
        return resume(46, CPU.z ? pc + 24 : pc + 14);
    }
    case 0xb310: case 0xb372:
        CPU.a[next] = sx16(m68k_read16(FREE));
        m68k_write16(CPU.a[next] + PREV, node);
        flags_logic16(node);
        return resume(28, pc + 10);
    case 0xb31a:
        m68k_write16(FREE, node);
        flags_logic16(node);
        return resume(16, 0xb320);
    case 0xb320:
        for (int i = 1; i <= 3; ++i) CPU.a[i] = restore();
        return resume(36, 0xb324);
    case 0xb37c:
        m68k_write16(FREE, node);
        move_word(0, m68k_read16(node + 6));
        return resume(38, CPU.z ? 0xb38e : 0xb388);
    case 0xb388:
        return call(28, 0x9666, 0xb38e);
    case 0xb38e:
        CPU.a[2] = restore();
        return resume(20, 0xb392);
    case 0xb324: case 0xb392:
        return return_to_caller(16);
    default: abort();
    }
}

/* With no positive elapsed time, use the first node's remaining
 * delay for this whole pass. Each record advances by at most one frame. */
static uint32_t advance(void) {
    uint32_t pc = m68k_cur_block, node = CPU.a[2];
    bool effect = pc >= 0xb224;
    unsigned time = effect ? 10 : 8;
    switch (pc) {
    case 0xb1c2:
        return call(18, 0xb028, 0xb1c6);
    case 0xb1c6:
        return call(18, 0xafca, 0xb1ca);
    case 0xb1ca: case 0xb224:
        move_word(0, m68k_read16(effect ? EFFECTS : TILES));
        if (effect) return resume(26, CPU.z ? 0xb2b8 : 0xb22e);
        return resume(26, CPU.z ? 0xb222 : 0xb1d2);
    case 0xb1d2: case 0xb22e:
        save(CPU.a[3]);
        save(node);
        if (effect) save(CPU.d[3]);
        save(CPU.d[2]);
        if (!effect) CPU.a[3] = MAP_CELLS;
        CPU.d[2] = m68k_read16(STEP);
        flags_logic16(CPU.d[2]);
        if (effect) return resume(74, cond_gt() ? 0xb240 : 0xb23a);
        return resume(86, cond_gt() ? 0xb1ea : 0xb1e4);
    case 0xb1e4: case 0xb23a:
        CPU.a[2] = sx16(CPU.d[0]);
        move_word(2, m68k_read16(CPU.a[2] + time));
        return resume(16, pc + 6);
    case 0xb1ea: case 0xb240: {
        CPU.a[2] = sx16(CPU.d[0]);
        uint32_t delay = CPU.a[2] + time;
        m68k_write16(delay, sub16(m68k_read16(delay), CPU.d[2]));
        if (effect) return resume(26, cond_gt() ? 0xb2ae : 0xb24a);
        return resume(26, cond_gt() ? 0xb218 : 0xb1f2);
    }
    case 0xb1f2: case 0xb24a: {
        if (effect) {
            CPU.d[1] = m68k_read32(node + 4);
            word(1, m68k_read16(node + 8));
            CPU.a[1] = CPU.d[1];
            word(3, m68k_read16(CPU.a[1]));
        } else {
            word(0, m68k_read16(node + 4));
            CPU.a[1] = m68k_read32(node);
            m68k_write16(node + 6, m68k_read16(CPU.a[1]));
        }
        uint16_t delay = m68k_read16(CPU.a[1] + 2);
        CPU.a[1] += 4;
        m68k_write16(node + time, delay);
        flags_logic16(delay);
        if (effect) return resume(66, cond_gt() ? 0xb26c : 0xb25c);
        return resume(66, cond_gt() ? 0xb210 : 0xb202);
    }
    case 0xb202:
        CPU.a[2] = sx16(m68k_read16(node + NEXT));
        return call(30, 0xb2be, 0xb20a);
    case 0xb20a: case 0xb266: case 0xb28a:
        move_word(0, CPU.a[pc == 0xb28a ? 3 : 2]);
        return resume(14, CPU.z ? pc + 4 : (effect ? 0xb240 : 0xb1ea));
    case 0xb20e: case 0xb26a: case 0xb28e:
        return resume(10, effect ? 0xb2b4 : 0xb21e);
    case 0xb210:
        m68k_write32(node, CPU.a[1]);
        flags_logic32(CPU.a[1]);
        CPU.a[0] = node;
        return call(34, 0xb0a4, 0xb218);
    case 0xb218: case 0xb2ae:
        move_word(0, m68k_read16(node + NEXT));
        return resume(22, CPU.z ? pc + 6 : (effect ? 0xb240 : 0xb1ea));
    case 0xb25c:
        CPU.a[0] = sx16(node);
        CPU.a[2] = sx16(m68k_read16(node + NEXT));
        return call(34, 0xb326, 0xb266);
    case 0xb26c:
        CPU.d[1] = CPU.a[1];
        m68k_write16(node + 8, CPU.d[1]);
        CPU.d[1] = (CPU.d[1] << 16) | ((CPU.d[1] >> 16) & 0x7fff);
        m68k_write16(node + 4, CPU.d[1]);
        flags_logic16(CPU.d[3]);
        return resume(58, CPU.n ? 0xb280 : 0xb290);
    case 0xb280:
        CPU.a[3] = sx16(m68k_read16(node + NEXT));
        CPU.a[0] = node;
        return call(34, 0xb326, 0xb28a);
    case 0xb290:
        CPU.d[0] = m68k_read16(node + 6);
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xb2ae : 0xb298);
    case 0xb298:
        return call(28, 0x9666, 0xb29e);
    case 0xb29e:
        CPU.d[3] <<= 16;
        push_long(CPU.d[3]);
        save(node);
        return call(70, 0x950c, 0xb2ac);
    case 0xb2ac:
        CPU.a[7] += 8;
        return resume(16, 0xb2ae);
    case 0xb21e: case 0xb2b4:
        CPU.d[2] = restore();
        if (effect) CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return resume(effect ? 44 : 36, pc + 4);
    case 0xb222: case 0xb2b8:
        return return_to_caller(16);
    default: abort();
    }
}

/* $00B750. Remove every sprite effect sharing a tile, even when
 * the fractional position differs. Restart at the head on removal. */
static uint32_t clear_effects(void) {
    switch (m68k_cur_block) {
    case 0xb750:
        save(CPU.a[2]);
        save(CPU.d[2]);
        CPU.d[2] = m68k_read32(CPU.a[7] + 12);
        flags_logic32(CPU.d[2]);
        return resume(44, 0xb758);
    case 0xb758:
        move_word(0, m68k_read16(EFFECTS));
        return resume(26, CPU.z ? 0xb78a : 0xb762);
    case 0xb762:
        CPU.a[2] = sx16(CPU.d[0]);
        CPU.d[0] = (m68k_read32(CPU.a[2]) & 0xff00ff00) | 0x800080;
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(56, CPU.z ? 0xb782 : 0xb778);
    case 0xb778:
        move_word(0, m68k_read16(CPU.a[2] + NEXT));
        return resume(22, CPU.z ? 0xb77e : 0xb762);
    case 0xb77e:
        return resume(10, 0xb78a);
    case 0xb782:
        CPU.a[0] = sx16(CPU.a[2]);
        return call(22, 0xb326, 0xb788);
    case 0xb788:
        return resume(10, 0xb758);
    case 0xb78a:
        CPU.d[2] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

native_fn animation_lookup(uint32_t pc) {
    if (pc >= 0xb750 && pc <= 0xb78a) return clear_effects;
    if (pc >= 0xae58 && pc <= 0xaed4) return animate_tile;
    if (pc >= 0xaeda && pc <= 0xaf74) return spawn_effect;
    if (pc >= 0xafca && pc <= 0xb062) return cycle_tiles;
    if (pc >= 0xb064 && pc <= 0xb096) return init_animations;
    if (pc >= 0xb0a4 && pc <= 0xb13c) return draw_tiles;
    if (pc >= 0xb1c2 && pc <= 0xb2b8) return advance;
    if (pc >= 0xb2ba && pc <= 0xb392) return unlink_node;
    return NULL;
}
