/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Embed build/user/ls.elf as product /bin/ls (OpenBSD ls + libcgj).
 * Rebuild: make ls && make
 */
.section .rodata
.global gj_ls_elf_blob
.global gj_ls_elf_blob_end
.align 16
gj_ls_elf_blob:
    .incbin "build/user/ls.elf"
gj_ls_elf_blob_end:

.section .note.GNU-stack,"",@progbits
