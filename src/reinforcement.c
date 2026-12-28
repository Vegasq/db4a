/* $048060 and $048102. Keep a harvester available, and bring units
 * in from the edge of the map. Ground units travel as linked cargo. */
#include "unit_internal.h"

enum { COUNT = 0xffdcbc, LIST = 0xffdcc0, DEPTH = 0xffc148, INCOMING = 0xffc260 };

static uint32_t present(void) {
    switch (m68k_cur_block) {
    case 0x432d2:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        word(2, m68k_read16(CPU.a[7] + 20));
        word(3, m68k_read16(CPU.a[7] + 22));
        CPU.d[4] = 0;
        CPU.a[3] = LIST;
        CPU.d[1] = CPU.a[1] = UINT32_MAX;
        flags_logic32(CPU.d[1]);
        CPU.a[0] = sx16(m68k_read16(COUNT));
        return resume(138, 0x4331a);
    case 0x432f4:
        CPU.a[2] = m68k_read32(CPU.a[3]);
        cmp16(CPU.d[2], CPU.a[1]);
        return resume(26, CPU.z ? 0x43304 : 0x432fa);
    case 0x432fa: case 0x43308: {
        bool type = m68k_cur_block == 0x43308;
        word(0, sx8(m68k_read8(CPU.a[2] + (type ? OBJECT_TYPE : HOUSE))));
        cmp16(CPU.d[0], CPU.d[type ? 3 : 2]);
        return resume(30, CPU.z ? m68k_cur_block + 10 : 0x43316);
    }
    case 0x43304:
        cmp16(CPU.d[3], CPU.d[1]);
        return resume(14, CPU.z ? 0x43312 : 0x43308);
    case 0x43312: result(1); return resume(18, 0x43320);
    case 0x43316:
        CPU.a[3] += 4;
        word(4, add16(CPU.d[4], 1));
        return resume(24, 0x4331a);
    case 0x4331a:
        cmp16(CPU.d[4], CPU.a[0]);
        return resume(14, cond_lt() ? 0x432f4 : 0x4331e);
    case 0x4331e: result(0); return resume(8, 0x43320);
    case 0x43320:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

static void search(uint16_t type) {
    slot_word(type);
    push_word(CPU.d[3]);
    result(0);
    push_long(0);
}

/* Check cargo first, then the dense unit list. If neither contains
 * a harvester and the house owns a refinery, request a delivery. */
static uint32_t harvester(void) {
    switch (m68k_cur_block) {
    case 0x48060:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        word(3, m68k_read16(CPU.a[7] + 16));
        search(0);
        return call(128, 0x4321c, 0x4807a);
    case 0x4807a:
        CPU.a[7] += 6;
        return resume(26, 0x480a2);
    case 0x4807e:
        m68k_write32(CPU.a[7], CPU.a[2]);
        flags_logic32(CPU.a[2]);
        return call(40, 0x48eb4, 0x48086);
    case 0x48086: case 0x480a2:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        if (m68k_cur_block == 0x48086) return resume(18, CPU.z ? 0x48098 : 0x4808c);
        return resume(18, CPU.z ? 0x480a8 : 0x4807e);
    case 0x4808c:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x48094 : 0x48098);
    case 0x48094: case 0x480ba:
        result(1);
        return resume(18, 0x480fa);
    case 0x48098:
        result(0);
        m68k_write32(CPU.a[7], 0);
        return call(48, 0x43246, 0x480a2);
    case 0x480a8:
        slot_word(HARVESTER);
        push_word(CPU.d[3]);
        return call(50, 0x432d2, 0x480b4);
    case 0x480b4:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x480be : 0x480ba);
    case 0x480be:
        search(12);
        return call(72, 0xb850, 0x480ce);
    case 0x480ce:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x480f8 : 0x480d6);
    case 0x480d6:
        slot_word(2);
        push_word(m68k_read16(CPU.a[2]));
        return call(54, 0x2e17c, 0x480e2);
    case 0x480e2:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(HARVESTER);
        push_word(CPU.d[3]);
        return call(76, 0x48102, 0x480f2);
    case 0x480f2:
        CPU.a[7] += 8;
        result(1);
        return resume(34, 0x480fc);
    case 0x480f8: result(0); return resume(8, 0x480fa);
    case 0x480fa: CPU.a[7] += 4; return resume(16, 0x480fc);
    case 0x480fc:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

static void set_flag(unsigned reg, uint8_t flag) {
    uint32_t addr = CPU.a[reg] + OBJECT_FLAGS;
    uint8_t old = m68k_read8(addr);
    CPU.z = !(old & flag);
    m68k_write8(addr, old | flag);
}

static uint32_t create(unsigned type, bool cargo, unsigned cycles, uint32_t back) {
    m68k_write16(DEPTH, add16(m68k_read16(DEPTH), 1));
    slot_word(cargo ? 0 : CPU.d[7]);
    if (cargo) save(UINT32_MAX);
    else push_long(CPU.d[6]);
    push_word(CPU.d[3]);
    push_word(type);
    push_word(-1);
    return call(cycles, 0x468b2, back);
}

static void created(unsigned reg) {
    CPU.a[7] += 10;
    CPU.a[reg] = CPU.a[0];
    m68k_write16(DEPTH, sub16(m68k_read16(DEPTH), 1));
    result(CPU.a[reg]);
}

/* Sample the two coordinates independently. If the position is
 * visible, retry once using the side selected by XOR 3. */
static uint32_t arrival(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x48102:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        for (int i = 3; i <= 5; ++i) word(i, m68k_read16(CPU.a[7] + 34 + 2*i));
        flags_logic16(CPU.d[5]);
        return call(156, 0x4396, 0x4811a);
    case 0x4811a:
        word(0, CPU.d[0] & 3);
        word(7, CPU.d[0]);
        slot_word(CPU.d[3]);
        push_word(CPU.d[7]);
        return call(66, 0x1ad6c, 0x4812c);
    case 0x4812c: case 0x4817c:
        CPU.a[7] += 2;
        result(sx16(CPU.d[0]));
        push_long(CPU.d[0]);
        push_word(CPU.d[3]);
        if (pc == 0x4817c) word(7, CPU.d[7] ^ 3);
        push_word(CPU.d[7]);
        return pc == 0x4812c ? call(82, 0x1ad6c, 0x4813c) : call(94, 0x1ad6c, 0x48190);
    case 0x4813c: case 0x48190:
        CPU.a[7] += 4;
        CPU.d[2] = restore() & 63;
        CPU.d[6] = add32(((CPU.d[0] & 0xfc0) << 18) | (CPU.d[2] << 8), 0x800080);
        result(CPU.d[6]);
        if (pc == 0x48190) return resume(152, 0x481b4);
        m68k_write32(CPU.a[7], CPU.d[6]);
        return call(192, 0x5de6, 0x48168);
    case 0x48168:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x481b4 : 0x4816c);
    case 0x4816c:
        slot_word(CPU.d[3]);
        word(0, CPU.d[7] ^ 3);
        push_word(CPU.d[0]);
        return call(62, 0x1ad6c, 0x4817c);
    case 0x481b4:
        slot_word(CPU.d[3]);
        return call(36, 0x2291e, 0x481bc);
    case 0x481bc:
        CPU.a[4] = CPU.a[0];
        m68k_write32(CPU.a[7], 0x20002000);
        push_long(CPU.d[6]);
        return call(66, 0x115f4, 0x481cc);
    case 0x481cc:
        CPU.a[7] += 4;
        word(7, CPU.d[0]);
        word(0, lsl16(CPU.d[4], 2));
        CPU.a[0] = m68k_read32(UNIT_TYPES + sx16(CPU.d[0]));
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(106, CPU.z ? 0x481e6 : 0x4823a);
    case 0x481e6: return create(CPU.d[4], false, 100, 0x481fc);
    case 0x481fc:
        created(2);
        return resume(54, CPU.z ? 0x48234 : 0x4820c);
    case 0x4820c:
        set_flag(2, 2);
        flags_logic16(CPU.d[5]);
        return resume(34, CPU.z ? 0x48220 : 0x48216);
    case 0x48216:
        slot_word(CPU.d[5]);
        push_long(CPU.a[2]);
        return call(46, 0x47d18, 0x4821e);
    case 0x4821e: CPU.a[7] += 4; return resume(16, 0x48220);
    case 0x48220:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 26);
        return resume(30, CPU.z ? 0x48228 : 0x4822e);
    case 0x48228:
        m68k_write32(INCOMING, CPU.a[2]);
        flags_logic32(CPU.a[2]);
        return resume(20, 0x4822e);
    case 0x4822e: CPU.a[0] = CPU.a[2]; return resume(14, 0x48342);
    case 0x48234: CPU.a[0] = 0; return resume(18, 0x48342);
    default: abort();
    }
}
static uint32_t cargo(void) {
    uint32_t pc = m68k_cur_block, carrier = CPU.a[3];
    switch (pc) {
    case 0x4823a:
        search(0);
        return call(72, 0x4321c, 0x4824a);
    case 0x4824a: CPU.a[7] += 6; return resume(26, 0x48274);
    case 0x4824e:
        cmp8(m68k_read8(carrier + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x48256 : 0x4826a);
    case 0x48256:
        flags_logic16(m68k_read16(carrier + MOVE_TARGET));
        return resume(22, CPU.z ? 0x4825c : 0x4826a);
    case 0x4825c:
        m68k_write32(CPU.a[7], m68k_read32(carrier + POSITION));
        flags_logic32(m68k_read32(CPU.a[7]));
        return call(52, 0x5de6, 0x48266);
    case 0x48266:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x4827a : 0x4826a);
    case 0x4826a:
        result(0);
        m68k_write32(CPU.a[7], 0);
        return call(48, 0x43246, 0x48274);
    case 0x48274:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x4827a : 0x4824e);
    case 0x4827a:
        result(carrier);
        return resume(14, CPU.z ? 0x4827e : 0x482d2);
    case 0x4827e: return create(0, false, 104, 0x48296);
    case 0x48296:
        created(3);
        return resume(54, CPU.z ? 0x482d2 : 0x482a6);
    case 0x482a6:
        slot_word(m68k_read16(PLAYER_HOUSE));
        push_word(CPU.d[3]);
        return call(58, 0x23720, 0x482b4);
    case 0x482b4: case 0x482c6:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? (pc == 0x482b4 ? 0x482ba : 0x482d2) : 0x482cc);
    case 0x482ba:
        slot_word(0);
        push_word(CPU.d[3]);
        return call(50, 0x432d2, 0x482c6);
    case 0x482cc:
        set_flag(3, 2);
        return resume(20, 0x482d2);
    case 0x482d2:
        result(carrier);
        return resume(14, CPU.z ? 0x48330 : 0x482d6);
    case 0x482d6: return create(CPU.d[4], true, 114, 0x482f0);
    case 0x482f0:
        created(2);
        return resume(54, CPU.z ? 0x4832a : 0x48300);
    case 0x48300:
        set_flag(3, 1);
        word(0, m68k_read16(CPU.a[2]));
        m68k_write8(carrier + LINKED_UNIT, CPU.d[0]);
        cmp16(CPU.d[4], HARVESTER);
        return resume(62, CPU.z ? 0x48312 : 0x48318);
    case 0x48312:
        m68k_write8(CPU.a[2] + AMOUNT, 1);
        flags_logic8(1);
        return resume(16, 0x48318);
    case 0x48318:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x48326 : 0x4831c);
    case 0x4831c:
        slot_word(CPU.d[5]);
        push_long(carrier);
        return call(46, 0x47d18, 0x48324);
    case 0x48324: CPU.a[7] += 4; return resume(16, 0x48326);
    case 0x48326: CPU.a[0] = CPU.a[2]; return resume(14, 0x48342);
    case 0x4832a:
        m68k_write32(CPU.a[7], carrier);
        flags_logic32(carrier);
        return call(36, 0x4706a, 0x48330);
    case 0x48330:
        cmp16(CPU.d[4], HARVESTER);
        return resume(22, CPU.z ? 0x48336 : 0x48340);
    case 0x48336:
        flags_logic16(m68k_read16(CPU.a[4] + 2));
        return resume(22, CPU.z ? 0x4833c : 0x48340);
    case 0x4833c:
        m68k_write16(CPU.a[4] + 2, add16(m68k_read16(CPU.a[4] + 2), 1));
        return resume(16, 0x48340);
    case 0x48340: CPU.a[0] = 0; return resume(8, 0x48342);
    case 0x48342:
        CPU.a[7] += 4;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

native_fn reinforcement_lookup(uint32_t pc) {
    if (pc >= 0x432d2 && pc <= 0x43320) return present;
    if (pc >= 0x48060 && pc <= 0x480fc) return harvester;
    if (pc >= 0x48102 && pc <= 0x48234) return arrival;
    if (pc >= 0x4823a && pc <= 0x48342) return cargo;
    return NULL;
}
