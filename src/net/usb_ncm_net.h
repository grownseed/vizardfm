/* SPDX-License-Identifier: MPL-2.0
 * VizardFM USB CDC-NCM Wired Ethernet Bridge (ARP + ICMP + DHCP + mDNS + mini_tcp HTTP/WS)
 *
 * Exposes the FM-1 over USB-C as a driverless CDC-NCM Ethernet adapter on 192.168.7.1/24
 * (leasing 192.168.7.2 to the attached PC/phone without overriding its default gateway),
 * serving the self-hosted BBS web UI, bidirectional WebSockets, and 60x60 shader stream
 * directly over the USB-C cable alongside USB-MIDI and UAC1 audio.
 */
#ifndef FM1_USB_NCM_NET_H
#define FM1_USB_NCM_NET_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "mini_tcp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define USB_NCM_LOCAL_IP    0xC0A80701u /* 192.168.7.1 (FM-1) */
#define USB_NCM_PEER_IP     0xC0A80702u /* 192.168.7.2 (USB host PC/phone) */
#define USB_NCM_SUBNET_MASK 0xFFFFFF00u /* 255.255.255.0 */
#define USB_NCM_ETH_MAX     1518u

typedef bool (*usb_ncm_eth_tx_fn)(void *ctx, const uint8_t *eth_frame, uint32_t eth_len);

typedef struct {
    bool              running;
    uint8_t           dev_mac[6];
    uint32_t          local_ip;
    uint32_t          peer_ip;
    uint16_t          ip_id;
    usb_ncm_eth_tx_fn tx_fn;
    void             *tx_ctx;
    mini_tcp_server_t tcp;

    /* Diagnostics */
    uint32_t          rx_frames;
    uint32_t          tx_frames;
    uint32_t          arp_replies;
    uint32_t          icmp_replies;
    uint32_t          dhcp_replies;
    uint32_t          mdns_replies;
} usb_ncm_net_t;

void usb_ncm_net_init(usb_ncm_net_t *ncm,
                      const uint8_t dev_mac[6],
                      uint16_t http_port,
                      const net_server_cb_t *cb,
                      usb_ncm_eth_tx_fn tx_fn,
                      void *tx_ctx);

void usb_ncm_net_stop(usb_ncm_net_t *ncm);
void usb_ncm_net_rx_eth(usb_ncm_net_t *ncm, const uint8_t *eth, uint32_t len, uint32_t now_ms);
void usb_ncm_net_poll(usb_ncm_net_t *ncm, uint32_t now_ms);
bool usb_ncm_net_broadcast_bin(usb_ncm_net_t *ncm, const uint8_t *data, uint16_t len, uint32_t now_ms);
bool usb_ncm_net_broadcast_ctrl(usb_ncm_net_t *ncm, const viz_ctrl_pkt_t *evt, uint32_t now_ms);
uint8_t usb_ncm_net_ws_client_count(const usb_ncm_net_t *ncm);
bool usb_ncm_net_is_streaming(const usb_ncm_net_t *ncm);

#ifdef __cplusplus
}
#endif

#endif /* FM1_USB_NCM_NET_H */
