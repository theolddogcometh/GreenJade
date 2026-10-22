/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#pragma once
/*
 * Enough of sk_buff for an unmodified Ethernet driver to compile.
 * netif_rx copies the linear bytes into the UDX inject door and frees
 * the skb. This is not Linux GRO. Dual DoD B OPEN.
 */
#include <linux/mm.h>
#include <linux/types.h>

struct net_device;

#define MAX_SKB_FRAGS 17
#define CHECKSUM_NONE 0
#define CHECKSUM_UNNECESSARY 1
#define CHECKSUM_COMPLETE 2
#define CHECKSUM_PARTIAL 3
#define PACKET_HOST 0
#define PACKET_BROADCAST 1
#define PACKET_MULTICAST 2
#define PACKET_OTHERHOST 3
#define SKB_GSO_TCPV4 1u
#define SKB_GSO_TCPV6 2u

typedef struct skb_frag {
    struct page *p;
    unsigned int page_offset;
    unsigned int size;
} skb_frag_t;

struct skb_shared_info {
    unsigned short nr_frags;
    unsigned short gso_size;
    unsigned int gso_type;
    skb_frag_t frags[MAX_SKB_FRAGS];
};

struct sk_buff {
    unsigned char *head;
    unsigned char *data;
    unsigned char *tail;
    unsigned char *end;
    unsigned int len;
    unsigned int data_len;
    u8 ip_summed;
    __be16 protocol;
    u8 pkt_type;
    __be16 vlan_proto;
    u16 vlan_tci;
    struct net_device *dev;
    unsigned char *network_header;
    unsigned char *transport_header;
    struct skb_shared_info shinfo;
    unsigned char buf[1];
};

#define skb_shinfo(skb) (&(skb)->shinfo)

static inline unsigned int skb_headlen(const struct sk_buff *skb)
{
    if (skb == NULL || skb->len < skb->data_len) {
        return 0;
    }
    return skb->len - skb->data_len;
}
static inline unsigned int skb_frag_size(const skb_frag_t *frag)
{
    return (frag != NULL) ? frag->size : 0;
}
static inline void *skb_frag_address(const skb_frag_t *frag)
{
    if (frag == NULL || frag->p == NULL || frag->p->addr == NULL) {
        return NULL;
    }
    return (unsigned char *)frag->p->addr + frag->page_offset;
}
/* head outside buf[1] is one order-0 DMA page. buf[1] is not a second free. */
static inline void udx_skb_free(struct sk_buff *skb)
{
    unsigned char *head;

    if (skb == NULL) {
        return;
    }
    head = skb->head;
    if (head != NULL && head != skb->buf) {
        skb->head = NULL;
        skb->data = NULL;
        skb->tail = NULL;
        skb->end = NULL;
        udx_dma_user_pages_free(head, 0);
    }
    free(skb);
}
static inline void dev_kfree_skb_any(struct sk_buff *skb) { udx_skb_free(skb); }
static inline void kfree_skb(struct sk_buff *skb) { udx_skb_free(skb); }
static inline void consume_skb(struct sk_buff *skb) { udx_skb_free(skb); }
static inline void napi_consume_skb(struct sk_buff *skb, int budget)
{
    (void)budget;
    udx_skb_free(skb);
}
static inline void skb_checksum_none_assert(struct sk_buff *skb)
{
    (void)skb;
}
static inline int skb_cow_head(struct sk_buff *skb, unsigned int headroom)
{
    (void)skb;
    (void)headroom;
    return 0;
}
static inline unsigned char *skb_put(struct sk_buff *skb, unsigned int len)
{
    unsigned char *old;

    if (skb == NULL || skb->tail == NULL || skb->end == NULL || skb->tail > skb->end) {
        return NULL;
    }
    if ((size_t)len > (size_t)(skb->end - skb->tail)) {
        return NULL;
    }
    old = skb->tail;
    skb->tail += len;
    skb->len += len;
    return old;
}
static inline int __skb_put_padto(struct sk_buff *skb, unsigned int len, bool free_on_err)
{
    if (skb == NULL) {
        return -EINVAL;
    }
    if (skb->len < len) {
        if (skb->data == NULL || skb->end == NULL || skb->data > skb->end ||
            (size_t)(skb->end - skb->data) < (size_t)len) {
            if (free_on_err) {
                udx_skb_free(skb);
            }
            return -EINVAL;
        }
        memset(skb->data + skb->len, 0, len - skb->len);
        skb->tail = skb->data + len;
        skb->len = len;
    }
    return 0;
}
static inline void __vlan_hwaccel_put_tag(struct sk_buff *skb, __be16 proto, u16 tci)
{
    if (skb == NULL) {
        return;
    }
    skb->vlan_proto = proto;
    skb->vlan_tci = tci;
}
static inline __be16 vlan_get_protocol(const struct sk_buff *skb)
{
    return (skb != NULL) ? skb->protocol : 0;
}

struct napi_struct;

static inline struct sk_buff *napi_alloc_skb(struct napi_struct *napi, unsigned int len)
{
    struct sk_buff *skb;
    unsigned char *head;

    (void)napi;
    if (len > PAGE_SIZE) {
        return NULL;
    }
    skb = (struct sk_buff *)calloc(1, sizeof(*skb));
    if (skb == NULL) {
        return NULL;
    }
    head = (unsigned char *)udx_dma_user_pages_alloc(0);
    if (head == NULL) {
        free(skb);
        return NULL;
    }
    skb->head = head;
    skb->data = head;
    skb->tail = head;
    skb->end = head + PAGE_SIZE;
    return skb;
}
static inline int skb_network_offset(const struct sk_buff *skb)
{
    if (skb == NULL || skb->data == NULL || skb->network_header == NULL) {
        return ETH_HLEN;
    }
    return (int)(skb->network_header - skb->data);
}
static inline unsigned char *skb_tail_pointer(const struct sk_buff *skb)
{
    return (skb != NULL) ? skb->tail : NULL;
}
static inline unsigned char *skb_transport_header(const struct sk_buff *skb)
{
    if (skb == NULL) {
        return NULL;
    }
    return (skb->transport_header != NULL) ? skb->transport_header : skb->data;
}
static inline int skb_transport_header_was_set(const struct sk_buff *skb)
{
    return skb != NULL && skb->transport_header != NULL;
}
static inline int skb_transport_offset(const struct sk_buff *skb)
{
    unsigned char *p;

    p = skb_transport_header(skb);
    if (skb == NULL || skb->data == NULL || p == NULL) {
        return 0;
    }
    return (int)(p - skb->data);
}
static inline void *skb_header_pointer(const struct sk_buff *skb, int offset,
                                      int len, void *buffer)
{
    (void)buffer;
    if (skb == NULL || skb->data == NULL || offset < 0) {
        return NULL;
    }
    if ((unsigned)offset + (unsigned)len > skb->len) {
        return NULL;
    }
    return skb->data + offset;
}
static inline int skb_vlan_tag_present(const struct sk_buff *skb)
{
    return skb != NULL && skb->vlan_tci != 0;
}
static inline u16 skb_vlan_tag_get(const struct sk_buff *skb)
{
    return (skb != NULL) ? skb->vlan_tci : 0;
}
static inline int skb_is_gso(const struct sk_buff *skb)
{
    return skb != NULL && skb_shinfo(skb)->gso_size != 0;
}
static inline void skb_tx_timestamp(struct sk_buff *skb) { (void)skb; }
static inline void skb_copy_to_linear_data(struct sk_buff *skb, const void *from, unsigned int len)
{
    if (skb != NULL && skb->data != NULL && from != NULL) {
        memcpy(skb->data, from, len);
    }
}
static inline void dev_consume_skb_any(struct sk_buff *skb) { udx_skb_free(skb); }

struct udphdr {
    __be16 source;
    __be16 dest;
    __be16 len;
    __be16 check;
};
static inline struct udphdr *udp_hdr(const struct sk_buff *skb)
{
    return (struct udphdr *)skb_transport_header(skb);
}

static inline struct sk_buff *netdev_alloc_skb(struct net_device *dev, unsigned int len)
{
    struct sk_buff *skb;

    skb = napi_alloc_skb(NULL, len);
    if (skb != NULL) {
        skb->dev = dev;
    }
    return skb;
}
