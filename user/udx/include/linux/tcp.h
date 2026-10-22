/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
#include <linux/skbuff.h>
#include <linux/types.h>
struct tcphdr {
    __be16 source;
    __be16 dest;
    __be32 seq;
    __be32 ack_seq;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    u8 res1:4, doff:4;
#else
    u8 doff:4, res1:4;
#endif
    u8 flags;
    __be16 window;
    __be16 check;
    __be16 urg_ptr;
};
static inline unsigned int tcp_hdrlen(const struct sk_buff *skb)
{
    const struct tcphdr *th;

    th = (const struct tcphdr *)skb_transport_header(skb);
    return (th != NULL) ? (unsigned int)th->doff * 4u : 0;
}
static inline void tcp_v6_gso_csum_prep(struct sk_buff *skb) { (void)skb; }
