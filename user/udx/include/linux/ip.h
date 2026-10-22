/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/etherdevice.h>
#include <linux/skbuff.h>
#include <linux/types.h>
struct iphdr {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    u8 ihl:4, version:4;
#else
    u8 version:4, ihl:4;
#endif
    u8 tos;
    __be16 tot_len;
    __be16 id;
    __be16 frag_off;
    u8 ttl;
    u8 protocol;
    __be16 check;
    __be32 saddr;
    __be32 daddr;
};
static inline struct iphdr *ip_hdr(const struct sk_buff *skb)
{
    return (struct iphdr *)(skb->data + skb_network_offset(skb));
}
static inline unsigned int ip_hdrlen(const struct sk_buff *skb)
{
    const struct iphdr *ip;

    ip = ip_hdr(skb);
    return (ip != NULL) ? (unsigned int)ip->ihl * 4u : 0;
}

