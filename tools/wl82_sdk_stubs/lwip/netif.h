#ifndef WL82_STUB_LWIP_NETIF_H
#define WL82_STUB_LWIP_NETIF_H

#include <stdint.h>

typedef struct { uint32_t addr; } ip4_addr_t;
struct netif { ip4_addr_t ip_addr; };

extern struct netif *netif_default;
static inline const ip4_addr_t *netif_ip4_addr(const struct netif *n) { return &n->ip_addr; }
const char *ip4addr_ntoa(const ip4_addr_t *addr);

#endif
