/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * One syscall window and one run window per thread slot. Each is
 * pmm_total_frames() bytes, growing down. The first page is never mapped.
 */
#include <gj/config.h>
#include <gj/elf_load.h>
#include <gj/klog.h>
#include <gj/pmm.h>
#include <gj/stack_res.h>
#include <gj/thread.h>
#include <gj/vmm.h>
#include <string.h>

#define STACK_RES_BASE   0xffff820000000000ull
#define STACK_RES_PREF   8u
#define STACK_RES_MIN    (256ull << 20)

extern char __kernel_start[];
extern char __kernel_end[];

struct stack_win {
    u64 u64Base;
    u64 u64Top;
    u64 u64RunBase;
    u64 u64RunTop;
};

static struct stack_win g_aWin[GJ_MAX_THREADS];
static u64 g_u64Span;
static int g_fInit;

static u64
stack_span(void)
{
    u64 cb;

    cb = pmm_total_frames() << GJ_PAGE_SHIFT;
    if (cb < STACK_RES_MIN) {
        cb = STACK_RES_MIN;
    }
    cb &= ~((u64)GJ_PAGE_SIZE - 1ull);
    return cb;
}

static int
stack_map_page(u64 page, u32 prot)
{
    gj_paddr_t pa;
    void *pK;

    if ((page & (GJ_PAGE_SIZE - 1u)) != 0u) {
        return 0;
    }
    if (vmm_virt_to_phys((gj_vaddr_t)page) != 0) {
        return 1;
    }
    pa = pmm_alloc();
    if (pa == 0) {
        return 0;
    }
    pK = (void *)(gj_vaddr_t)hhdm_to_virt(pa);
    if (pK != NULL) {
        memset(pK, 0, GJ_PAGE_SIZE);
    }
    if (vmm_map_page((gj_vaddr_t)page, pa, prot) != GJ_OK) {
        pmm_free(pa);
        return 0;
    }
    vmm_tlb_flush_page((gj_vaddr_t)page);
    return 1;
}

static void
stack_prefault(u64 top)
{
    u32 i;

    for (i = 1; i <= STACK_RES_PREF; i++) {
        u64 page = top - (u64)i * (u64)GJ_PAGE_SIZE;

        if (stack_map_page(page, GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE) == 0) {
            break;
        }
    }
}

void
stack_res_init(void)
{
    if (g_fInit != 0) {
        return;
    }
    g_u64Span = stack_span();
    g_fInit = 1;
}

static struct stack_win *
stack_slot(u32 idx)
{
    struct stack_win *p;
    u64 base;

    stack_res_init();
    if (idx >= GJ_MAX_THREADS || g_u64Span == 0) {
        return NULL;
    }
    p = &g_aWin[idx];
    if (p->u64Top != 0) {
        return p;
    }
    base = STACK_RES_BASE + (u64)idx * (g_u64Span << 1);
    p->u64Base = base;
    p->u64Top = base + g_u64Span;
    p->u64RunBase = p->u64Top;
    p->u64RunTop = p->u64RunBase + g_u64Span;
    stack_prefault(p->u64Top);
    stack_prefault(p->u64RunTop);
    return p;
}

u64
stack_res_kstack(u32 idx)
{
    struct stack_win *p;

    if (pmm_total_frames() == 0) {
        return 0;
    }
    p = stack_slot(idx);
    if (p == NULL) {
        return 0;
    }
    return p->u64Top & ~0xfull;
}

u64
stack_res_run(u32 idx)
{
    struct stack_win *p;

    if (pmm_total_frames() == 0) {
        return 0;
    }
    p = stack_slot(idx);
    if (p == NULL) {
        return 0;
    }
    return p->u64RunTop & ~0xfull;
}

static int
stack_in(u64 va, u64 base, u64 top)
{
    return (va >= base && va < top) ? 1 : 0;
}

int
stack_res_owns(u64 va)
{
    u32 i;

    for (i = 0; i < GJ_MAX_THREADS; i++) {
        if (g_aWin[i].u64Top == 0) {
            continue;
        }
        if (stack_in(va, g_aWin[i].u64Base, g_aWin[i].u64Top) != 0 ||
            stack_in(va, g_aWin[i].u64RunBase, g_aWin[i].u64RunTop) != 0) {
            return 1;
        }
    }
    return 0;
}

int
stack_res_is_guard(u64 va)
{
    u32 i;
    u64 page;

    page = va & ~((u64)GJ_PAGE_SIZE - 1ull);
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        if (g_aWin[i].u64Top == 0) {
            continue;
        }
        if (page == g_aWin[i].u64Base || page == g_aWin[i].u64RunBase) {
            return 1;
        }
    }
    return 0;
}

int
stack_res_grow(u64 va)
{
    u32 i;
    u64 page;

    page = va & ~((u64)GJ_PAGE_SIZE - 1ull);
    for (i = 0; i < GJ_MAX_THREADS; i++) {
        struct stack_win *p = &g_aWin[i];

        if (p->u64Top == 0) {
            continue;
        }
        if (page == p->u64Base || page == p->u64RunBase) {
            return 0;
        }
        if (stack_in(page, p->u64Base + GJ_PAGE_SIZE, p->u64Top) == 0 &&
            stack_in(page, p->u64RunBase + GJ_PAGE_SIZE, p->u64RunTop) == 0) {
            continue;
        }
        return stack_map_page(page, GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE);
    }
    return 0;
}

int
stack_res_kstack_ok(u64 top)
{
    u64 dest;
    u64 page;

    if (top < 128ull) {
        return 0;
    }
    dest = (top - 120ull) & ~0xfull;
    dest += 8ull;
    page = dest & ~((u64)GJ_PAGE_SIZE - 1ull);
    if (stack_res_owns(top) != 0 &&
        vmm_virt_to_phys((gj_vaddr_t)page) != 0 &&
        vmm_virt_to_phys((gj_vaddr_t)(dest + 104ull)) != 0) {
        return 1;
    }
    if (top >= (u64)(gj_vaddr_t)__kernel_start + 128ull &&
        top <= (u64)(gj_vaddr_t)__kernel_end &&
        vmm_virt_to_phys((gj_vaddr_t)page) != 0) {
        return 1;
    }
    return 0;
}

u64
stack_res_run_guard(u64 kstack_top)
{
    u32 i;

    for (i = 0; i < GJ_MAX_THREADS; i++) {
        if (g_aWin[i].u64Top != 0 && g_aWin[i].u64Top == (kstack_top & ~0xfull)) {
            return g_aWin[i].u64RunBase;
        }
    }
    return 0;
}

int
stack_user_grow(u64 va, u64 stack_top)
{
    u64 page;
    u64 guard;

    guard = GJ_LD_STACK_VA;
    if (stack_top <= guard + (u64)GJ_PAGE_SIZE) {
        return 0;
    }
    if (va < guard + (u64)GJ_PAGE_SIZE || va >= stack_top) {
        return 0;
    }
    page = va & ~((u64)GJ_PAGE_SIZE - 1ull);
    if (vmm_virt_to_phys((gj_vaddr_t)page) != 0) {
        return 0;
    }
    return stack_map_page(page,
                          GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE | GJ_VMM_PROT_USER);
}

static u64
stack_cr3(void)
{
    u64 u64Cr3;

    __asm__ volatile ("mov %%cr3, %0" : "=r"(u64Cr3));
    return u64Cr3;
}

static void
stack_set_cr3(u64 u64Cr3)
{
    __asm__ volatile ("mov %0, %%cr3" :: "r"(u64Cr3) : "memory");
}

static void
stack_alias(u64 top, u64 u64Cr3)
{
    u64 u64Saved;
    u32 i;

    if (u64Cr3 == 0 || top == 0) {
        return;
    }
    u64Saved = stack_cr3();
    for (i = 1; i <= STACK_RES_PREF; i++) {
        u64 page = top - (u64)i * (u64)GJ_PAGE_SIZE;
        gj_paddr_t pa;

        pa = vmm_virt_to_phys((gj_vaddr_t)page);
        if (pa == 0) {
            continue;
        }
        stack_set_cr3(u64Cr3);
        if (vmm_virt_to_phys((gj_vaddr_t)page) == 0) {
            (void)vmm_map_page((gj_vaddr_t)page, pa,
                               GJ_VMM_PROT_READ | GJ_VMM_PROT_WRITE);
            vmm_tlb_flush_page((gj_vaddr_t)page);
        }
        stack_set_cr3(u64Saved);
    }
}

void
stack_res_install(u32 idx, u64 cr3)
{
    struct stack_win *p;

    if (idx >= GJ_MAX_THREADS || cr3 == 0) {
        return;
    }
    p = &g_aWin[idx];
    if (p->u64Top == 0) {
        return;
    }
    stack_alias(p->u64Top, cr3);
    stack_alias(p->u64RunTop, cr3);
}

void
stack_res_prove_entry(void *pArg)
{
    volatile char *p;
    u64 guard;
    int i;

    (void)pArg;
    p = (volatile char *)__builtin_frame_address(0);
    for (i = 1; i <= 10; i++) {
        p[-(i * (int)GJ_PAGE_SIZE)] = 0x5a;
    }
    kprintf("stack: bump pages=10\n");
    if (thread_current() == NULL) {
        return;
    }
    guard = stack_res_run_guard(thread_current()->u64KstackTop);
    kprintf("stack: top=0x%lx guard=0x%lx\n",
            (unsigned long)thread_current()->u64KstackTop,
            (unsigned long)guard);
    if (guard != 0) {
        *(volatile char *)(gj_vaddr_t)guard = 0;
    }
    kprintf("stack: guard missed\n");
}

void
stack_res_exited(void)
{
    kprintf("stack: exited\n");
    thread_ready_bsp();
    for (;;) {
        schedule();
    }
}
