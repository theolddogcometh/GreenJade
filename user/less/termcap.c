/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Dumb stand-in for the curses calls in OpenBSD less/screen.c.
 * setupterm always succeeds. Capabilities are xterm sequences so an
 * SSH client can move the cursor. tparm understands the % codes those
 * strings use (%i, %pN, %d).
 */
#include "term.h"

#include <stdio.h>

int lines = 24;
int columns = 80;
int auto_right_margin = 1;
int eat_newline_glitch = 0;
int memory_above = 0;
int memory_below = 0;
int magic_cookie_glitch = -1;
int hard_copy = 0;

char *keypad_xmit = "";
char *keypad_local = "";
char *enter_ca_mode = "\033[?1049h";
char *exit_ca_mode = "\033[?1049l";
char *clr_eol = "\033[K";
char *clr_eos = "\033[J";
char *clear_screen = "\033[H\033[2J";
char *cursor_address = "\033[%i%p1%d;%p2%dH";
char *enter_standout_mode = "\033[7m";
char *exit_standout_mode = "\033[27m";
char *enter_underline_mode = "\033[4m";
char *exit_underline_mode = "\033[24m";
char *enter_bold_mode = "\033[1m";
char *exit_attribute_mode = "\033[m";
char *enter_blink_mode = "\033[5m";
char *flash_screen = "";
char *cursor_home = "\033[H";
char *cursor_to_ll = "";
char *carriage_return = "\r";
char *insert_line = "\033[L";
char *scroll_reverse = "\033M";
char *key_up = "\033[A";
char *key_down = "\033[B";
char *key_right = "\033[C";
char *key_left = "\033[D";
char *key_home = "\033[H";
char *key_end = "\033[F";
char *key_ppage = "\033[5~";
char *key_npage = "\033[6~";
char *key_dc = "\033[3~";

int
setupterm(const char *szTerm, int nFd, int *pnErr)
{
    (void)szTerm;
    (void)nFd;
    if (pnErr != NULL) {
        *pnErr = 0;
    }
    return 0;
}

int
tputs(const char *szCap, int nAffcnt, int (*pfnPutc)(int))
{
    const char *p;

    (void)nAffcnt;
    if (szCap == NULL || pfnPutc == NULL) {
        return -1;
    }
    for (p = szCap; *p != '\0'; p++) {
        if (p[0] == '$' && p[1] == '<') {
            p += 2;
            while (*p != '\0' && *p != '>') {
                p++;
            }
            if (*p == '\0') {
                break;
            }
            continue;
        }
        if (pfnPutc((unsigned char)*p) < 0) {
            return -1;
        }
    }
    return 0;
}

char *
tparm(const char *szCap, long n1, long n2, long n3, long n4, long n5,
      long n6, long n7, long n8, long n9)
{
    static char szOut[128];
    long aParam[9];
    long aStack[16];
    const char *p;
    char *pDst;
    char *pEnd;
    int nSp;

    aParam[0] = n1;
    aParam[1] = n2;
    aParam[2] = n3;
    aParam[3] = n4;
    aParam[4] = n5;
    aParam[5] = n6;
    aParam[6] = n7;
    aParam[7] = n8;
    aParam[8] = n9;
    pDst = szOut;
    pEnd = szOut + (int)sizeof(szOut) - 1;
    nSp = 0;
    if (szCap == NULL) {
        szOut[0] = '\0';
        return szOut;
    }
    for (p = szCap; *p != '\0' && pDst < pEnd; p++) {
        long nVal;
        char aNum[32];
        int nWidth;
        int nLen;
        int i;

        if (*p != '%') {
            *pDst++ = *p;
            continue;
        }
        p++;
        if (*p == '\0') {
            break;
        }
        if (*p == '%') {
            *pDst++ = '%';
            continue;
        }
        if (*p == 'i') {
            aParam[0]++;
            aParam[1]++;
            continue;
        }
        if (*p == 'p' && p[1] >= '1' && p[1] <= '9') {
            if (nSp < (int)(sizeof(aStack) / sizeof(aStack[0]))) {
                aStack[nSp++] = aParam[p[1] - '1'];
            }
            p++;
            continue;
        }
        nWidth = 0;
        if ((*p == '2' || *p == '3') && p[1] == 'd') {
            nWidth = *p - '0';
            p++;
        }
        if (*p != 'd' && *p != 'c') {
            continue;
        }
        nVal = 0;
        if (nSp > 0) {
            nVal = aStack[--nSp];
        }
        if (*p == 'c') {
            *pDst++ = (char)nVal;
            continue;
        }
        if (nWidth == 2) {
            nLen = snprintf(aNum, sizeof(aNum), "%02ld", nVal);
        } else if (nWidth == 3) {
            nLen = snprintf(aNum, sizeof(aNum), "%03ld", nVal);
        } else {
            nLen = snprintf(aNum, sizeof(aNum), "%ld", nVal);
        }
        if (nLen < 0) {
            continue;
        }
        for (i = 0; i < nLen && pDst < pEnd; i++) {
            *pDst++ = aNum[i];
        }
    }
    *pDst = '\0';
    return szOut;
}
