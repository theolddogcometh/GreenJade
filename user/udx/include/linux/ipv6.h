/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/types.h>
struct ipv6hdr {
    u8 priority;
    u8 flow_lbl[3];
    __be16 payload_len;
    u8 nexthdr;
    u8 hop_limit;
    u8 saddr[16];
    u8 daddr[16];
};
struct in6_addr { u8 s6_addr[16]; };
#include <linux/skbuff.h>
static inline struct ipv6hdr *ipv6_hdr(const struct sk_buff *skb)
{
    return (struct ipv6hdr *)(skb->data + skb_network_offset(skb));
}
