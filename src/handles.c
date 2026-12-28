/* Tagged references used by the object and script code. The high two
 * bits choose null, unit, building or tile. Indices and the two packed
 * coordinate fields are guest words. All step PCs are ROM addresses. */
#include "unit_internal.h"

static uint16_t reference(void) { return m68k_read16(CPU.a[7] + 4); }

/* Pointer tables use the same bounded lookup for the two object pools.
 * An invalid signed index returns NULL in A0. */
static uint32_t lookup_object(void) {
    uint32_t pc = m68k_cur_block;
    bool unit = pc >= 0x43656;
    uint32_t start = unit ? 0x43656 : 0xbafe;
    uint32_t end = start + 26;
    switch (pc - start) {
    case 0:
        CPU.a[0] = 0;
        move_word(1, reference());
        return resume(30, CPU.n ? end : start + 8);
    case 8:
        cmp16(CPU.d[1], unit ? 102 : 73);
        return resume(22, cond_ge() ? end : start + 14);
    case 14:
        word(1, lsl16(CPU.d[1], 2));
        CPU.a[1] = unit ? UNIT_TABLE : BUILDING_TABLE;
        CPU.a[0] = m68k_read32(CPU.a[1] + sx16(CPU.d[1]));
        return resume(52, end);
    case 26:
        return return_to_caller(16);
    default: abort();
    }
}

/* $02E17C takes the index and kind as two separate words. A unit
 * needs bit 1 set. A tile stores two odd 7-bit coordinates (centres). */
static uint32_t encode_reference(void) {
    switch (m68k_cur_block) {
    case 0x2e17c: {
        word(0, reference());
        uint16_t kind = m68k_read16(CPU.a[7] + 6);
        word(1, add16(kind, kind));
        return resume(46, 0x2e18a + sx16(CPU.d[1]));
    }
    case 0x2e18a: return resume(10, 0x2e1cc);
    case 0x2e18c: return resume(10, 0x2e1b2);
    case 0x2e18e: return resume(10, 0x2e1ac);
    case 0x2e190: {
        uint16_t tile = CPU.d[0];
        uint16_t x = (tile & 63) * 2 + 1;
        uint16_t y = add16((tile & 0xfc0) << 2, 0x80);
        word(1, y);
        move_word(0, TILE_TAG | y | x);
        return return_to_caller(98);
    }
    case 0x2e1ac:
        move_word(0, CPU.d[0] | BUILDING_TAG);
        return return_to_caller(28);
    case 0x2e1b2:
        push_word(CPU.d[0]);
        return call(38, 0x43656, 0x2e1ba);
    case 0x2e1ba:
        word(0, m68k_read16(CPU.a[7]));
        CPU.a[7] += 2;
        move_word(1, m68k_read16(CPU.a[0] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[1] & 2);
        return resume(38, CPU.z ? 0x2e1cc : 0x2e1c6);
    case 0x2e1c6:
        move_word(0, CPU.d[0] | UNIT_TAG);
        return return_to_caller(28);
    case 0x2e1cc:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

/* $02E1D0 (building) and $02E38C (unit) unwrap a matching tag.
 * A wrong tag never consults the pointer table. */
static uint32_t object_reference(void) {
    uint32_t pc = m68k_cur_block;
    bool unit = pc >= 0x2e38c;
    uint32_t start = unit ? 0x2e38c : 0x2e1d0;
    switch (pc - start) {
    case 0:
        word(0, sub16(reference() >> 14, unit ? 1 : 2));
        return resume(56, start + (CPU.z ? 14 : 34));
    case 14:
        word(0, reference() & HANDLE_MASK);
        push_word(CPU.d[0]);
        return call(62, unit ? 0x43656 : 0xbafe, start + 30);
    case 30:
        CPU.a[7] += 2;
        return return_to_caller(32);
    case 34:
        CPU.a[0] = 0;
        return return_to_caller(24);
    default: abort();
    }
}

/* $02E2FA. A tile is always valid. Units require flags 0 and 1,
 * buildings require flag 0. Preserve the cartridge's different null
 * handling for the two pools, including its read at address 4. */
static uint32_t valid_reference(void) {
    switch (m68k_cur_block) {
    case 0x2e2fa: {
        uint16_t ref = reference();
        word(1, ref & HANDLE_MASK);
        word(0, rol16(ref & TILE_TAG, 3));
        return resume(72, 0x2e30e + sx16(CPU.d[0]));
    }
    case 0x2e30e: return return_to_caller(16);
    case 0x2e310: return resume(10, 0x2e316);
    case 0x2e312: return resume(10, 0x2e336);
    case 0x2e314: return resume(10, 0x2e34e);
    case 0x2e316:
        push_word(CPU.d[1]);
        return call(38, 0x43656, 0x2e31e);
    case 0x2e31e:
        CPU.a[7] += 2;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x2e324 : 0x2e326);
    case 0x2e324:
        return return_to_caller(16);
    case 0x2e326:
        word(0, sub16(m68k_read16(CPU.a[0] + OBJECT_FLAGS) & 3, 3));
        return resume(42, CPU.z ? 0x2e34e : 0x2e332);
    case 0x2e336:
        push_word(CPU.d[1]);
        return call(38, 0xbafe, 0x2e33e);
    case 0x2e33e:
        CPU.a[7] += 2;
        move_word(0, m68k_read16(CPU.a[0] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & 1);
        return resume(46, CPU.z ? 0x2e34a : 0x2e34e);
    case 0x2e332: case 0x2e34a:
        result(0);
        return return_to_caller(24);
    case 0x2e34e:
        result(1);
        return return_to_caller(24);
    default: abort();
    }
}

/* $02E256 resolves an object or tile to fixed-point map coordinates.
 * Buildings add an offset selected by the footprint in the type record. */
static uint32_t reference_position(void) {
    switch (m68k_cur_block) {
    case 0x2e256: {
        uint16_t ref = reference();
        word(0, ref & HANDLE_MASK);
        word(1, rol16(ref & TILE_TAG, 3));
        return resume(72, 0x2e26a + sx16(CPU.d[1]));
    }
    case 0x2e26a: return resume(10, 0x2e2ca);
    case 0x2e26c: return resume(10, 0x2e282);
    case 0x2e26e: return resume(10, 0x2e292);
    case 0x2e270: {
        uint16_t x = lsl16(CPU.d[0] & 127, 7);
        word(1, x);
        CPU.d[0] = ((CPU.d[0] & 0x3f80) << 16) | x;
        flags_logic16(x);
        return return_to_caller(66);
    }
    case 0x2e282:
        push_word(CPU.d[0]);
        return call(38, 0x43656, 0x2e28a);
    case 0x2e28a:
        CPU.a[7] += 2;
        result(m68k_read32(CPU.a[0] + POSITION));
        return return_to_caller(48);
    case 0x2e292:
        push_word(CPU.d[0]);
        return call(38, 0xbafe, 0x2e29a);
    case 0x2e29a:
        CPU.a[7] += 2;
        CPU.d[0] = m68k_read32(CPU.a[0] + POSITION);
        CPU.d[1] = m68k_read8(CPU.a[0] + OBJECT_TYPE);
        cmp16(CPU.d[1], 17);
        return resume(74, CPU.z ? 0x2e2ac : 0x2e2ae);
    case 0x2e2ac: return resume(4, 0x2e2ae);
    case 0x2e2ae: {
        CPU.a[0] = BUILDING_TYPES;
        CPU.a[1] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[1] << 2));
        uint16_t layout = m68k_read16(CPU.a[1] + 0x3c) & 7;
        word(1, layout * 4);
        CPU.d[0] = add32(CPU.d[0], m68k_read32(0x2e2ce + layout * 4));
        return return_to_caller(128);
    }
    case 0x2e2ca:
        result(0);
        return return_to_caller(24);
    default: abort();
    }
}

/* $02E352. Resolve either object pool without checking active flags.
 * The tile dispatch goes straight to the same null return as tag 0. */
static uint32_t resolve_object(void) {
    switch (m68k_cur_block) {
    case 0x2e352:
        word(0, reference());
        word(1, rol16(CPU.d[0] & TILE_TAG, 3));
        return resume(60, 0x2e362 + sx16(CPU.d[1]));
    case 0x2e362: return resume(10, 0x2e368);
    case 0x2e364: return resume(10, 0x2e37c);
    case 0x2e366: return resume(10, 0x2e36c);
    case 0x2e368:
        CPU.a[0] = 0;
        return return_to_caller(24);
    case 0x2e36c: case 0x2e37c:
        word(0, CPU.d[0] & HANDLE_MASK);
        push_word(CPU.d[0]);
        return call(50, m68k_cur_block == 0x2e36c ? 0xbafe : 0x43656, m68k_cur_block + 12);
    case 0x2e378: case 0x2e388:
        CPU.a[7] += 2;
        return return_to_caller(32);
    default: abort();
    }
}

native_fn handle_lookup(uint32_t pc) {
    if ((pc >= 0xbafe && pc <= 0xbb18) || (pc >= 0x43656 && pc <= 0x43670))
        return lookup_object;
    if (pc >= 0x2e17c && pc <= 0x2e1cc) return encode_reference;
    if ((pc >= 0x2e1d0 && pc <= 0x2e1f2) || (pc >= 0x2e38c && pc <= 0x2e3ae))
        return object_reference;
    if (pc >= 0x2e256 && pc <= 0x2e2ca) return reference_position;
    if (pc >= 0x2e2fa && pc <= 0x2e34e) return valid_reference;
    if (pc >= 0x2e352 && pc <= 0x2e388) return resolve_object;
    return NULL;
}
