#ifndef DB4A_UNIT_H
#define DB4A_UNIT_H

#include "native.h"

/* As with the script VM, the dispatcher validates the block PC first. */
native_fn unit_lookup(uint32_t pc);

#endif
