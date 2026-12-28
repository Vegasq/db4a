/* Body/turret turn integration and per-tick fractional movement. */
#include "unit_internal.h"

/* $047E94. Advance by the signed byte rate until the goal is within
 * one step. An update is required on either a 16- or 8-heading change. */
static uint32_t turn(void) {
    uint32_t axis = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x47e94:
        save(axis);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[0] = m68k_read32(CPU.a[7] + 28);
        flags_logic16(m68k_read16(CPU.a[7] + 32));
        return resume(98, CPU.z ? 0x47ea2 : 0x47ea8);
    case 0x47ea2: case 0x47ea8: {
        bool body = m68k_cur_block == 0x47ea2;
        CPU.a[2] = CPU.a[0] + (body ? BODY_TURN : TURRET_TURN);
        return resume(body ? 26 : 16, 0x47eac);
    }
    case 0x47eac:
        move_word(4, sx8(m68k_read8(axis)));
        return resume(22, CPU.z ? 0x47eb2 : 0x47eb6);
    case 0x47eb2:
        return resume(10, 0x47f3c);
    case 0x47eb6:
        word(3, m68k_read8(axis + 1));
        word(5, m68k_read8(axis + 2));
        word(6, sub16(CPU.d[3], CPU.d[5]));
        cmp16(CPU.d[6], 128);
        return resume(62, cond_le() ? 0x47ed0 : 0x47ecc);
    case 0x47ecc:
        word(6, sub16(CPU.d[6], 256));
        return resume(12, 0x47ed0);
    case 0x47ed0:
        cmp16(CPU.d[6], -128);
        return resume(22, cond_ge() ? 0x47eda : 0x47ed6);
    case 0x47ed6:
        word(6, add16(CPU.d[6], 256));
        return resume(12, 0x47eda);
    case 0x47eda:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.n ? 0x47ede : 0x47ee0);
    case 0x47ede:
        word(6, sub16(0, CPU.d[6]));
        return resume(4, 0x47ee0);
    case 0x47ee0:
        word(0, CPU.d[6]);
        word(7, CPU.d[0]);
        word(6, add16(CPU.d[5], CPU.d[4]));
        flags_logic16(CPU.d[4]);
        return resume(30, CPU.n ? 0x47eec : 0x47eee);
    case 0x47eec:
        word(4, sub16(0, CPU.d[4]));
        return resume(4, 0x47eee);
    case 0x47eee:
        word(0, CPU.d[4]);
        cmp16(CPU.d[7], CPU.d[0]);
        return resume(18, cond_gt() ? 0x47efa : 0x47ef4);
    case 0x47ef4:
        m68k_write8(axis, 0);
        move_word(6, CPU.d[3]);
        return resume(16, 0x47efa);
    case 0x47efa:
        m68k_write8(axis + 2, CPU.d[6]);
        word(0, asr16((CPU.d[6] + 8) & 255, 4));
        word(2, asr16((CPU.d[5] + 8) & 255, 4));
        cmp16(CPU.d[0], CPU.d[2]);
        return resume(102, CPU.z ? 0x47f16 : 0x47f2e);
    case 0x47f16:
        word(6, asr16((CPU.d[6] + 16) & 255, 5));
        word(5, asr16((CPU.d[5] + 16) & 255, 5));
        cmp16(CPU.d[6], CPU.d[5]);
        return resume(90, CPU.z ? 0x47f3c : 0x47f2e);
    case 0x47f2e:
        push_long(CPU.a[0]);
        push_word(2);
        return call(56, 0x19b48, 0x47f3a);
    case 0x47f3a:
        CPU.a[7] += 6;
        return resume(16, 0x47f3c);
    case 0x47f3c:
        result(0);
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

/* $0043FA checks two 8.8 positions against a one-tile margin.
 * On success D0 is the lower Y bound, which can itself be zero. */
static uint32_t nearby(void) {
    switch (m68k_cur_block) {
    case 0x43fa:
        CPU.a[0] = CPU.a[7];
        for (int i = 4; i >= 2; --i) save(CPU.d[i]);
        for (int i = 0; i < 5; ++i)
            CPU.d[i] = sx16(m68k_read16(CPU.a[0] + 4 + 2*i));
        CPU.a[0] = CPU.d[0] + 256;
        CPU.a[1] = CPU.d[1] + 256;
        word(4, 256);
        word(0, CPU.d[0] - 256);
        word(1, sub16(CPU.d[1], 256));
        cmp16(CPU.d[2], CPU.d[0]);
        return resume(126, cond_lt() ? 0x4426 : 0x441a);
    case 0x441a:
        cmp16(CPU.d[3], CPU.d[1]);
        return resume(14, cond_lt() ? 0x4426 : 0x441e);
    case 0x441e:
        cmp16(CPU.d[2], CPU.a[0]);
        return resume(14, cond_gt() ? 0x4426 : 0x4422);
    case 0x4422:
        cmp16(CPU.d[3], CPU.a[1]);
        return resume(14, cond_le() ? 0x4428 : 0x4426);
    case 0x4426:
        result(0);
        return resume(8, 0x4428);
    case 0x4428:
        for (int i = 2; i <= 4; ++i) CPU.d[i] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

static uint32_t jitter(void) {
    if (m68k_cur_block == 0x47a6) {
        result(0);
        CPU.d[1] = 3;
        flags_logic32(3);
        return call(40, 0xc0c, 0x47ae);
    }
    uint32_t offset = m68k_read32(0x47ba + sx16(lsl16(CPU.d[0], 2)));
    CPU.d[0] = add32(offset, m68k_read32(CPU.a[7] + 4));
    return return_to_caller(68);
}

/* $047FBA. Foot and tracked units turn before moving. Otherwise
 * speed is accumulated in bytes, and a carry triggers the actual
 * movement with a limit of remaining distance plus 16. */
static uint32_t integrate(void) {
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x47fba:
        save(CPU.a[3]);
        save(unit);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        CPU.a[3] = type_record(CPU.a[2]);
        cmp16(m68k_read16(CPU.a[3] + MOVEMENT_CLASS), 1);
        return resume(166, CPU.z ? 0x47fe2 : 0x47fdc);
    case 0x47fdc:
        flags_logic16(m68k_read16(CPU.a[3] + MOVEMENT_CLASS));
        return resume(22, CPU.z ? 0x47fe2 : 0x48004);
    case 0x47fe2:
        byte(0, m68k_read8(unit + BODY_GOAL));
        cmp8(CPU.d[0], m68k_read8(unit + BODY_DIRECTION));
        return resume(34, CPU.z ? 0x48004 : 0x47fec);
    case 0x47fec:
        push_word(0);
        push_long(unit);
        return call(52, 0x47e94, 0x47ff6);
    case 0x47ff6:
        CPU.a[7] += 6;
        push_long(unit);
        return call(58, 0x1220c, 0x48000);
    case 0x48000:
        CPU.a[7] += 4;
        return resume(26, 0x48058);
    case 0x48004:
        move_word(5, m68k_read8(unit + SPEED));
        return resume(30, CPU.z ? 0x4800e : 0x48010);
    case 0x4800e:
        return resume(10, 0x48058);
    case 0x48010:
        word(4, m68k_read8(unit + SPEED_FRACTION));
        word(3, add16(m68k_read8(unit + SPEED_PROGRESS), CPU.d[4]));
        result(CPU.d[3] & 0xff00);
        return resume(74, CPU.z ? 0x48054 : 0x48028);
    case 0x48028:
        word(3, CPU.d[3] & 255);
        word(5, lsl16(CPU.d[5], 4));
        push_long(m68k_read32(unit + DESTINATION));
        push_long(m68k_read32(unit + POSITION));
        return call(106, 0x115ce, 0x4803c);
    case 0x4803c:
        CPU.a[7] += 8;
        word(0, add16(CPU.d[0], 16));
        word(4, CPU.d[0]);
        cmp16(CPU.d[4], CPU.d[5]);
        return resume(46, !CPU.c ? 0x4804a : 0x48048);
    case 0x48048:
        move_word(5, CPU.d[4]);
        return resume(4, 0x4804a);
    case 0x4804a:
        push_word(CPU.d[5]);
        push_long(unit);
        return call(48, 0x4607c, 0x48052);
    case 0x48052:
        CPU.a[7] += 6;
        return resume(16, 0x48054);
    case 0x48054:
        m68k_write8(unit + SPEED_PROGRESS, CPU.d[3]);
        flags_logic8(CPU.d[3]);
        return resume(12, 0x48058);
    case 0x48058:
        result(0);
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

native_fn motion_lookup(uint32_t pc) {
    if (pc >= 0x47fba && pc <= 0x48058) return integrate;
    if (pc >= 0x43fa && pc <= 0x4428) return nearby;
    if (pc == 0x47a6 || pc == 0x47ae) return jitter;
    if (pc >= 0x47e94 && pc <= 0x47f3c) return turn;
    return NULL;
}
