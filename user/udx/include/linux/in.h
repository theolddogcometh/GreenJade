/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/types.h>
#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define IPPROTO_RAW 255
struct in_addr { u32 s_addr; };
