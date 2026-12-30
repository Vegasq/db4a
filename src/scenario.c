/* $16098..$16A5C. SCEN%c%03d.INI is a big-endian record stream in
 * the cartridge. A2 is the cursor. The high byte selects a reader,
 * the low byte is its field tag or table index. Every reader returns
 * the first unconsumed byte in A0. */
#include "skirmish.h"
#include "battle.h"
#include "unit_internal.h"

enum {
    SCENARIO = 0xffc04c, PARAMETERS = 0xffc05c, SCALE = 0xffc068,
    REINFORCEMENTS = 0xffc0a2, VIEW = 0xffc238, CURSOR = 0xffc244,
    PLAYER = 0xffc278, MARKET = 0xffc2a0, TICKS = 0xffc598,
    BLOOMS = 0xffc71c, FIELDS = 0xffc720, OFFSETS = 0x714a0
};

static uint16_t peek_field(void) {
    return skirmish.active ? skirmish_field(CPU.a[2]) : m68k_read16(CPU.a[2]);
}

static uint16_t read_field(void) {
    uint16_t field = peek_field();
    CPU.a[2] += 2;
    return field;
}

/* Preserve the guest displacement and flags as well as the target.
 * Both dispatch tables contain signed offsets from their own base. */
static uint32_t dispatch(uint32_t base) {
    CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
    move_word(0, m68k_read16(base + CPU.d[0]));
    return resume(40, base + sx16(CPU.d[0]));
}

static uint32_t reader(uint32_t target) {
    slot_word(CPU.d[3]);
    push_long(CPU.a[2]);
    return call(50, target, m68k_cur_block + 10);
}

static uint32_t load(void) {
    uint32_t pc = m68k_cur_block, frame = CPU.a[6];
    switch (pc) {
    case 0x16098:
        frame = link_frame(40);
        CPU.a[7] = frame;
        save_regs(3, 4, 2, 4);
        CPU.a[7] = frame - 40;
        cmp16(m68k_read16(frame + 10), -1);
        return resume(102, CPU.z ? 0x160aa : 0x160b0);
    case 0x160aa:
        result(0);
        return resume(18, 0x1640e);
    case 0x160b0: {
        battle_reset();
        uint16_t number = m68k_read16(frame + 8);
        m68k_write16(SCENARIO, number);
        slot_long(sx16(number));
        word(2, 2 * m68k_read16(frame + 10));
        word(0, sub16(CPU.d[2] << 4, CPU.d[2]));
        CPU.a[0] = m68k_read32(0x6c752 + sx16(CPU.d[0]));
        result(sx8(m68k_read8(CPU.a[0])));
        save(CPU.d[0]);
        save(0x16088);
        save(frame - 36);
        return call(234, 0x491c2, 0x160ec);
    }
    case 0x160ec:
        CPU.a[7] += 12;
        CPU.d[0] = 0;
        m68k_write32(BLOOMS, 0);
        m68k_write32(FIELDS, 0);
        CPU.a[0] = frame - 36;
        slot_long(CPU.a[0]);
        return call(120, 0x46a4, 0x1610a);
    case 0x1610a:
        CPU.a[2] = skirmish.active ? skirmish_scenario() : CPU.a[0];
        return call(32, 0x4330, 0x16112);
    case 0x16112:
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(54, 0xc7e82, 0x1611e);
    case 0x1611e:
        CPU.a[7] += 2;
        slot_word(1);
        return call(56, 0x43a2, 0x1612a);
    case 0x1612a: return call(28, 0x4372, 0x16130);
    case 0x16130: return call(28, 0xb064, 0x16136);
    case 0x16136: return call(28, 0x20608, 0x1613c);
    case 0x1613c: return call(28, 0x9bda, 0x16142);
    case 0x16142: return call(28, 0x9c2a, 0x16148);
    case 0x16148:
        slot_word(m68k_read16(PLAYER_HOUSE));
        return call(48, 0x4e6e, 0x16154);
    case 0x16154: return call(28, 0x4ad2, 0x1615a);
    case 0x1615a:
        slot_word(206);
        push_word(302);
        CPU.d[0] = 24;
        push_word(24);
        push_word(24);
        return call(82, 0x4da8, 0x1616e);
    case 0x1616e:
        CPU.a[7] += 6;
        m68k_write16(0xffbea2, 70);
        slot_word(0);
        return call(76, 0x2282a, 0x16182);
    case 0x16182: case 0x1618c: case 0x16196: case 0x161a0:
        slot_word(pc == 0x16182 ? 1 : pc == 0x1618c ? 2 : pc == 0x16196 ? 4 : 3);
        return call(40, 0x2282a, pc + 10);
    case 0x161aa:
        slot_long(230);
        CPU.d[0] = 0;
        push_long(0);
        save(PARAMETERS);
        return call(98, 0x49cd4, 0x161c0);
    case 0x161c0:
        CPU.a[7] += 8;
        m68k_write16(PARAMETERS, 0x2ab);
        CPU.d[3] = 0;
        flags_logic32(0);
        CPU.a[3] = REINFORCEMENTS;
        CPU.a[1] = 16;
        CPU.a[0] = UINT32_MAX;
        return resume(80, 0x161da);
    case 0x161da:
        m68k_write16(CPU.a[3], CPU.a[0]);
        CPU.a[3] += 10;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], CPU.a[1]);
        return resume(46, cond_lt() ? pc : 0x161e6);
    case 0x161e6:
        CPU.a[3] = MARKET;
        return resume(30, 0x16294);
    case 0x161f0: {
        uint16_t tag = read_field();
        word(3, tag & 255);
        word(4, asr16(tag, 8));
        result(sx16(CPU.d[4]));
        return resume(56, CPU.n ? 0x16294 : 0x16202);
    }
    case 0x16202:
        cmp32(CPU.d[0], 10);
        return resume(32, cond_gt() ? 0x16294 : 0x1620c);
    case 0x1620c: return dispatch(0x16216);
    case 0x1622c: return reader(0x16418);
    case 0x16238: return reader(0x16500);
    case 0x16244:
        slot_word(CPU.d[3]);
        push_word(CPU.d[4]);
        push_long(CPU.a[2]);
        return call(60, 0x165ac, 0x16250);
    case 0x1625c: return reader(0x16650);
    case 0x1626a: return reader(0x166ca);
    case 0x16278: return reader(0x16856);
    case 0x16286: return reader(0x16988);
    case 0x16236: case 0x16242:
        return resume(10, 0x16290);
    case 0x16254:
        word(3, add16(CPU.d[3], CPU.d[3]));
        m68k_write16(CPU.a[3] + sx16(CPU.d[3]), read_field());
        flags_logic16(m68k_read16(CPU.a[3] + sx16(CPU.d[3])));
        return resume(32, 0x16294);
    case 0x16250: case 0x16266: case 0x16274: case 0x16282: case 0x16290:
        CPU.a[7] += pc == 0x16250 ? 6 : 4;
        return resume(pc == 0x16290 ? 16 : 26, 0x16292);
    case 0x16292:
        CPU.a[2] = CPU.a[0];
        return resume(4, 0x16294);
    case 0x16294:
        flags_logic16(peek_field());
        return resume(18, CPU.n ? 0x1629a : 0x161f0);
    default: abort();
    }
}

/* Assign any unspecified player capacity from the remaining allowance,
 * drop houses with no units, and overlay the bloom tiles after parsing. */
static uint32_t finish(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1629a:
        if (skirmish.active) {
            /* Only the destruction of a base ends a skirmish. */
            m68k_write16(PARAMETERS + 4, 3);
            m68k_write16(PARAMETERS + 6, 3);
        }
        CPU.a[1] = m68k_read32(PLAYER);
        flags_logic16(m68k_read16(CPU.a[1] + 8));
        return resume(42, CPU.z ? 0x162a6 : 0x162dc);
    case 0x162a6: case 0x162dc:
        if (pc == 0x162a6) CPU.d[3] = 77;
        CPU.d[0] = 0;
        slot_long(0);
        return call(pc == 0x162a6 ? 56 : 48, 0x2295a, pc == 0x162a6 ? 0x162b2 : 0x162e6);
    case 0x162b2: case 0x162e6:
        return resume(10, pc + 26);
    case 0x162b4:
        move_word(0, m68k_read16(CPU.a[2] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & 2);
        return resume(30, CPU.z ? 0x162be : 0x162c2);
    case 0x162be:
        word(3, sub16(CPU.d[3], m68k_read16(CPU.a[2] + 8)));
        return resume(12, 0x162c2);
    case 0x162c2: case 0x162f6:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0x2297a, pc + 10);
    case 0x162cc: case 0x16300:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? pc + 6 : pc - 24);
    case 0x162d2:
        CPU.a[1] = m68k_read32(PLAYER);
        m68k_write16(CPU.a[1] + 8, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(32, 0x162dc);
    case 0x162e8:
        flags_logic16(m68k_read16(CPU.a[2] + 6));
        return resume(22, CPU.z ? 0x162ee : 0x162f6);
    case 0x162ee:
        slot_long(CPU.a[2]);
        return call(40, 0x228bc, 0x162f6);
    case 0x16306:
        flags_logic32(m68k_read32(BLOOMS));
        return resume(30, CPU.z ? 0x16352 : 0x1630e);
    case 0x1630e:
        CPU.a[2] = m68k_read32(BLOOMS);
        word(3, read_field());
        CPU.a[3] = SCALE;
        CPU.a[4] = OFFSETS;
        move_word(1, 0x1ff);
        return resume(76, 0x16326);
    case 0x16326: {
        uint16_t offset = m68k_read16(CPU.a[4] + sx16(2 * m68k_read16(CPU.a[3])));
        CPU.d[2] = sx16(read_field() + offset) << 2;
        CPU.a[1] = m68k_read32(TILE_MAP) + CPU.d[2];
        word(0, m68k_read16(0xffc228) & CPU.d[1]);
        word(2, (m68k_read16(CPU.a[1]) & 0xfe00) + CPU.d[0]);
        m68k_write16(CPU.a[1], CPU.d[2]);
        word(3, sub16(CPU.d[3], 1));
        return resume(152, CPU.z ? 0x16352 : 0x16326);
    }
    case 0x16352:
        m68k_write16(0xffdbec, 1);
        m68k_write16(0xffdbee, 1);
        CPU.d[0] = m68k_read32(TICKS);
        m68k_write32(0xffc048, CPU.d[0]);
        slot_word(0);
        return call(120, 0x2291e, 0x16376);
    case 0x16386: case 0x163a0:
        slot_word(pc == 0x16386 ? 1 : 2);
        return call(40, 0x2291e, pc + 10);
    case 0x16376: case 0x16390: case 0x163aa:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? pc + 16 : pc + 6);
    case 0x1637c: case 0x16396: case 0x163b0:
        flags_logic16(m68k_read16(CPU.a[2] + 2));
        return resume(22, CPU.z ? pc + 10 : pc + 6);
    case 0x16382: case 0x1639c: case 0x163b6:
        m68k_write16(CPU.a[2] + 2, sub16(m68k_read16(CPU.a[2] + 2), 1));
        return resume(16, pc + 4);
    case 0x163ba:
        return call(28, 0x4342, 0x163c0);
    case 0x163c0:
        slot_word(4);
        return call(40, 0xc7d0e, 0x163ca);
    case 0x163ca:
        m68k_write32(0xffc288, CPU.a[0]);
        flags_logic32(CPU.a[0]);
        return call(48, 0xa41e, 0x163d6);
    case 0x163d6:
        slot_word(m68k_read16(CURSOR));
        return call(48, 0x4dc2, 0x163e2);
    case 0x163e2:
        CPU.d[0] = 5;
        slot_word(5);
        push_word(5);
        return call(54, 0x4b34, 0x163ee);
    case 0x163ee:
        CPU.a[7] += 2;
        m68k_write32(0xffc5a4, m68k_read32(TICKS));
        flags_logic32(m68k_read32(TICKS));
        return call(80, 0x962c, 0x16400);
    case 0x16400: return call(28, 0x4318, 0x16406);
    case 0x16406: return call(28, 0x54e4, 0x1640c);
    case 0x1640c:
        result(1);
        return resume(8, 0x1640e);
    case 0x1640e:
        CPU.a[7] = CPU.a[6] - 20;
        restore_regs(3, 4, 2, 4);
        return leave_frame(80);
    default: abort();
    }
}

static uint32_t header(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x16418:
        save_regs(3, 3, 2, 2);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        result(sx16(m68k_read16(CPU.a[7] + 16)));
        return resume(70, CPU.n ? 0x164f8 : 0x1642a);
    case 0x1642a:
        cmp32(CPU.d[0], 8);
        return resume(32, cond_gt() ? 0x164f8 : 0x16434);
    case 0x16434:
        return dispatch(0x1643e);
    case 0x16450: case 0x16464: case 0x16478:
        move_word(3, read_field());
        CPU.a[1] = CPU.a[2];
        CPU.a[0] = pc == 0x16450 ? 0xffc088 : pc == 0x16464 ? 0xffc07a : 0xffc06c;
        return resume(32, pc + 10);
    case 0x1645a: case 0x1646e: case 0x16482: {
        uint8_t value = m68k_read8(CPU.a[1]++);
        m68k_write8(CPU.a[0]++, value);
        flags_logic8(value);
        return resume(22, CPU.z ? pc + 4 : pc);
    }
    case 0x1645e: case 0x16472: case 0x16486:
        CPU.a[2] += sx16(CPU.d[3]);
        return resume(18, 0x164f8);
    case 0x1648a: case 0x16492: case 0x164ea: case 0x164f2: {
        uint32_t dest = pc == 0x1648a ? SCALE + 2 : pc == 0x16492 ? SCALE :
                        pc == 0x164ea ? PARAMETERS + 6 : PARAMETERS + 4;
        uint16_t value = read_field();
        m68k_write16(dest, value);
        flags_logic16(value);
        return resume(pc == 0x164f2 ? 20 : 30, 0x164f8);
    }
    case 0x1649a: case 0x164c2: {
        bool cursor = pc == 0x1649a;
        uint32_t dest = cursor ? CURSOR : VIEW;
        CPU.d[cursor ? 2 : 0] = CPU.a[2];
        CPU.a[cursor ? 0 : 1] = CPU.a[2];
        CPU.a[cursor ? 1 : 0] = OFFSETS;
        word(1, 2 * m68k_read16(SCALE));
        uint16_t value = add16(read_field(), m68k_read16(OFFSETS + sx16(CPU.d[1])));
        move_word(cursor ? 0 : 2, value);
        m68k_write16(dest, value);
        m68k_write16(dest + 4, value);
        return resume(128, 0x164f8);
    }
    case 0x164f8:
        CPU.a[0] = CPU.a[2];
        restore_regs(3, 3, 2, 2);
        return return_to_caller(48);
    default: abort();
    }
}

static uint32_t map_record(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x16500:
        save(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        word(0, m68k_read16(CPU.a[7] + 12));
        cmp16(CPU.d[0], 'B');
        return resume(64, CPU.z ? 0x16520 : 0x16510);
    case 0x16510:
        cmp16(CPU.d[0], 'F');
        return resume(22, CPU.z ? 0x16530 : 0x16516);
    case 0x16516:
        cmp16(CPU.d[0], 'S');
        return resume(22, CPU.z ? 0x16540 : 0x1651c);
    case 0x1651c:
        return resume(10, 0x165a6);
    case 0x16520: case 0x16530:
        m68k_write32(pc == 0x16520 ? BLOOMS : FIELDS, CPU.a[2]);
        CPU.d[0] = sx16(read_field());
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        CPU.a[2] += CPU.d[0];
        return resume(58, 0x165a6);
    case 0x16540:
        result(sx16(read_field()));
        m68k_write32(PARAMETERS + 8, CPU.d[0]);
        save(CPU.d[0]);
        return call(74, 0x1b1d4, 0x16552);
    case 0x16552: {
        CPU.a[7] += 4;
        uint16_t tile = m68k_read16(CURSOR);
        word(0, ((tile & 63) - 4) | ((tile & 0xfc0) - 3*64));
        m68k_write16(VIEW, CPU.d[0]);
        m68k_write16(VIEW + 4, CPU.d[0]);
        word(2, lsl16(m68k_read16(SCALE), 3));
        CPU.a[0] = 0x6ce7a + sx16(CPU.d[2]);
        push_long(CPU.a[0]);
        return call(232, 0x5a7a, 0x16596);
    }
    case 0x16596:
        CPU.a[7] += 4;
        push_word(m68k_read16(SCALE));
        return call(66, 0x50d2, 0x165a4);
    case 0x165a4:
        CPU.a[7] += 2;
        return resume(16, 0x165a6);
    case 0x165a6:
        CPU.a[0] = CPU.a[2];
        CPU.a[2] = restore();
        return return_to_caller(32);
    default: abort();
    }
}

static uint32_t house(void) {
    uint32_t pc = m68k_cur_block, addr = CPU.a[3];
    switch (pc) {
    case 0x165ac:
        save_regs(3, 6, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 28);
        word(3, m68k_read16(CPU.a[7] + 34));
        CPU.a[0] = OFFSETS;
        word(0, m68k_read16(CPU.a[7] + 32));
        word(0, add16(CPU.d[0], CPU.d[0]));
        word(4, skirmish_owner(m68k_read16(OFFSETS + sx16(CPU.d[0]))));
        push_word(CPU.d[4]);
        return call(176, 0x2291e, 0x165d0);
    case 0x165d0:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        CPU.d[5] = CPU.d[6] = 0;
        CPU.d[2] = 'Q';
        CPU.d[1] = 'M';
        CPU.a[1] = 'C';
        CPU.a[0] = 'B';
        flags_logic32('M');
        return resume(64, 0x165e4);
    case 0x165e4:
        word(0, CPU.d[3]);
        cmp16(CPU.d[0], CPU.a[0]);
        return resume(18, CPU.z ? 0x165f8 : 0x165ea);
    case 0x165ea:
        cmp16(CPU.d[0], CPU.a[1]);
        return resume(14, CPU.z ? 0x165fc : 0x165ee);
    case 0x165ee:
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(14, CPU.z ? 0x16606 : 0x165f2);
    case 0x165f2:
        cmp16(CPU.d[0], CPU.d[2]);
        return resume(14, CPU.z ? 0x1660c : 0x165f6);
    case 0x165f6:
        return resume(10, 0x16610);
    case 0x165f8:
        move_word(6, read_field());
        return resume(18, 0x16610);
    case 0x165fc:
        result(sx16(read_field()));
        if (skirmish.active) CPU.d[0] = (uint16_t)CPU.d[4] == skirmish.player ? 3000 : 2000;
        m68k_write32(addr + HOUSE_CREDITS, CPU.d[0]);
        return resume(38, 0x16610);
    case 0x16606: case 0x1660c: {
        uint16_t value = read_field();
        m68k_write16(addr + (pc == 0x16606 ? 8 : 32), value);
        flags_logic16(value);
        return resume(pc == 0x16606 ? 26 : 16, 0x16610);
    }
    case 0x16610:
        word(3, read_field() & 255);
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], 4);
        return resume(50, cond_lt() ? 0x165e4 : 0x1661e);
    case 0x1661e:
        CPU.a[2] -= 2;
        cmp8(CPU.d[6], 'H');
        return resume(38, CPU.z ? 0x16626 : 0x16642);
    case 0x16626:
        m68k_write8(addr + 5, m68k_read8(addr + 5) | 2);
        m68k_write16(PLAYER_HOUSE, CPU.d[4]);
        m68k_write32(PLAYER, addr);
        m68k_write32(0xffc054, m68k_read32(addr + HOUSE_CREDITS));
        flags_logic32(m68k_read32(addr + HOUSE_CREDITS));
        return resume(98, 0x16648);
    case 0x16642:
        /* Start factory orders immediately, even on maps where the two
         * armies won't make contact until the player scouts. */
        if (skirmish.active)
            m68k_write16(addr + OBJECT_FLAGS, m68k_read16(addr + OBJECT_FLAGS) | 8);
        m68k_write16(0xffc27c, CPU.d[4]);
        flags_logic16(CPU.d[4]);
        return resume(16, 0x16648);
    case 0x16648:
        CPU.a[0] = CPU.a[2];
        restore_regs(3, 6, 2, 3);
        return return_to_caller(80);
    default: abort();
    }
}

/* Team orders and movement classes are encoded by the initial of
 * a name. The first matching entry wins, even for repeated initials. */
static uint32_t team(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x16650:
        save_regs(3, 4, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        word(4, skirmish_owner(read_field()));
        word(2, read_field());
        CPU.d[1] = UINT32_MAX;
        result(0);
        CPU.a[3] = 0x6ce66;
        CPU.a[1] = 5;
        return resume(120, 0x1666a);
    case 0x1666a: case 0x1668c:
        CPU.a[0] = m68k_read32(CPU.a[3]);
        cmp8(CPU.d[pc == 0x1666a ? 2 : 3], m68k_read8(CPU.a[0]));
        return resume(30, CPU.z ? pc + 6 : pc + 10);
    case 0x16670: case 0x16692:
        move_word(pc == 0x16670 ? 1 : 2, CPU.d[0]);
        return resume(14, pc + 12);
    case 0x16674: case 0x16696:
        CPU.a[3] += 4;
        word(0, add16(CPU.d[0], 1));
        cmp16(CPU.d[0], CPU.a[1]);
        return resume(38, cond_lt() ? pc - 10 : pc + 8);
    case 0x1667c:
        word(3, read_field());
        CPU.d[2] = UINT32_MAX;
        result(0);
        CPU.a[3] = 0x6ce4e;
        CPU.a[1] = 6;
        return resume(52, 0x1668c);
    case 0x1669e:
        word(3, read_field());
        word(0, read_field());
        cmp16(CPU.d[1], -1);
        return resume(38, CPU.z ? 0x166c2 : 0x166a8);
    case 0x166a8:
        cmp16(CPU.d[2], -1);
        return resume(22, CPU.z ? 0x166c2 : 0x166ae);
    case 0x166ae:
        push_word(CPU.d[0]);
        push_word(CPU.d[3]);
        push_word(CPU.d[2]);
        push_word(CPU.d[1]);
        push_word(CPU.d[4]);
        return call(78, 0x2dfb4, 0x166be);
    case 0x166be:
        CPU.a[7] += 10;
        return resume(16, 0x166c2);
    case 0x166c2:
        CPU.a[0] = CPU.a[2];
        restore_regs(3, 4, 2, 3);
        return return_to_caller(64);
    default: abort();
    }
}

static uint16_t scaled_tile(uint16_t tile) {
    CPU.a[1] = OFFSETS;
    word(0, m68k_read16(SCALE) * 2);
    return add16(tile, m68k_read16(OFFSETS + sx16(CPU.d[0])));
}

static uint32_t placed_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x166ca:
        save_regs(3, 7, 2, 4);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 40);
        word(3, skirmish_owner(read_field()));
        word(4, read_field());
        word(5, read_field());
        CPU.d[2] = CPU.a[0] = CPU.a[2];
        word(6, scaled_tile(read_field()));
        word(7, read_field());
        CPU.a[4] = sx16(read_field());
        slot_word(CPU.d[3]);
        push_word(CPU.d[4]);
        push_word(-1);
        return call(294, 0x43326, 0x16706);
    case 0x16706:
        CPU.a[7] += 4;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x1684c : 0x16710);
    case 0x16710:
        m68k_write8(unit + OBJECT_FLAGS, m68k_read8(unit + OBJECT_FLAGS) | 2);
        slot_word(CPU.d[5]);
        word(2, lsl16(sx8(m68k_read8(unit + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(UNIT_TYPES + sx16(CPU.d[2]));
        push_word(m68k_read16(CPU.a[0] + MAX_HIT_POINTS));
        return call(142, 0x199d8, 0x16734);
    case 0x16734: {
        CPU.a[7] += 2;
        m68k_write16(unit + HIT_POINTS, CPU.d[0]);
        uint16_t tile = CPU.d[6];
        result(tile & 63);
        CPU.d[2] = add32(((uint32_t)(tile & 0xfc0) << 18) | (CPU.d[0] << 8), 0x800080);
        m68k_write32(unit + POSITION, CPU.d[2]);
        m68k_write8(unit + BODY_DIRECTION, CPU.d[7]);
        word(0, CPU.a[4]);
        m68k_write8(unit + ACTION, CPU.d[0]);
        m68k_write8(unit + PENDING_ACTION, -1);
        CPU.d[2] = m68k_read16(unit + OBJECT_FLAGS);
        flags_logic16(CPU.d[2]);
        CPU.z = !(CPU.d[2] & 4);
        return resume(254, CPU.z ? 0x1677c : 0x1678e);
    }
    case 0x1677c:
        word(0, sx8(m68k_read8(unit + ACTION)));
        slot_word(CPU.d[0]);
        push_long(unit);
        return call(66, 0x436a0, 0x1678c);
    case 0x1678c:
        CPU.a[7] += 4;
        return resume(16, 0x1678e);
    case 0x1678e:
        m68k_write8(unit + VISIBILITY, 0);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        push_long(unit);
        return call(82, 0x23260, 0x167a4);
    case 0x167a4: case 0x167be:
        CPU.a[7] += pc == 0x167a4 ? 4 : 8;
        if (pc == 0x167be) CPU.d[0] = 1;
        slot_word(pc == 0x167be);
        push_word(1);
        word(0, m68k_read8(unit + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_long(unit);
        return call(110, 0x47e1c, pc == 0x167a4 ? 0x167be : 0x167d6);
    case 0x167d6:
        CPU.a[7] += 8;
        slot_word(0);
        push_long(unit);
        return call(70, 0x47f44, 0x167e4);
    case 0x167e4:
        CPU.a[7] += 4;
        word(3, sx8(m68k_read8(unit + HOUSE)));
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(62, CPU.z ? 0x167f4 : 0x167fa);
    case 0x167f4:
        move_word(3, sx8(m68k_read8(unit + HOUSE)));
        return resume(16, 0x167fa);
    case 0x167fa:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x16802 : 0x16804);
    case 0x16802:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x16804);
    case 0x16804:
        slot_word(CPU.d[3]);
        word(2, lsl16(sx8(m68k_read8(unit + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(UNIT_TYPES + sx16(CPU.d[2]));
        push_word(m68k_read16(CPU.a[0] + 70));
        save(unit + POSITION);
        return call(146, 0x950c, 0x16826);
    case 0x16826:
        CPU.a[7] += 6;
        slot_long(unit);
        return call(56, 0x1220c, 0x16830);
    case 0x16830:
        slot_long(unit);
        return call(40, 0xb394, 0x16838);
    case 0x16838:
        slot_word(CPU.d[6]);
        return call(36, 0x5798, 0x16840);
    case 0x16840:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x16844 : 0x1684c);
    case 0x16844:
        slot_long(unit);
        return call(40, 0x47f2, 0x1684c);
    case 0x1684c:
        CPU.a[0] = CPU.a[2];
        CPU.a[7] += 4;
        restore_regs(3, 7, 2, 4);
        return return_to_caller(112);
    default: abort();
    }
}

/* 'G' records have just a tile, owner and type. A numbered building
 * checks for an occupant first. A player construction yard repaints
 * the initial ten by seven cell view. */
static uint32_t structure(void) {
    uint32_t pc = m68k_cur_block, building = CPU.a[3];
    switch (pc) {
    case 0x16856:
        save_regs(3, 6, 2, 3);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CPU.a[7] + 36);
        cmp16(m68k_read16(CPU.a[7] + 40), 'G');
        return resume(122, CPU.z ? 0x16868 : 0x16896);
    case 0x16868:
        word(2, scaled_tile(read_field()));
        word(3, skirmish_owner(read_field()));
        word(4, read_field());
        slot_word(CPU.d[2]);
        push_word(CPU.d[3]);
        push_word(CPU.d[4]);
        push_word(-1);
        return call(148, 0xe580, 0x16890);
    case 0x16890:
        CPU.a[7] += 6;
        return resume(26, 0x1697e);
    case 0x16896:
        CPU.a[1] = CPU.a[2];
        CPU.a[2] += 2;
        word(3, skirmish_owner(read_field()));
        word(5, read_field());
        CPU.a[2] += 2;
        CPU.a[0] = OFFSETS;
        word(2, m68k_read16(SCALE) * 2);
        word(0, add16(read_field(), m68k_read16(OFFSETS + sx16(CPU.d[2]))));
        word(4, CPU.d[0]);
        slot_word(CPU.d[4]);
        return call(154, 0x1a96e, 0x168be);
    case 0x168be:
        result(CPU.a[0]);
        return resume(14, CPU.z ? 0x168c4 : 0x1697e);
    case 0x168c4:
        CPU.d[6] = UINT32_MAX;
        slot_word(CPU.d[4]);
        push_word(CPU.d[3]);
        push_word(CPU.d[5]);
        push_word(-1);
        return call(74, 0xe580, 0x168d4);
    case 0x168d4:
        CPU.a[7] += 6;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x1697e : 0x168de);
    case 0x168de:
        m68k_write8(building + OBJECT_FLAGS, m68k_read8(building + OBJECT_FLAGS) & ~4);
        m68k_write16(building + BUILDING_STATE, 0);
        word(0, lsl16(sx8(m68k_read8(building + OBJECT_TYPE)), 2));
        CPU.a[1] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        m68k_write16(building + HIT_POINTS, m68k_read16(CPU.a[1] + MAX_HIT_POINTS));
        cmp8(m68k_read8(building + OBJECT_TYPE), 12);
        return resume(156, CPU.z ? 0x1690a : 0x1691c);
    case 0x1690a:
        word(0, sx8(m68k_read8(building + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0x16918);
    case 0x16918:
        m68k_write16(CPU.a[0] + 2, add16(m68k_read16(CPU.a[0] + 2), 1));
        return resume(16, 0x1691c);
    case 0x1691c:
        word(0, sx8(m68k_read8(building + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x1692a : 0x1697e);
    case 0x1692a:
        cmp8(m68k_read8(building + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x16932 : 0x16978);
    case 0x16932:
        m68k_write32(0xffc578, building);
        m68k_write32(0xffc57c, building);
        cmp16(m68k_read16(0xffc050), 6);
        return resume(74, cond_lt() ? 0x1694e : 0x16948);
    case 0x16948:
        m68k_write8(building + 84, 1);
        flags_logic8(1);
        return resume(16, 0x1694e);
    case 0x1694e:
        CPU.d[5] = 0;
        flags_logic32(0);
        return resume(8, 0x16950);
    case 0x16950:
        word(0, add16(CPU.d[5] << 6, m68k_read16(VIEW)));
        word(3, CPU.d[0]);
        CPU.d[4] = 0;
        flags_logic32(0);
        return resume(46, 0x1695e);
    case 0x1695e:
        slot_word(CPU.d[3]);
        return call(36, 0x5ede, 0x16966);
    case 0x16966:
        word(3, CPU.d[3] + 1);
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 10);
        return resume(38, cond_lt() ? 0x1695e : 0x16970);
    case 0x16970:
        word(5, add16(CPU.d[5], 1));
        cmp16(CPU.d[5], 7);
        return resume(30, cond_lt() ? 0x16950 : 0x16978);
    case 0x16978:
        m68k_write32(0xffc578, building);
        flags_logic32(building);
        return resume(20, 0x1697e);
    case 0x1697e:
        CPU.a[0] = CPU.a[2];
        CPU.a[7] += 8;
        restore_regs(3, 6, 2, 3);
        return return_to_caller(96);
    default: abort();
    }
}

/* Reinforcements reserve the object now. The signed high byte of the
 * time field gives six ticks per unit plus one. '+' requests a repeat. */
static uint32_t reinforcement(void) {
    switch (m68k_cur_block) {
    case 0x16988:
        save_regs(3, 7, 2, 3);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CPU.a[7] + 40);
        word(3, m68k_read16(CPU.a[7] + 44));
        for (unsigned i = 4; i <= 7; ++i) word(i, read_field());
        slot_word(0);
        save(UINT32_MAX);
        push_word(CPU.d[4]);
        push_word(CPU.d[5]);
        push_word(-1);
        return call(242, 0x468b2, 0x169b4);
    case 0x169b4:
        CPU.a[7] += 10;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x16a5c : 0x169c0);
    case 0x169c0:
        slot_long(CPU.a[3]);
        return call(40, 0x1220c, 0x169c8);
    case 0x169c8: {
        uint16_t twice = CPU.d[3] * 2;
        uint16_t offset = add16(twice << 2, twice);
        uint32_t record = REINFORCEMENTS + sx16(offset);
        m68k_write16(record, m68k_read16(CPU.a[3]));
        m68k_write16(record + 2, CPU.d[6]);
        word(4, CPU.d[7] & 255);
        word(7, 6 * sx8(CPU.d[7] >> 8) + 1);
        word(5, twice);
        word(1, offset);
        m68k_write16(record + 4, CPU.d[7]);
        CPU.a[0] = PARAMETERS + sx16(offset);
        CPU.a[1] = REINFORCEMENTS + 6;
        word(0, twice);
        word(2, offset);
        m68k_write16(record + 6, m68k_read16(CPU.a[0] + 74));
        cmp16(CPU.d[4], '+');
        return resume(402, CPU.z ? 0x16a44 : 0x16a48);
    }
    case 0x16a44: case 0x16a48:
        CPU.d[2] = m68k_cur_block == 0x16a44;
        flags_logic32(CPU.d[2]);
        return resume(CPU.d[2] ? 18 : 8, 0x16a4a);
    case 0x16a4a:
        CPU.a[1] = REINFORCEMENTS + 8;
        word(0, CPU.d[3] * 2);
        word(3, add16(CPU.d[0] << 2, CPU.d[0]));
        m68k_write16(CPU.a[1] + sx16(CPU.d[3]), CPU.d[2]);
        flags_logic16(CPU.d[2]);
        return resume(60, 0x16a5c);
    case 0x16a5c:
        CPU.a[0] = CPU.a[2];
        CPU.a[7] += 8;
        restore_regs(3, 7, 2, 3);
        return return_to_caller(104);
    default: abort();
    }
}

native_fn scenario_lookup(uint32_t pc) {
    if (pc < 0x16098 || pc > 0x16a5c) return NULL;
    if (pc < 0x1629a) return load;
    if (pc < 0x16418) return finish;
    if (pc < 0x16500) return header;
    if (pc < 0x165ac) return map_record;
    if (pc < 0x16650) return house;
    if (pc < 0x166ca) return team;
    if (pc < 0x16856) return placed_unit;
    if (pc < 0x16988) return structure;
    return reinforcement;
}
