/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Linux workqueue names over UDX. Not a .ko loader (G-AC-1).
 * Dual DoD A/B OPEN.
 */
#pragma once

#include <udx/work.h>

#define work_struct     udx_work
#define work_func_t     udx_work_fn_t
#define schedule_work   udx_schedule_work
#define cancel_work     udx_cancel_work
#define cancel_work_sync udx_cancel_work
#define INIT_WORK(pWork, pfnFn)  udx_init_work((pWork), (pfnFn))
