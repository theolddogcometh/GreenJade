/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
/* LED class is not a product path. Names exist so r8169_leds.c can compile. */
#include <linux/device.h>
#include <linux/types.h>

#define LED_RETAIN_AT_SHUTDOWN 1

struct led_classdev {
    const char *name;
    const char *default_trigger;
    const char *hw_control_trigger;
    unsigned int brightness;
    unsigned int max_brightness;
    int flags;
    void (*brightness_set)(struct led_classdev *led, unsigned int value);
    int (*brightness_set_blocking)(struct led_classdev *led, unsigned int value);
    int (*hw_control_get)(struct led_classdev *led, unsigned long *flags);
    int (*hw_control_set)(struct led_classdev *led, unsigned long flags);
    int (*hw_control_is_supported)(struct led_classdev *led, unsigned long flags);
    struct device *(*hw_control_get_device)(struct led_classdev *led);
    struct device *dev;
    void *trigger_data;
};

#define TRIGGER_NETDEV_LINK     0
#define TRIGGER_NETDEV_LINK_10  1
#define TRIGGER_NETDEV_LINK_100 2
#define TRIGGER_NETDEV_LINK_1000 3
#define TRIGGER_NETDEV_RX       4
#define TRIGGER_NETDEV_TX       5

static inline int led_classdev_register(struct device *parent, struct led_classdev *led)
{
    (void)parent;
    (void)led;
    return 0;
}
static inline void led_classdev_unregister(struct led_classdev *led) { (void)led; }
static inline int devm_led_classdev_register(struct device *parent, struct led_classdev *led)
{
    return led_classdev_register(parent, led);
}
