/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Upstream less help bytes (Less License text stays in third_party).
 * vfs_ram seeds these as /usr/share/misc/less.help and more.help.
 */
.section .rodata
.global gj_less_help
.global gj_more_help
.align 16
gj_less_help:
    .incbin "third_party/bsd/openbsd-less/less.hlp"
    .byte 0
gj_more_help:
    .incbin "third_party/bsd/openbsd-less/more.hlp"
    .byte 0
.global gj_less_license
gj_less_license:
    .incbin "third_party/bsd/openbsd-less/LICENSE"
    .byte 0

.section .note.GNU-stack,"",@progbits
