/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Fail-closed dlfcn. DUT OpenSSH 10.5 + OpenSSL 3.5 is -nostdlib -static
 * (no-dso / DSO_NONE; ENABLE_PKCS11 and ENABLE_SK off) — real .so load is
 * not required. Never open or map a path from vfs.
 */
#include <dlfcn.h>
#include <stddef.h>

/* Sticky error — dlerror() returns this pointer once then clears. */
static char g_aDlErr[160];
static int  g_fDlErrPending;

static void
dl_set_err(const char *szMsg)
{
	size_t i;

	if (szMsg == NULL) {
		szMsg = "dlfcn: unknown error";
	}
	for (i = 0; i + 1u < sizeof(g_aDlErr) && szMsg[i] != '\0'; i++) {
		g_aDlErr[i] = szMsg[i];
	}
	g_aDlErr[i] = '\0';
	g_fDlErrPending = 1;
}

void *
dlopen(const char *szFile, int nMode)
{
	(void)szFile;
	(void)nMode;
	dl_set_err("dlopen: not available");
	return NULL;
}

void *
dlsym(void *pHandle, const char *szSymbol)
{
	(void)pHandle;
	(void)szSymbol;
	dl_set_err("dlsym: not available");
	return NULL;
}

int
dlclose(void *pHandle)
{
	(void)pHandle;
	dl_set_err("dlclose: invalid handle");
	return -1;
}

char *
dlerror(void)
{
	if (!g_fDlErrPending) {
		return NULL;
	}
	g_fDlErrPending = 0;
	return g_aDlErr;
}

struct gj_dl_info {
	const char *dli_fname;
	void       *dli_fbase;
	const char *dli_sname;
	void       *dli_saddr;
};

int
dladdr(const void *pAddr, void *pInfo)
{
	struct gj_dl_info *pDi = (struct gj_dl_info *)pInfo;

	(void)pAddr;
	if (pDi != NULL) {
		pDi->dli_fname = NULL;
		pDi->dli_fbase = NULL;
		pDi->dli_sname = NULL;
		pDi->dli_saddr = NULL;
	}
	g_fDlErrPending = 0;
	return 0;
}

void *
dlvsym(void *pHandle, const char *szSymbol, const char *szVersion)
{
	(void)szVersion;
	return dlsym(pHandle, szSymbol);
}
