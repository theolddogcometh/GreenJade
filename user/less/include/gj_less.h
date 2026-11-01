/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Forced include for the OpenBSD less build. pledge is not in libcgj.
 */
#ifndef GJ_LESS_GLUE_H
#define GJ_LESS_GLUE_H

int pledge(const char *szPromises, const char *szExecPromises);

#endif
