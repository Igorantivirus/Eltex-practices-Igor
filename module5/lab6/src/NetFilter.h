#pragma once

#include <linux/ip.h>
#include <linux/netfilter.h>
#include <linux/netfilter_ipv4.h>
#include <linux/printk.h>
#include <linux/skbuff.h>
#include <net/net_namespace.h>

#include "Blacklist.h"

typedef struct
{
    struct nf_hook_ops ops;
    IpBlacklist       *blacklist;
    bool               isRegistered;
} NetFilterDriver;

inline static unsigned int nfOutgoingHook(void *priv, struct sk_buff *skb, const struct nf_hook_state *state)
{
    IpBlacklist  *blacklist = (IpBlacklist *)priv;
    struct iphdr *ip_header = NULL;

    if (!skb || !blacklist)
        return NF_ACCEPT;

    ip_header = ip_hdr(skb);
    if (!ip_header)
        return NF_ACCEPT;

    if (blContains(blacklist, ip_header->daddr))
    {
        pr_info_ratelimited("ipfilter: заблокирован исходящий пакет на %pI4\n", &ip_header->daddr);
        return NF_DROP;
    }

    return NF_ACCEPT;
}

inline static int nfDriverInit(NetFilterDriver *const self, IpBlacklist *const blacklist)
{
    int err = 0;

    if (!self || !blacklist)
        return -EINVAL;

    self->blacklist = blacklist;
    self->isRegistered = false;

    self->ops.hook = nfOutgoingHook;
    self->ops.priv = blacklist;
    self->ops.hooknum = NF_INET_LOCAL_OUT;
    self->ops.pf = PF_INET;
    self->ops.priority = NF_IP_PRI_FIRST;

    err = nf_register_net_hook(&init_net, &self->ops);
    if (err < 0)
        return err;

    self->isRegistered = true;
    return 0;
}

inline static void nfDriverFree(NetFilterDriver *const self)
{
    if (!self || !self->isRegistered)
        return;

    nf_unregister_net_hook(&init_net, &self->ops);
    self->isRegistered = false;
}
