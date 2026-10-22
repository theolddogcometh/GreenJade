/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Compile-time Linux IRQ names over UDX (threaded only). Not a .ko loader.
 * Dual DoD A/B OPEN.
 */
#pragma once

#include <udx/irq.h>

typedef int irqreturn_t;
typedef udx_irq_handler_t irq_handler_t;

#define IRQF_SHARED     UDX_IRQF_SHARED
#define IRQF_NO_THREAD  0x00010000u
#define IRQ_NONE        UDX_IRQ_NONE
#define IRQ_HANDLED     UDX_IRQ_HANDLED

/* udx_request_irq is threaded only — no hard-IRQ primary half. */
#define request_irq     udx_request_irq
#define free_irq        udx_free_irq
#define disable_irq     udx_disable_irq
#define enable_irq      udx_enable_irq
