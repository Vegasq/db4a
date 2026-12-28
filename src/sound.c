/* 68000 sound requests. Effect and voice IDs use separate signed
 * byte maps. The driver consumes most IDs immediately, with a single
 * deferred slot in work RAM for the middle range. */
#include "unit_internal.h"

enum {
    MUSIC = 0xffdc50, EFFECTS = 0xffdc51,
    CURRENT_VOICE = 0xffc8b4, LAST_CHOICE = 0xffc8b8, CURRENT_TRACK = 0xffc8bc,
    TRACK_TIMER = 0xffc574, DEFERRED = 0xfffff800,
    PLAY = 0x2dd1e, STOP = 0x2ddc4
};

static uint32_t request_effect(void) {
    switch (m68k_cur_block) {
    case 0xa7d8:
        flags_logic8(m68k_read8(EFFECTS));
        return resume(26, CPU.z ? 0xa804 : 0xa7e0);
    case 0xa7e0:
        cmp16(m68k_read16(CPU.a[7] + 4), 64);
        return resume(30, cond_gt() ? 0xa804 : 0xa7e8);
    case 0xa7e8:
        CPU.a[0] = 0x6a876 + sx16(m68k_read16(CPU.a[7] + 4));
        result(sx8(m68k_read8(CPU.a[0])));
        return resume(62, CPU.n ? 0xa804 : 0xa7fa);
    case 0xa7fa:
        push_long(CPU.d[0]);
        return call(42, PLAY, 0xa802);
    case 0xa802:
        CPU.a[7] += 4;
        return resume(16, 0xa804);
    case 0xa804:
        return return_to_caller(16);
    default: abort();
    }
}

static uint32_t request_voice(void) {
    switch (m68k_cur_block) {
    case 0xa8de:
        push_long(CPU.d[3]);
        flags_logic8(m68k_read8(EFFECTS));
        return resume(40, CPU.z ? 0xa930 : 0xa8e8);
    case 0xa8e8:
        cmp16(m68k_read16(CPU.a[7] + 8), 94);
        return resume(30, cond_ge() ? 0xa930 : 0xa8f0);
    case 0xa8f0:
        CPU.a[0] = 0x6a954 + sx16(m68k_read16(CPU.a[7] + 8));
        CPU.d[3] = sx8(m68k_read8(CPU.a[0]));
        flags_logic32(CPU.d[3]);
        return resume(62, CPU.n ? 0xa930 : 0xa902);
    case 0xa902:
        CPU.d[0] = sx16(m68k_read16(CURRENT_VOICE));
        cmp32(CPU.d[0], CPU.d[3]);
        return resume(36, CPU.z ? 0xa926 : 0xa90e);
    case 0xa90e:
        CPU.d[0] = sx16(m68k_read16(CURRENT_VOICE));
        push_long(CPU.d[0]);
        return call(62, STOP, 0xa91e);
    case 0xa91e:
        CPU.a[7] += 4;
        m68k_write16(CURRENT_VOICE, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(32, 0xa926);
    case 0xa926:
        push_long(CPU.d[3]);
        return call(42, PLAY, 0xa92e);
    case 0xa92e:
        CPU.a[7] += 4;
        return resume(16, 0xa930);
    case 0xa930:
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(28);
    default: abort();
    }
}

/* Requests 8..12 reroll to avoid repeating the last choice. The
 * table pairs a driver ID with a signed duration, both words. */
static uint32_t request_track(void) {
    switch (m68k_cur_block) {
    case 0xa806:
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        move_word(3, m68k_read16(CPU.a[7] + 16));
        return resume(66, CPU.z ? 0xa812 : 0xa82e);
    case 0xa812: case 0xa876: case 0xa8b6:
        CPU.d[0] = sx16(m68k_read16(CURRENT_TRACK));
        slot_long(CPU.d[0]);
        return call(60, STOP, m68k_cur_block + 16);
    case 0xa822:
        m68k_write16(CURRENT_TRACK, 0);
        flags_logic16(0);
        return resume(30, 0xa8d6);
    case 0xa82e:
        flags_logic8(m68k_read8(MUSIC));
        return resume(26, CPU.z ? 0xa8ae : 0xa836);
    case 0xa836:
        cmp16(CPU.d[3], 8);
        return resume(22, cond_lt() ? 0xa866 : 0xa83c);
    case 0xa83c:
        cmp16(CPU.d[3], 12);
        return resume(22, cond_gt() ? 0xa866 : 0xa842);
    case 0xa842:
        return resume(10, 0xa858);
    case 0xa844:
        slot_word(4);
        push_word(0);
        return call(54, 0x437e, 0xa852);
    case 0xa852:
        CPU.a[7] += 2;
        word(0, add16(CPU.d[0], 8));
        move_word(3, CPU.d[0]);
        return resume(28, 0xa858);
    case 0xa858:
        cmp16(CPU.d[3], m68k_read16(LAST_CHOICE));
        return resume(26, CPU.z ? 0xa844 : 0xa860);
    case 0xa860:
        m68k_write16(LAST_CHOICE, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(16, 0xa866);
    case 0xa866:
        CPU.a[1] = 0x6a8b8;
        word(4, lsl16(CPU.d[3], 2));
        move_word(4, m68k_read16(CPU.a[1] + sx16(CPU.d[4])));
        return resume(62, CPU.n ? 0xa8d6 : 0xa876);
    case 0xa886:
        m68k_write16(CURRENT_TRACK, CPU.d[4]);
        CPU.a[1] = 0x6a8ba;
        word(3, lsl16(CPU.d[3], 2));
        m68k_write16(TRACK_TIMER, m68k_read16(CPU.a[1] + sx16(CPU.d[3])));
        CPU.d[4] = sx16(CPU.d[4]);
        slot_long(CPU.d[4]);
        return call(120, PLAY, 0xa8a6);
    case 0xa8a6:
        m68k_write16(0xffdc52, CPU.d[4]);
        flags_logic16(CPU.d[4]);
        return resume(26, 0xa8d6);
    case 0xa8ae:
        flags_logic16(m68k_read16(TRACK_TIMER));
        return resume(26, CPU.n ? 0xa8d6 : 0xa8b6);
    case 0xa8c6:
        m68k_write16(CURRENT_TRACK, 0);
        m68k_write16(TRACK_TIMER, 0xffff);
        flags_logic16(0xffff);
        return resume(40, 0xa8d6);
    case 0xa8d6:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        return return_to_caller(60);
    default: abort();
    }
}
static uint32_t dispatch_sound(void) {
    switch (m68k_cur_block) {
    case PLAY:
        CPU.d[0] = m68k_read32(CPU.a[7] + 4);
        byte(1, m68k_read8(0x2dd54 + sx16(CPU.d[0])));
        flags_logic8(CPU.d[1]);
        return resume(40, CPU.z ? 0x2dd2c : 0x2dd28);
    case 0x2dd28: case 0x2ddba:
        return resume(16, 0x1664);
    case 0x2dd2c:
        CPU.a[0] = DEFERRED;
        CPU.d[1] = add16(m68k_read8(CPU.a[0]), 1);
        cmp16(CPU.d[1], 2);
        return resume(62, cond_ge() ? 0x2dd4a : 0x2dd3c);
    case 0x2dd3c:
        mask_interrupts();
        m68k_write8(CPU.a[0] + sx16(CPU.d[1]), CPU.d[0]);
        m68k_write8(CPU.a[0], CPU.d[1]);
        restore_sr();
        return resume(52, 0x2dd4a);
    case 0x2dd4a: case 0x2ddb8:
        return return_to_caller(16);
    case 0x2ddae:
        flags_logic8(m68k_read8(EFFECTS));
        return resume(26, CPU.z ? 0x2ddb8 : 0x2ddba);
    case STOP:
        return resume(16, 0x167a);
    case 0x2ddca: case 0x2ddd6:
        CPU.d[0] = 41;
        push_long(CPU.d[0]);
        return call(46, m68k_cur_block == 0x2ddca ? 0x1664 : 0x167a, m68k_cur_block + 8);
    case 0x2ddd2: case 0x2ddde:
        CPU.a[7] += 4;
        return return_to_caller(32);
    default: abort();
    }
}

/* $00A786. Decrement a unit effect timer by the elapsed ticks.
 * The adjacent word is a sign-extended RAM pointer. */
static uint32_t update_effect(void) {
    switch (m68k_cur_block) {
    case 0xa786:
        save(CPU.d[2]);
        result(m68k_read32(CPU.a[7] + 8));
        return resume(40, CPU.z ? 0xa7d4 : 0xa78e);
    case 0xa78e:
        CPU.a[0] = CPU.d[0];
        word(1, m68k_read16(0xfffffe));
        CPU.d[0] = sub16(m68k_read8(CPU.a[0] + 5), CPU.d[1]);
        return resume(50, cond_gt() ? 0xa7b4 : 0xa79e);
    case 0xa79e:
        CPU.a[1] = sx16(m68k_read16(CPU.a[0] + 6));
        m68k_write16(CPU.a[1] + 4, 0);
        m68k_write8(CPU.a[1] + 7, m68k_read8(CPU.a[1] + 7) & ~32);
        result(0);
        m68k_write8(CPU.a[0] + 5, 0);
        return resume(76, 0xa7d4);
    case 0xa7b4:
        m68k_write8(CPU.a[0] + 5, CPU.d[0]);
        CPU.a[1] = sx16(m68k_read16(CPU.a[0] + 6));
        flags_logic8(m68k_read8(CPU.a[1] + 4));
        return resume(46, cond_gt() ? 0xa7d4 : 0xa7c2);
    case 0xa7c2:
        result(m68k_read8(CPU.a[1]));
        return resume(26, CPU.z ? 0xa7d2 : 0xa7c8);
    case 0xa7c8:
        push_word(CPU.d[0]);
        return call(38, 0xa7d8, 0xa7d0);
    case 0xa7d0:
        CPU.a[7] += 2;
        return resume(16, 0xa7d2);
    case 0xa7d2:
        result(1);
        return resume(8, 0xa7d4);
    case 0xa7d4:
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return return_to_caller(28);
    default: abort();
    }
}

native_fn sound_lookup(uint32_t pc) {
    if (pc >= 0xa786 && pc <= 0xa7d4) return update_effect;
    if (pc >= 0xa7d8 && pc <= 0xa804) return request_effect;
    if (pc >= 0xa806 && pc <= 0xa8d6) return request_track;
    if (pc >= 0xa8de && pc <= 0xa930) return request_voice;
    if ((pc >= PLAY && pc <= 0x2dd4a) || (pc >= 0x2ddae && pc <= 0x2ddde))
        return dispatch_sound;
    return NULL;
}
