/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/types.h>
struct device;
struct firmware {
    const u8 *data;
    unsigned long size;
};

/* Reads the named file, or /lib/firmware/<name>, or
 * /linux-drivers/firmware/<name>. One image at a time. -ENOENT if absent. */
int udx_linux_request_firmware(const struct firmware **ppFw, const char *szName);
void udx_linux_release_firmware(const struct firmware *pFw);

static inline int request_firmware(const struct firmware **ppFw,
                                   const char *szName, struct device *pDev)
{
    (void)pDev;
    return udx_linux_request_firmware(ppFw, szName);
}
static inline void release_firmware(const struct firmware *pFw)
{
    udx_linux_release_firmware(pFw);
}
