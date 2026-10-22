/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
/* udx_linux_usleep waits on nanosleep (host libc or the Linux syscall). */
void udx_linux_usleep(unsigned long uSec);

static inline void udelay(unsigned long us)
{
    udx_linux_usleep(us);
}
static inline void mdelay(unsigned long ms)
{
    udx_linux_usleep(ms * 1000ul);
}
static inline void msleep(unsigned long ms)
{
    udx_linux_usleep(ms * 1000ul);
}
static inline void usleep_range(unsigned long min_us, unsigned long max_us)
{
    udx_linux_usleep(min_us + (max_us - min_us) / 2ul);
}
static inline void fsleep(unsigned long us)
{
    udx_linux_usleep(us);
}
