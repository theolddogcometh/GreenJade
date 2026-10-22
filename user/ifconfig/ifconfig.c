/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * ifconfig re0 [mtu N]
 * FreeBSD SIOCGIFMTU / SIOCSIFMTU on a 32-byte ifreq.
 * One Realtek, named re0. Dual DoD B OPEN.
 */
#include <gj/syscalls.h>

#define GJ_AF_INET     2
#define GJ_SOCK_DGRAM  2
#define GJ_SOCK_STREAM 1
/* _IOWR('i', 126, struct ifreq) and _IOW('i', 127, struct ifreq). */
#define GJ_SIOCGIFMTU  0xc020697eu
#define GJ_SIOCSIFMTU  0x8020697fu

struct gj_ifreq {
    char aName[16];
    int nMtu;
    unsigned char aPad[12];
};

static void
out(int nFd, const char *sz)
{
    long n;

    n = 0;
    while (sz[n] != '\0') {
        n++;
    }
    if (n > 0) {
        (void)linux_write(nFd, sz, (unsigned long)n);
    }
}

static int
eq(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int
num(const char *sz, int *pOut)
{
    int n;
    int f;

    n = 0;
    f = 0;
    while (*sz >= '0' && *sz <= '9') {
        n = n * 10 + (*sz - '0');
        sz++;
        f = 1;
    }
    if (f == 0 || *sz != '\0') {
        return -1;
    }
    *pOut = n;
    return 0;
}

static void
putu(int nFd, unsigned u)
{
    char a[16];
    int i;

    i = 0;
    if (u == 0u) {
        out(nFd, "0");
        return;
    }
    while (u > 0u && i < 16) {
        a[i] = (char)('0' + (u % 10u));
        u /= 10u;
        i++;
    }
    while (i > 0) {
        i--;
        (void)linux_write(nFd, &a[i], 1);
    }
}

static int
show(int nFd, struct gj_ifreq *pIf)
{
    long nRc;

    nRc = linux_ioctl(nFd, GJ_SIOCGIFMTU, (long)pIf);
    if (nRc < 0) {
        out(2, "ifconfig: SIOCGIFMTU failed\n");
        return 1;
    }
    out(1, "re0: mtu ");
    putu(1, (unsigned)pIf->nMtu);
    out(1, "\n");
    return 0;
}

int
main(int argc, char **argv)
{
    struct gj_ifreq stIf;
    long nFd;
    int nMtu;
    int i;

    if (argc < 2 || !eq(argv[1], "re0")) {
        out(2, "usage: ifconfig re0 [mtu N]\n");
        return 1;
    }
    nFd = linux_socket(GJ_AF_INET, GJ_SOCK_DGRAM, 0);
    if (nFd < 0) {
        nFd = linux_socket(GJ_AF_INET, GJ_SOCK_STREAM, 0);
    }
    if (nFd < 0) {
        out(2, "ifconfig: socket failed\n");
        return 1;
    }
    for (i = 0; i < 16; i++) {
        stIf.aName[i] = 0;
    }
    for (i = 0; i < 12; i++) {
        stIf.aPad[i] = 0;
    }
    stIf.aName[0] = 'r';
    stIf.aName[1] = 'e';
    stIf.aName[2] = '0';
    stIf.nMtu = 0;
    if (argc == 2) {
        return show((int)nFd, &stIf);
    }
    if (argc == 4 && eq(argv[2], "mtu") && num(argv[3], &nMtu) == 0) {
        stIf.nMtu = nMtu;
        if (linux_ioctl((int)nFd, GJ_SIOCSIFMTU, (long)&stIf) < 0) {
            out(2, "ifconfig: SIOCSIFMTU failed\n");
            return 1;
        }
        return show((int)nFd, &stIf);
    }
    out(2, "usage: ifconfig re0 [mtu N]\n");
    return 1;
}
