/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/types.h>

#define FIELD_PREP(_mask, _val) \
    ((((unsigned long)(_val)) << __builtin_ctzl((unsigned long)(_mask))) & \
     (unsigned long)(_mask))
#define FIELD_GET(_mask, _reg) \
    (((unsigned long)(_reg) & (unsigned long)(_mask)) >> \
     __builtin_ctzl((unsigned long)(_mask)))
