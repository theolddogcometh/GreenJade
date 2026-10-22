/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Linux/libcgj struct stat has no OpenBSD st_flags. Map for -o compile only;
 * fflagstostr in glue.c returns empty so listings print "-".
 */
#pragma once
#include_next <sys/stat.h>
#ifndef st_flags
#define st_flags st_nlink
#endif
