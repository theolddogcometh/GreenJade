/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * NIC slot ELF. This debug cut incbins the userspace r8169 host
 * (build/user/drivers/r8169_udx), not rtl8168_udx. Not a .ko.
 * Dual DoD B OPEN. G-AC-1.
 */
.section .rodata
.global gj_rtl8168_udx_elf_blob
.global gj_rtl8168_udx_elf_blob_end
.align 16
gj_rtl8168_udx_elf_blob:
    .incbin "build/user/drivers/r8169_udx"
gj_rtl8168_udx_elf_blob_end:

.section .note.GNU-stack,"",@progbits
