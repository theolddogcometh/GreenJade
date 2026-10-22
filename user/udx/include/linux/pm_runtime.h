/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
struct device;
/* No runtime PM. The device stays active. These do not touch PCI power. */
static inline int pm_runtime_get_sync(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline int pm_runtime_put_sync(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline int pm_runtime_get_noresume(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline int pm_runtime_put_noidle(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline int pm_runtime_active(const struct device *dev)
{
    (void)dev;
    return 1;
}
static inline int pm_runtime_enabled(const struct device *dev)
{
    (void)dev;
    return 0;
}
static inline void pm_runtime_enable(struct device *dev) { (void)dev; }
static inline void pm_runtime_disable(struct device *dev) { (void)dev; }
static inline void pm_runtime_set_active(struct device *dev) { (void)dev; }
static inline void pm_runtime_set_suspended(struct device *dev) { (void)dev; }
static inline void pm_runtime_forbid(struct device *dev) { (void)dev; }
static inline void pm_runtime_allow(struct device *dev) { (void)dev; }
static inline int pm_runtime_resume(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline void pm_suspend_ignore_children(struct device *dev, int n)
{
    (void)dev;
    (void)n;
}
static inline int pm_runtime_resume_and_get(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline int pm_runtime_idle(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline int pm_request_resume(struct device *dev)
{
    (void)dev;
    return 0;
}
static inline void pm_schedule_suspend(struct device *dev, unsigned int ms)
{
    (void)dev;
    (void)ms;
}

struct dev_pm_ops {
    int (*suspend)(struct device *dev);
    int (*resume)(struct device *dev);
    int (*freeze)(struct device *dev);
    int (*thaw)(struct device *dev);
    int (*poweroff)(struct device *dev);
    int (*restore)(struct device *dev);
    int (*runtime_suspend)(struct device *dev);
    int (*runtime_resume)(struct device *dev);
    int (*runtime_idle)(struct device *dev);
};

#define SYSTEM_SLEEP_PM_OPS(suspend_fn, resume_fn) \
    .suspend = (suspend_fn), .resume = (resume_fn), \
    .freeze = (suspend_fn), .thaw = (resume_fn), \
    .poweroff = (suspend_fn), .restore = (resume_fn),

#define RUNTIME_PM_OPS(suspend_fn, resume_fn, idle_fn) \
    .runtime_suspend = (suspend_fn), \
    .runtime_resume = (resume_fn), \
    .runtime_idle = (idle_fn)

struct device;
static inline void device_set_wakeup_enable(struct device *dev, int enable)
{
    (void)dev;
    (void)enable;
}
static inline int device_may_wakeup(const struct device *dev)
{
    (void)dev;
    return 0;
}
