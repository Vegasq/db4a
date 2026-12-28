#ifndef DB4A_SCRIPT_H
#define DB4A_SCRIPT_H
#include <stdint.h>
#include "native.h"

/* Logical view of a big-endian descriptor in cartridge address space.
 * Addresses remain guest addresses. Never overlay a host struct on RAM. */
typedef struct {
    uint32_t text, data, order;
    uint16_t order_words, data_words;
    uint32_t callbacks;
    uint16_t flag;
} script_descriptor;

script_descriptor script_read_descriptor(uint32_t address);
uint32_t script_divide_by_five(void);
uint32_t script_vm_step(void);
native_fn script_lookup(uint32_t pc);

/* The dispatcher validates that pc is a known block before lookup. */
static inline int script_vm_block(uint32_t pc) {
    return pc >= 0x16e78 && pc <= 0x173e8;
}

#endif
