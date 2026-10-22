/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
struct device;
struct clk {
    int enabled;
};
/* No board clock. Optional get returns NULL, which is not IS_ERR. */
static inline struct clk *
devm_clk_get_optional_enabled(struct device *pDev, const char *szId)
{
    (void)pDev;
    (void)szId;
    return 0;
}
static inline void clk_disable_unprepare(struct clk *pClk) { (void)pClk; }
static inline int clk_prepare_enable(struct clk *pClk)
{
    (void)pClk;
    return 0;
}
