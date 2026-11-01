/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Embed build/user/less.elf as /bin/less and /bin/more (one OpenBSD less).
 * Rebuild: make less && make
 */
.section .rodata
.global gj_less_elf_blob
.global gj_less_elf_blob_end
.align 16
gj_less_elf_blob:
    .incbin "build/user/less.elf"
gj_less_elf_blob_end:

.section .note.GNU-stack,"",@progbits
