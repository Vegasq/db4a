/* EMC interpreter, $016E78..$0173ED.
 *
 * One invocation ends at the original block boundary, even inside a single
 * script instruction. The scheduler can deliver an interrupt or save the
 * machine there. All state lives in the guest registers, context and stack.
 * A2 is the context, D1 the operand, and D3/D4 hold the expression operands.
 * The stack grows downward. Its index and the frame index are signed bytes.
 */
#include "script.h"
#include "hal.h"
#include "native_step.h"
#include <stdlib.h>

enum {
    IP = 0, DESCRIPTOR = 4, RESULT = 8, FRAME = 10, TOP = 11, VARIABLES = 12,
    STACK = 22, STATE = 52,
    DATA = 4, ORDER = 8, CALLBACKS = 16,
    OPCODES = 0x16f44, OPERATORS = 0x172a0
};

static uint32_t leave(unsigned cycles) {
    CPU.d[3] = restore();
    CPU.d[4] = restore();
    CPU.a[2] = restore();
    return resume(cycles, restore());
}

static uint32_t success(unsigned cycles) {
    result(1);
    return leave(cycles);
}

static uint32_t stop(uint32_t ctx) {
    m68k_write32(ctx + IP, 0);
    result(0);
    return leave(72);
}

static void clear_context(uint32_t ctx) {
    m68k_write32(ctx + IP, 0);
    m68k_write8(ctx + STATE, 0);
    m68k_write8(ctx + FRAME, 17);
    m68k_write8(ctx + TOP, 15);
}

/* Initialize, select an ORDR entry, or test whether the context is live. */
static uint32_t context_step(uint32_t pc) {
    uint32_t ctx = CPU.a[0];
    switch (pc) {
    case 0x16e78:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x16e9a : 0x16e80);
    case 0x16e80: {
        clear_context(ctx);
        CPU.d[0] = 0;
        uint32_t descriptor = m68k_read32(CPU.a[7] + 8);
        m68k_write32(ctx + DESCRIPTOR, descriptor);
        flags_logic32(descriptor);
        return resume(92, 0x16e9a);
    }
    case 0x16e9c:
        result(m68k_read32(CPU.a[7] + 4));
        return resume(26, CPU.z ? 0x16eda : 0x16ea2);
    case 0x16ea2:
        CPU.a[0] = CPU.d[0];
        result(m68k_read32(CPU.a[0] + DESCRIPTOR));
        return resume(30, CPU.z ? 0x16eda : 0x16eaa);
    case 0x16eaa: {
        uint32_t descriptor = CPU.d[0];
        clear_context(ctx);
        CPU.d[1] = m68k_read32(descriptor + DATA);
        CPU.d[0] = m68k_read32(descriptor + ORDER);
        uint32_t index = sx16(m68k_read16(CPU.a[7] + 8));
        uint32_t entry = sx16(m68k_read16(CPU.d[0] + 2 * index));
        CPU.a[1] = CPU.d[1] + 2 * entry;
        m68k_write32(ctx + IP, CPU.a[1]);
        flags_logic32(CPU.a[1]);
        return resume(174, 0x16eda);
    }
    case 0x16edc:
        result(m68k_read32(CPU.a[7] + 4));
        return resume(26, CPU.z ? 0x16eee : 0x16ee2);
    case 0x16ee2:
        CPU.a[0] = CPU.d[0] + DESCRIPTOR;
        result(m68k_read32(CPU.d[0] + IP));
        return resume(26, CPU.z ? 0x16eee : 0x16ee8);
    case 0x16ee8:
        result(m68k_read32(CPU.a[0]));
        return resume(22, CPU.z ? 0x16eee : 0x16eec);
    case 0x16eec:
        result(1);
        return resume(8, 0x16eee);
    case 0x16e9a: case 0x16eda: case 0x16eee:
        return resume(16, restore());
    default: abort();
    }
}

/* The two dispatch tables contain signed word offsets relative to their
 * own bases. Preserve the actual bus lookup, even for an invalid selector. */
static uint32_t dispatch(unsigned cycles, uint32_t base) {
    uint16_t offset = m68k_read16(base + sx16(CPU.d[0]));
    move_word(0, offset);
    return resume(cycles, base + sx16(offset));
}

static uint32_t fetch_step(uint32_t pc, uint32_t ctx) {
    switch (pc) {
    case 0x16ef0:
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        result(CPU.a[2]);
        return resume(66, CPU.z ? 0x173e8 : 0x16efe);
    case 0x16efe:
        result(m68k_read32(ctx + IP));
        return resume(22, CPU.z ? 0x173e8 : 0x16f04);
    case 0x16f04: {  /* bit 15 selects a direct jump */
        CPU.a[1] = m68k_read32(ctx + IP);
        m68k_write32(ctx + IP, add32(CPU.a[1], 2));
        uint16_t header = m68k_read16(CPU.a[1]);
        word(3, header);
        word(4, (header >> 8) & 31);
        CPU.d[1] = 0;
        flags_logic16(header);
        return resume(86, CPU.n ? 0x16f16 : 0x16f20);
    }
    case 0x16f16:
        CPU.d[4] = CPU.d[1];
        word(3, CPU.d[3] & 0x7fff);
        move_word(1, CPU.d[3]);
        return resume(30, 0x16f38);
    case 0x16f20:  /* signed byte takes precedence over an extra word */
        CPU.z = !(CPU.d[3] & 0x4000);
        return resume(18, CPU.z ? 0x16f2c : 0x16f26);
    case 0x16f26:
        word(3, sx8(CPU.d[3]));
        move_word(1, CPU.d[3]);
        return resume(18, 0x16f38);
    case 0x16f2c:
        CPU.z = !(CPU.d[3] & 0x2000);
        return resume(18, CPU.z ? 0x16f38 : 0x16f32);
    case 0x16f32:
        CPU.a[0] = m68k_read32(ctx + IP);
        m68k_write32(ctx + IP, add32(CPU.a[0], 2));
        move_word(1, m68k_read16(CPU.a[0]));
        return resume(44, 0x16f38);
    case 0x16f38:
        word(0, CPU.d[4]);
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        return dispatch(44, OPCODES);
    default: abort();
    }
}

/* The last arithmetic before a stack access doubles a signed byte index
 * as a word. Its carry survives subsequent MOVE instructions in X. */
static uint32_t stack_offset(uint8_t index) {
    uint16_t i = (uint16_t)sx8(index);
    return sx16(add16(i, i));
}

static uint32_t push_slot(uint32_t ctx) {
    uint8_t index = m68k_read8(ctx + TOP) - 1;
    m68k_write8(ctx + TOP, index);
    return ctx + STACK + stack_offset(index);
}

static uint32_t pop_slot(uint32_t ctx) {
    uint8_t index = m68k_read8(ctx + TOP);
    m68k_write8(ctx + TOP, index + 1);
    return ctx + STACK + stack_offset(index);
}

static uint32_t push_frame(uint32_t ctx) {
    /* The saved word position skips the jump following the frame setup. */
    uint32_t position = asr32(CPU.d[0], 1);
    uint32_t slot = push_slot(ctx);
    m68k_write16(slot, position + 1);
    slot = push_slot(ctx);
    CPU.a[0] = slot - STACK;
    CPU.d[1] = CPU.a[1] = ctx + FRAME;
    m68k_write16(slot, sx8(m68k_read8(ctx + FRAME)));
    m68k_write8(ctx + FRAME, add8(m68k_read8(ctx + TOP), 2));
    return success(286);
}

static uint32_t pop_frame(uint32_t ctx) {
    m68k_write8(ctx + FRAME, m68k_read16(pop_slot(ctx)));
    CPU.a[1] = ctx + TOP;
    uint32_t position = sx16(m68k_read16(pop_slot(ctx)));
    CPU.a[0] = m68k_read32(ctx + DESCRIPTOR);
    uint32_t address = add32(position * 2, m68k_read32(CPU.a[0] + DATA));
    m68k_write32(ctx + IP, address);
    return success(248);
}

/* Opcodes 5..7 and 9..11 share the address calculation. Variables are
 * relative to the context. Locals and arguments lie on opposite sides
 * of the frame. The local store sign-extends just the low operand byte. */
enum variable_kind { CONTEXT_VAR, LOCAL, ARGUMENT };

static uint32_t variable_address(uint32_t ctx, enum variable_kind kind, bool store) {
    uint32_t base = ctx + VARIABLES;
    if (kind == LOCAL) {
        if (store) word(1, -(sx8(CPU.d[1]) + 2));
        else CPU.d[1] = -(sx16(CPU.d[1]) + 2);
    }
    if (kind != CONTEXT_VAR) {
        base = ctx + STACK - (kind == ARGUMENT ? 2 : 0);
        word(1, CPU.d[1] + sx8(m68k_read8(ctx + FRAME)));
    }
    word(1, add16(CPU.d[1], CPU.d[1]));
    return base + sx16(CPU.d[1]);
}

static uint32_t stack_step(uint32_t pc, uint32_t ctx) {
    uint32_t slot, address;
    switch (pc) {
    case 0x16f84: case 0x16fb6: case 0x170f4: case 0x17138:
        return stop(ctx);
    case 0x16f8e:  /* direct jump, preserving D1's high word */
        CPU.a[0] = m68k_read32(ctx + DESCRIPTOR);
        CPU.d[1] = add32(CPU.d[1] * 2, m68k_read32(CPU.a[0] + DATA));
        m68k_write32(ctx + IP, CPU.d[1]);
        return success(116);
    case 0x16fa2:
        m68k_write16(ctx + RESULT, CPU.d[1]);
        return success(72);
    case 0x16fae:  /* 0 pushes the result, 1 creates a call frame */
        move_word(0, CPU.d[1]);
        return resume(14, CPU.z ? 0x16fc0 : 0x16fb2);
    case 0x16fb2:
        word(0, sub16(CPU.d[0], 1));
        return resume(18, CPU.z ? 0x16fde : 0x16fb6);
    case 0x16fc0:
        CPU.a[0] = CPU.a[1] = ctx;
        slot = push_slot(ctx);
        m68k_write16(slot, m68k_read16(ctx + RESULT));
        return success(134);
    case 0x16fde:
        CPU.d[0] = m68k_read32(ctx + IP);
        CPU.a[0] = m68k_read32(ctx + DESCRIPTOR);
        CPU.d[1] = m68k_read32(CPU.a[0] + DATA);
        CPU.d[0] = sub32(CPU.d[0], CPU.d[1]);
        return resume(62, CPU.n ? 0x16fec : 0x16fee);
    case 0x16fec:  /* round negative byte offsets toward zero before ASR */
        CPU.d[0] = add32(CPU.d[0], 1);
        return resume(16, 0x16fee);
    case 0x16fee:
        return push_frame(ctx);
    case 0x17036:  /* immediate, both opcode 3 and 4 */
        CPU.a[0] = ctx;
        m68k_write16(push_slot(ctx), CPU.d[1]);
        return success(122);
    case 0x17050: case 0x17070: case 0x1709e: {  /* load variable/local/argument */
        enum variable_kind kind = pc == 0x17050 ? CONTEXT_VAR : pc == 0x17070 ? LOCAL : ARGUMENT;
        address = variable_address(ctx, kind, false);
        CPU.a[0] = CPU.a[1] = ctx;
        slot = push_slot(ctx);
        m68k_write16(slot, m68k_read16(address));
        return success(kind == CONTEXT_VAR ? 140 : kind == LOCAL ? 186 : 160);
    }
    case 0x170c6:  /* 0 pops the result, 1 returns from a call */
        move_word(0, CPU.d[1]);
        return resume(14, CPU.z ? 0x170d2 : 0x170ca);
    case 0x170ca:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x170ec : 0x170d0);
    case 0x170d0:
        return resume(10, 0x17138);
    case 0x170d2:
        CPU.a[1] = ctx + TOP;
        m68k_write16(ctx + RESULT, m68k_read16(pop_slot(ctx)));
        return success(126);
    case 0x170ec:
        cmp8(m68k_read8(ctx + TOP), 15);
        return resume(30, CPU.z ? 0x170f4 : 0x170fe);
    case 0x170fe:
        return pop_frame(ctx);
    case 0x17142: case 0x1715e: case 0x1718e: {  /* store variable/local/argument */
        enum variable_kind kind = pc == 0x17142 ? CONTEXT_VAR : pc == 0x1715e ? LOCAL : ARGUMENT;
        slot = pop_slot(ctx);
        CPU.a[0] = ctx + TOP;
        if (kind == LOCAL) CPU.a[1] = slot;
        if (kind == ARGUMENT) {
            CPU.a[0] = slot - (ctx + STACK);
            CPU.a[1] = ctx + TOP;
        }
        address = variable_address(ctx, kind, true);
        m68k_write16(address, m68k_read16(slot));
        return success(kind == CONTEXT_VAR ? 132 : kind == LOCAL ? 190 : 156);
    }
    case 0x171b4:
        m68k_write8(ctx + TOP, add8(m68k_read8(ctx + TOP), CPU.d[1]));
        return success(72);
    case 0x171c0:
        m68k_write8(ctx + TOP, sub8(m68k_read8(ctx + TOP), CPU.d[1]));
        return success(72);
    default: abort();
    }
}

static uint32_t control_step(uint32_t pc, uint32_t ctx) {
    switch (pc) {
    case 0x171cc: {  /* Native callback receives a single context pointer. */
        uint32_t descriptor = m68k_read32(ctx + DESCRIPTOR);
        uint32_t table = m68k_read32(descriptor + CALLBACKS);
        uint16_t offset = lsl16(CPU.d[1] & 0xff, 2);
        word(1, offset);
        CPU.a[0] = m68k_read32(table + offset);
        flags_logic32(ctx);
        save(ctx);
        save(0x171e2);
        return resume(110, CPU.a[0]);
    }
    case 0x171e2:
        CPU.a[7] += 4;
        m68k_write16(ctx + RESULT, CPU.d[0]);
        return success(88);
    case 0x171f0: {  /* jump if zero */
        CPU.a[1] = ctx + TOP;
        uint32_t slot = pop_slot(ctx);
        word(0, slot - (ctx + STACK));
        flags_logic16(m68k_read16(slot));
        return resume(68, CPU.z ? 0x17204 : 0x173e6);
    }
    case 0x17204:
        CPU.a[0] = m68k_read32(ctx + DESCRIPTOR);
        CPU.d[1] = add32((CPU.d[1] & 0x7fff) * 2, m68k_read32(CPU.a[0] + DATA));
        m68k_write32(ctx + IP, CPU.d[1]);
        return success(132);
    case 0x173a0:  /* return a value, or terminate at the outermost frame */
        cmp8(m68k_read8(ctx + TOP), 15);
        return resume(30, CPU.z ? 0x173a8 : 0x173b2);
    case 0x173a8:
        return stop(ctx);
    case 0x173b2: {
        CPU.a[1] = ctx + TOP;
        m68k_write16(ctx + RESULT, m68k_read16(pop_slot(ctx)));
        uint32_t slot = pop_slot(ctx);
        word(0, slot - (ctx + STACK));
        CPU.a[1] = sx16(m68k_read16(slot));
        m68k_write8(ctx + STATE, 0);
        CPU.a[0] = m68k_read32(ctx + DESCRIPTOR);
        CPU.a[1] = CPU.a[1] * 2 + m68k_read32(CPU.a[0] + DATA);
        m68k_write32(ctx + IP, CPU.a[1]);
        flags_logic32(CPU.a[1]);
        return resume(196, 0x173e6);
    }
    case 0x173e6:
        result(1);
        return resume(8, 0x173e8);
    case 0x173e8:
        return leave(52);
    default: abort();
    }
}

/* DIVS leaves the remainder in the high word. The modulo path handles
 * overflow separately before swapping the remainder into the low word. */
static void divide(void) {
    int32_t a = (int16_t)CPU.d[3], b = (int16_t)CPU.d[4];
    CPU.d[3] = (uint32_t)a;
    flags_logic32(CPU.d[3]);
    if (!b) {
        m68k_div_by_zero();
    } else if (a == -32768 && b == -1) {
        CPU.n = CPU.v = 1;
    } else {
        CPU.d[3] = ((uint32_t)(a % b) << 16) | (uint16_t)(a / b);
        flags_logic16(CPU.d[3]);
    }
}

static uint32_t operation_step(uint32_t pc, uint32_t ctx) {
    uint16_t lhs = CPU.d[3], rhs = CPU.d[4];
    switch (pc) {
    case 0x1721e:  /* unary selector */
        CPU.a[0] = ctx + TOP;
        word(3, m68k_read16(pop_slot(ctx)));
        move_word(0, CPU.d[1]);
        return resume(72, CPU.z ? 0x17244 : 0x17232);
    case 0x17232:
        word(0, sub16(CPU.d[0], 1));
        return resume(18, CPU.z ? 0x17250 : 0x17236);
    case 0x17236:
        word(0, sub16(CPU.d[0], 1));
        return resume(18, CPU.z ? 0x17254 : 0x1723a);
    case 0x1723a: case 0x172de:
        return stop(ctx);
    case 0x17244:  /* logical not */
        CPU.d[0] = 0;
        flags_logic16(lhs);
        return resume(22, CPU.z ? 0x1724a : 0x1724c);
    case 0x1724a:
        result(1);
        return resume(8, 0x1724c);
    case 0x1724c:
        move_word(3, CPU.d[0]);
        return resume(14, 0x17256);
    case 0x17250:
        word(3, sub16(0, lhs));
        return resume(14, 0x17256);
    case 0x17254:
        move_word(3, ~lhs);
        return resume(4, 0x17256);
    case 0x17256: case 0x17386:  /* push the expression result */
        CPU.a[1] = ctx;
        m68k_write16(push_slot(ctx), lhs);
        return success(122);
    case 0x17270: {  /* binary selector, right operand on top */
        CPU.a[1] = CPU.a[0] = ctx + TOP;
        word(4, m68k_read16(pop_slot(ctx)));
        word(3, m68k_read16(pop_slot(ctx)));
        uint16_t selector = CPU.d[1] & 31;
        word(0, add16(selector, selector));
        return dispatch(168, OPERATORS);
    }
    case 0x172e8:  /* logical and */
        CPU.d[0] = 0;
        flags_logic16(lhs);
        return resume(22, CPU.z ? 0x172f4 : 0x172ee);
    case 0x172ee:
        flags_logic16(rhs);
        return resume(14, CPU.z ? 0x172f4 : 0x172f2);
    case 0x172f2:
        result(1);
        return resume(8, 0x172f4);
    case 0x172fa:  /* logical or */
        CPU.d[0] = 1;
        flags_logic16(lhs);
        return resume(22, CPU.z ? 0x17300 : 0x17306);
    case 0x17300:
        flags_logic16(rhs);
        return resume(14, CPU.z ? 0x17304 : 0x17306);
    case 0x17304:
        result(0);
        return resume(8, 0x17306);
    /* Six signed comparisons share the same true/false tail layout.
     * A true comparison skips the two-byte instruction that clears D0. */
    case 0x1730c: case 0x1731a: case 0x17326:
    case 0x17332: case 0x1733e: case 0x1734a: {
        CPU.d[0] = 1;
        cmp16(lhs, rhs);
        bool yes;
        switch (pc) {
        case 0x1730c: yes = cond_eq(); break;
        case 0x1731a: yes = cond_ne(); break;
        case 0x17326: yes = cond_lt(); break;
        case 0x17332: yes = cond_le(); break;
        case 0x1733e: yes = cond_gt(); break;
        default:      yes = cond_ge(); break;
        }
        return resume(22, pc + (yes ? 8 : 6));
    }
    case 0x17312: case 0x17320: case 0x1732c:
    case 0x17338: case 0x17344: case 0x17350:
        result(0);
        return resume(8, pc + 2);
    case 0x172f4: case 0x17306: case 0x17314: case 0x17322:
    case 0x1732e: case 0x1733a: case 0x17346: case 0x17352:
        move_word(3, CPU.d[0]);
        return resume(14, 0x17386);
    case 0x17356:
        word(3, add16(lhs, rhs));
        return resume(14, 0x17386);
    case 0x1735a:
        word(3, sub16(lhs, rhs));
        return resume(14, 0x17386);
    case 0x1735e:
        CPU.d[3] = (int32_t)(int16_t)lhs * (int16_t)rhs;
        flags_logic32(CPU.d[3]);
        return resume(80, 0x17386);
    case 0x17362:
        divide();
        return resume(172, 0x17386);
    case 0x17368:
        word(3, asr16(lhs, rhs & 63));
        return resume(24, 0x17386);
    case 0x1736c:
        word(3, lsl16(lhs, rhs & 63));
        return resume(24, 0x17386);
    case 0x17370:
        move_word(3, lhs & rhs);
        return resume(14, 0x17386);
    case 0x17374:
        move_word(3, lhs | rhs);
        return resume(14, 0x17386);
    case 0x17378:
        divide();
        return resume(172, CPU.v ? 0x1737e : 0x17380);
    case 0x1737e:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x17380);
    case 0x17380:
        CPU.d[3] = (CPU.d[3] >> 16) | (CPU.d[3] << 16);
        flags_logic32(CPU.d[3]);
        return resume(14, 0x17386);
    case 0x17384:
        move_word(3, lhs ^ rhs);
        return resume(4, 0x17386);
    default: abort();
    }
}

/* Called only after the dispatcher validates the block entry. */
uint32_t script_vm_step(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t ctx = CPU.a[2];
    if (pc < 0x16ef0) return context_step(pc);
    if (pc < 0x16f84) return fetch_step(pc, ctx);
    if (pc < 0x171cc) return stack_step(pc, ctx);
    if (pc >= 0x1721e && pc < 0x173a0) return operation_step(pc, ctx);
    return control_step(pc, ctx);
}
