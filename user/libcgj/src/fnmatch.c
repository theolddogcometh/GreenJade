/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Soft fnmatch: *, ?, [...], escape, PATHNAME / PERIOD / NOESCAPE / CASEFOLD.
 * Iterative last-star + step cap so a match cannot hang. Clean-room C.
 */
#include <fnmatch.h>
#include <stddef.h>

#define GJ_FNMATCH_STEP_MAX 65536u

static int
eqc(int nA, int nB, int fFold)
{
    if (fFold) {
        if (nA >= 'A' && nA <= 'Z') {
            nA = nA - 'A' + 'a';
        }
        if (nB >= 'A' && nB <= 'Z') {
            nB = nB - 'A' + 'a';
        }
    }
    return nA == nB;
}

static int
lead_dot(const char *szS, const char *szBase, int fPath)
{
    if (*szS != '.') {
        return 0;
    }
    if (szS == szBase) {
        return 1;
    }
    return (fPath && szS > szBase && szS[-1] == '/') ? 1 : 0;
}

/* Match one character against a [...] class; advances *pp past ']'. */
static int
match_bracket(const char **pp, int nCh, int fFold)
{
    const char *p = *pp;
    unsigned uCls = 0;
    int fNeg = 0;
    int fMatched = 0;
    int nPrev = -1;
    int fHavePrev = 0;

    if (*p == '!' || *p == '^') {
        fNeg = 1;
        p++;
    }
    /* Empty or missing ']' → no match (soft fail closed). */
    if (*p == '\0') {
        *pp = p;
        return 0;
    }
    /* Leading ']' is literal. Cap class walk so a huge [...] cannot hang. */
    do {
        uCls++;
        if (uCls > 4096u) {
            break;
        }
        if (*p == ']' && fHavePrev) {
            p++;
            break;
        }
        if (*p == '\0') {
            break;
        }
        if (*p == '-' && fHavePrev && p[1] != '\0' && p[1] != ']') {
            int nLo = nPrev;
            int nHi = (unsigned char)p[1];

            p += 2;
            if (fFold) {
                if (nLo >= 'A' && nLo <= 'Z') {
                    nLo = nLo - 'A' + 'a';
                }
                if (nHi >= 'A' && nHi <= 'Z') {
                    nHi = nHi - 'A' + 'a';
                }
                if (nCh >= 'A' && nCh <= 'Z') {
                    nCh = nCh - 'A' + 'a';
                }
            }
            if (nLo > nHi) {
                int nT = nLo;

                nLo = nHi;
                nHi = nT;
            }
            if (nCh >= nLo && nCh <= nHi) {
                fMatched = 1;
            }
            fHavePrev = 0;
            nPrev = -1;
            continue;
        }
        if (eqc((unsigned char)*p, nCh, fFold)) {
            fMatched = 1;
        }
        nPrev = (unsigned char)*p;
        fHavePrev = 1;
        p++;
    } while (*p != '\0');

    /* Consume trailing ']' if still present after loop edge cases. */
    if (*p == ']') {
        p++;
    }
    *pp = p;
    return fNeg ? !fMatched : fMatched;
}

int
fnmatch(const char *szPattern, const char *szString, int nFlags)
{
    const char *p;
    const char *s;
    const char *szBase;
    const char *pStar = NULL;
    const char *sStar = NULL;
    unsigned uSteps = 0;
    int fFold;
    int fPath;
    int fNoEsc;
    int fPeriod;

    if (szPattern == NULL || szString == NULL) {
        return FNM_NOMATCH;
    }
    fFold = (nFlags & FNM_CASEFOLD) != 0;
    fPath = (nFlags & FNM_PATHNAME) != 0;
    fNoEsc = (nFlags & FNM_NOESCAPE) != 0;
    fPeriod = (nFlags & FNM_PERIOD) != 0;
    p = szPattern;
    s = szString;
    szBase = szString;

    for (;;) {
        if (uSteps >= GJ_FNMATCH_STEP_MAX) {
            return FNM_NOMATCH;
        }
        uSteps++;

        if (*p == '*') {
            if (!(fPeriod && lead_dot(s, szBase, fPath))) {
                while (*p == '*') {
                    p++;
                }
                if (*p == '\0') {
                    while (*s != '\0') {
                        if (uSteps >= GJ_FNMATCH_STEP_MAX) {
                            return FNM_NOMATCH;
                        }
                        uSteps++;
                        if (fPath && *s == '/') {
                            return FNM_NOMATCH;
                        }
                        if (fPeriod && lead_dot(s, szBase, fPath)) {
                            return FNM_NOMATCH;
                        }
                        s++;
                    }
                    return 0;
                }
                pStar = p;
                sStar = s;
                continue;
            }
        } else if (*p == '\0') {
            if (*s == '\0') {
                return 0;
            }
        } else if (*s != '\0' && *p == '\\' && !fNoEsc) {
            p++;
            if (*p == '\0') {
                return FNM_NOMATCH;
            }
            if (eqc((unsigned char)*p, (unsigned char)*s, fFold)) {
                p++;
                s++;
                continue;
            }
        } else if (*s != '\0' && *p == '?') {
            if (!(fPath && *s == '/') &&
                !(fPeriod && lead_dot(s, szBase, fPath))) {
                p++;
                s++;
                continue;
            }
        } else if (*s != '\0' && *p == '[') {
            if (!(fPath && *s == '/') &&
                !(fPeriod && lead_dot(s, szBase, fPath))) {
                const char *pCls = p + 1;

                if (match_bracket(&pCls, (unsigned char)*s, fFold)) {
                    p = pCls;
                    s++;
                    continue;
                }
            }
        } else if (*s != '\0' &&
                   eqc((unsigned char)*p, (unsigned char)*s, fFold)) {
            p++;
            s++;
            continue;
        }

        if (pStar == NULL || *sStar == '\0') {
            return FNM_NOMATCH;
        }
        if (fPath && *sStar == '/') {
            return FNM_NOMATCH;
        }
        if (fPeriod && lead_dot(sStar, szBase, fPath)) {
            return FNM_NOMATCH;
        }
        sStar++;
        s = sStar;
        p = pStar;
    }
}
