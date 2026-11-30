/*
 * VizardFM Bare-Metal M-VAVE FM-1 Wi-Fi Driver (SoftAP + STA + DHCP + DNS/mDNS + HTTP/WS)
 *
 * Built on felucca-bsp's bare-metal RF/MAC headers (fm1_ble.h, fm1_wifi.h) and
 * fm1-base's MPL-2.0 Wi-Fi protocol core (wifi_crypto, wifi_ap, wifi_ap_dhcp,
 * wifi_sta, wifi_ip) + VizardFM's minimal zero-copy TCP/HTTP/WebSocket server (mini_tcp.c).
 *
 * Zero OS, zero JieLi binary blobs, runs cooperatively in the main loop with
 * DMA buffers strictly pinned to .wifi_dma (< FM1_WIFI_DMA_TOP = 0x01C20000).
 */
#ifndef VIZARD_WIFI_FM1_H
#define VIZARD_WIFI_FM1_H

#include <string.h>
#include "../../net/mini_tcp.h"
#include "../../net/wifi_manager.h"

#define VIZ_WIFI_TX_MAX       1536u
#define VIZ_WIFI_RX_MAX       1536u
#define VIZ_WA_PLAIN          8u      /* Unkeyed WCID for beacons, management, EAPOL */
#define VIZ_WA_BEACON_MS      102u
#define VIZ_WA_BEACON_IDLE_MS 300u    /* Power-saving SoftAP beacon when 0 clients joined */
#define VIZ_WA_M1_DELAY_MS    20u
#define VIZ_WA_HS_RETRY_MS 1000u
#define VIZ_WA_HS_TRIES    4u
#define VIZ_WA_STRAY_MS    1000u
#define VIZ_WA_CH          6u
#define VIZ_WA_IP          0xC0A80401u /* 192.168.4.1 */

/* Wi-Fi frame DMA buffers pinned to .wifi_dma right at 0x01C08000 (< 0x01C20000) */
static uint32_t g_wifi_txb[(FM1_WIFI_TX_HDR + VIZ_WIFI_TX_MAX + 16u) / 4u]
    __attribute__((section(".wifi_dma"), aligned(4)));
static uint32_t g_wifi_rxb[(VIZ_WIFI_RX_MAX + 16u) / 4u]
    __attribute__((section(".wifi_dma"), aligned(4)));

typedef enum {
    VW_STA_NONE = 0,
    VW_STA_KEYGEN,
    VW_STA_SCAN,
    VW_STA_DEAUTH_WAIT,
    VW_STA_HANDSHAKE,
    VW_STA_KEY_WAIT,
    VW_STA_DHCP,
    VW_STA_CONNECTED,
    VW_STA_FAILED
} vw_sta_phase_t;

static struct {
    bool                 radio_up;
    bool                 mac_ready;
    uint8_t              mac[6];

    /* Requested / active mode */
    hal_wifi_state_t     state;
    bool                 ap_want;
    bool                 ap_up;
    bool                 sta_want;
    bool                 sta_up;
    int8_t               rssi;
    uint32_t             ip;

    /* Sliced PBKDF2 PMK job for SoftAP ("VizardFM" / "vizardfm") */
    bool                 ap_pmk_ready;
    bool                 ap_pmk_busy;
    struct wc_pmk_job    ap_pmk_job;
    uint8_t              ap_pmk[32];

    /* SoftAP state */
    struct wifi_ap       ap;
    struct wifi_ap       hs[WIFI_AP_CLIENTS];
    struct wifi_ap_dhcp  dhcp;
    uint8_t              keyed[WIFI_AP_CLIENTS];
    uint8_t              tries[WIFI_AP_CLIENTS];
    uint32_t             t_due[WIFI_AP_CLIENTS];
    uint32_t             t_beacon;
    uint32_t             t_stray;

    /* STA state (non-blocking background state machine) */
    struct wifi_sta      sta;
    vw_sta_phase_t       sta_phase;
    char                 sta_ssid[33];
    char                 sta_pass[65];
    uint8_t              sta_pmk[32];
    struct wc_pmk_job    sta_pmk_job;
    uint8_t              sta_bssid[6];
    uint8_t              sta_grp_cipher[4];
    uint8_t              sta_akm_mask;
    uint16_t             sta_rsn_cap;
    uint16_t             sta_m1_keyinfo;
    uint8_t              sta_m1_cnt;
    uint8_t              sta_m2_cnt;
    uint8_t              sta_m3_cnt;
    uint16_t             sta_hs_tx_fail;
    uint8_t              sta_ch;
    uint8_t              sta_scan_idx;
    uint8_t              sta_scan_pass;
    bool                 sta_probe2_sent;
    uint16_t             sta_probe_seq;
    uint32_t             sta_timeout_ms;
    uint32_t             sta_deadline;
    uint32_t             sta_t_step;
    uint32_t             sta_last_tx;
    uint16_t             sta_beacons_seen;
    bool                 sta_saw_ssid_open;
    bool                 sta_saw_ssid_wpa3_only;
    bool                 sta_sent_m2;
    uint16_t             sta_last_rej_code;

    /* IP + TCP/HTTP/WS server */
    struct wifi_ip       wip;
    mini_tcp_server_t    tcp;
    bool                 net_want;
    uint16_t             net_port;
    bool                 net_captive;
    net_server_cb_t      net_cb;

    /* Live diagnostic counters shown on GLO screen */
    uint32_t             dhcp_n;
    uint32_t             dns_n;
    uint32_t             data_rx_n;
    uint32_t             tx_err;
    uint32_t             mac_tx_fail;
    uint32_t             t_stat;
    uint32_t             slow_until_ms; /* Adaptive CCK2 -> CCK1 fallback window */
    bool                 slow_beacon;   /* true = 300 ms idle SoftAP beacon, false = 102 ms */
    char                 sta_err[28];   /* Live STA stage or failure reason for GLO / /api/status */
} g_vw;

static inline uint8_t *vw_frame(void) {
    return (uint8_t *)g_wifi_txb + FM1_WIFI_TX_HDR;
}

static int64_t vw_now_us(void) {
    return (int64_t)fm1_ms * 1000LL;
}

static void vw_rand(uint8_t *out, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) {
        uint32_t r = fm1_ble_rng32() ^ (fm1_ticks() * 2654435761u) ^ ((uint32_t)i << 8);
        out[i] = (uint8_t)(r ^ (r >> 16));
    }
}

static void vw_init_mac(void) {
    if (g_vw.mac_ready) return;
    uint8_t vm[10];
    int have_vm = g_flash_ok && (fl_read(0x0E9000u, vm, sizeof(vm)) == 0);
    if (!wifi_sta_get_mac(have_vm ? vm : NULL, g_vw.mac)) {
        /* Deterministic locally-administered MAC */
        g_vw.mac[0] = 0x02u; g_vw.mac[1] = 0x56u; g_vw.mac[2] = 0x49u;
        g_vw.mac[3] = 0x5Au; g_vw.mac[4] = 0x46u; g_vw.mac[5] = 0x4Du;
    }
    g_vw.mac_ready = true;
}

static bool vw_bring_radio_up(void) {
    if (g_vw.radio_up) return true;

    vw_init_mac();
    /* Bring up shared 2.4 GHz RF once (rfs_rf_up prevents double calibration);
     * keep BLE advertising off if user disabled BLE-MIDI. */
    vizard_ble_ensure_radio(g_vw.mac, g_ble_enabled);
    fm1_wdt_feed();
    fm1_wifi_up(fm1_wlc_hi, fm1_wlc_c, FM1_WLC_N);
    fm1_wifi_fallback_sdk();
    /* Re-enable wl30 MAC TX/RX (MAC_SYS_CTRL 0x1004 bits 2..3) after any prior vw_radio_gate_off()! */
    fm1_wifi_mac_wr(0x1004u, fm1_wifi_mac_rd(0x1004u) | 0x0Cu);
    for (uint32_t i = 0; i < 16u; i++) {
        if (fm1_wifi_rx(g_wifi_rxb, VIZ_WIFI_RX_MAX) <= 0) break;
    }
    fm1_wdt_feed();
    g_vw.radio_up = fm1_wifi_is_up() != 0;
    return g_vw.radio_up;
}

/* ---- MAC key-table helpers (RT3070 wl30) ---- */
static void vw_key_clear(uint32_t w) {
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ATTR(w), 0u);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w), 0u);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w) + 4u, 0u);
    fm1_wifi_key_wr(FM1_WIFI_PKEY(w), NULL);
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ADDR(w), 0u);
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ADDR(w) + 4u, 0u);
}

static void vw_key_install(uint32_t w, const uint8_t mac[6], const uint8_t tk[16]) {
    fm1_wifi_addr_wr(FM1_WIFI_WCID_ADDR(w), mac, 0u);
    fm1_wifi_key_wr(FM1_WIFI_PKEY(w), tk);
    fm1_wifi_mac_wr(FM1_WIFI_WCID_ATTR(w), (FM1_WIFI_CIPHER_CCMP << 1) | 1u);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w), 0x20000001u);
    fm1_wifi_mac_wr(FM1_WIFI_IVEIV(w) + 4u, 0u);
}

static void vw_group_install(void) {
    uint32_t id = g_vw.ap.gtk_id & 3u;
    fm1_wifi_key_wr(FM1_WIFI_SKEY(id), g_vw.ap.gtk);
    fm1_wifi_mac_wr(FM1_WIFI_SKEY_MODE, FM1_WIFI_CIPHER_CCMP << (id * 4u));
}

static int vw_ap_slot_of(const uint8_t mac[6]) {
    const struct wifi_ap_client *cl = wifi_ap_find_client(&g_vw.ap, mac);
    return cl ? (int)(cl - g_vw.ap.clients) : -1;
}

/* Transmit frame currently in g_wifi_txb (returns false on DMA timeout) */
static bool vw_tx_raw(uint32_t len, uint32_t wcid, uint32_t ack, uint32_t rate) {
    if (len == 0u || len > VIZ_WIFI_TX_MAX) return false;
    fm1_wifi_tx_prepare_rate(g_wifi_txb, len, wcid, ack, rate);
    if (fm1_wifi_tx(g_wifi_txb) != 0) {
        g_vw.tx_err++;
        return false;
    }
    return true;
}

static bool vw_send_frame(uint32_t len) {
    uint8_t *f = vw_frame();
    if (len == 0u || len > VIZ_WIFI_TX_MAX) return false;

    if (g_vw.ap_up) {
        if (!(f[0] == 0x08u && (f[1] & 0x40u))) {
            /* Plain: beacons, management, EAPOL */
            return vw_tx_raw(len, VIZ_WA_PLAIN, (f[4] & 1u) ? 0u : 1u, FM1_WIFI_RATE_CCK1);
        }
        if (f[4] & 1u) {
            /* Group/broadcast protected data: send unicast copy to each keyed client */
            bool ok = false;
            for (uint32_t i = 0; i < WIFI_AP_CLIENTS; i++) {
                if (!g_vw.keyed[i]) continue;
                memcpy(f + 4, g_vw.ap.clients[i].mac, 6u);
                if (vw_tx_raw(len, i + 1u, 1u, FM1_WIFI_RATE_CCK1)) ok = true;
            }
            return ok;
        }
        int s = vw_ap_slot_of(f + 4);
        if (s >= 0 && g_vw.keyed[s]) {
            /* Adaptive CCK 2 Mbps (RT3070 HW auto-falls back to CCK 1M on retry via LG_FBK_CFG1),
             * or CCK 1 Mbps during software fallback after air failures. */
            uint32_t rate = (g_vw.slow_until_ms && (int32_t)(fm1_ms - g_vw.slow_until_ms) < 0)
                                ? FM1_WIFI_RATE_CCK1
                                : FM1_WIFI_RATE_CCK2;
            return vw_tx_raw(len, (uint32_t)s + 1u, 1u, rate);
        }
        return false;
    }

    if (g_vw.sta_up || g_vw.sta_phase == VW_STA_DHCP) {
        bool prot = (f[0] == 0x08u && (f[1] & 0x40u));
        uint32_t wcid = prot ? 1u : VIZ_WA_PLAIN;
        uint32_t rate = (prot && !(g_vw.slow_until_ms && (int32_t)(fm1_ms - g_vw.slow_until_ms) < 0))
                            ? FM1_WIFI_RATE_CCK2
                            : FM1_WIFI_RATE_CCK1;
        return vw_tx_raw(len, wcid, 1u, rate);
    }
    return false;
}

/* ---- mini_tcp TX callback (wraps TCP segment into IPv4 + 802.11 and sends via DMA) ---- */
static bool vw_tcp_tx_cb(void *ctx, uint32_t dst_ip, const uint8_t dst_mac[6],
                         const uint8_t *tcp_seg, uint32_t tcp_len) {
    (void)ctx;
    uint32_t flen = wifi_ip_send_tcp(&g_vw.wip, dst_ip, dst_mac, tcp_seg, tcp_len, vw_frame());
    if (flen == 0u) return false;
    return vw_send_frame(flen);
}

/* ---- wifi_ip RX callbacks: TCP port 80, Captive Portal DNS (53), mDNS (5353), DHCP (67) ---- */
static void vw_on_tcp_rx(void *ctx, int64_t now_us, uint32_t src_ip, const uint8_t src_mac[6],
                         const uint8_t *tcp, uint32_t tcp_len) {
    (void)ctx; (void)now_us;
    if (g_vw.tcp.running) {
        mini_tcp_rx(&g_vw.tcp, src_ip, src_mac, tcp, tcp_len, fm1_ms);
    }
}

static void vw_on_udp_rx(void *ctx, int64_t now_us, uint32_t src_ip, uint16_t src_port,
                         uint32_t dst_ip, uint16_t dst_port, const uint8_t *p, uint32_t n) {
    (void)ctx; (void)now_us; (void)dst_ip;
    uint8_t ip4[4] = {
        (uint8_t)(g_vw.wip.ip >> 24), (uint8_t)(g_vw.wip.ip >> 16),
        (uint8_t)(g_vw.wip.ip >> 8),  (uint8_t)(g_vw.wip.ip)
    };
    if (dst_port == 53u && g_vw.ap_up && n >= 17u) {
        /* Captive Portal DNS: resolve any queried domain to 192.168.4.1 */
        uint8_t rep[256];
        size_t rlen = dns_build_captive_reply(p, n, ip4, rep, sizeof(rep));
        if (rlen > 0u) {
            g_vw.dns_n++;
            uint32_t flen = wifi_ip_send_udp(&g_vw.wip, 53u, src_ip, src_port, rep, (uint32_t)rlen, vw_frame());
            if (flen > 0u) vw_send_frame(flen);
        }
    } else if (dst_port == 5353u && n >= 12u && (p[2] & 0x80u) == 0u) {
        /* mDNS query for vizardfm.local -> answer with our IPv4 A record */
        uint8_t rep[128];
        size_t rlen = mdns_build_a_response(FM1_VIZ_MDNS_HOSTNAME, ip4, rep, sizeof(rep));
        if (rlen > 0u) {
            uint32_t flen = wifi_ip_send_udp(&g_vw.wip, 5353u, 0xE00000FBu, 5353u, rep, (uint32_t)rlen, vw_frame());
            if (flen > 0u) vw_send_frame(flen);
        }
    }
}

static uint32_t vw_ap_dhcp_srv(struct wifi_ip *wip, const uint8_t *src_mac,
                               const uint8_t *msg, uint32_t n, uint8_t *tx_buf) {
    (void)src_mac;
    uint8_t rep[WIFI_AP_DHCP_MSG_MAX];
    uint32_t rl = wifi_ap_dhcp_reply(&g_vw.dhcp, msg, n, rep);
    if (!rl) return 0u;
    g_vw.dhcp_n++;
    uint32_t yi = ((uint32_t)rep[16] << 24) | ((uint32_t)rep[17] << 16) |
                  ((uint32_t)rep[18] << 8)  | (uint32_t)rep[19];
    if (yi) {
        wifi_ip_arp_learn(wip, yi, rep + 28);
    }
    return wifi_ip_reply_udp(wip, rep + 28, 0xFFFFFFFFu,
                             WIFI_IP_DHCP_PORT_SERVER, WIFI_IP_DHCP_PORT_CLIENT,
                             rep, rl, tx_buf);
}

static void vw_attach_ip_services(void) {
    g_vw.wip.protect = 1u;
    g_vw.wip.udp_rx  = vw_on_udp_rx;
    g_vw.wip.tcp_rx  = vw_on_tcp_rx;
    g_vw.wip.ctx     = NULL;
    wifi_ip_bind(&g_vw.wip, 53u);
    wifi_ip_bind(&g_vw.wip, 5353u);
    if (g_vw.net_want) {
        mini_tcp_init(&g_vw.tcp, g_vw.net_port ? g_vw.net_port : 80u,
                      g_vw.wip.ip, g_vw.net_captive, &g_vw.net_cb, vw_tcp_tx_cb, NULL);
    }
}

/* ---- SoftAP lifecycle & 802.11 RX/handshake ---- */
static void vw_ap_client_drop(uint32_t i) {
    g_vw.keyed[i] = 0u;
    g_vw.t_due[i] = 0u;
    g_vw.tries[i] = 0u;
    vw_key_clear(i + 1u);
}

static void vw_ap_deauth(const uint8_t mac[6], uint16_t reason) {
    uint32_t len = wifi_ap_build_deauth(&g_vw.ap, mac, reason, vw_frame());
    vw_tx_raw(len, VIZ_WA_PLAIN, 1u, FM1_WIFI_RATE_CCK1);
}

static void vw_ap_send_eapol(uint32_t i, const uint8_t *eapol, uint32_t n) {
    uint32_t len = wifi_ap_encap_eapol(&g_vw.ap, g_vw.ap.clients[i].mac, eapol, n, vw_frame());
    vw_send_frame(len);
}

static void vw_ap_start_hs(uint32_t i, const uint8_t mac[6]) {
    if (g_vw.keyed[i]) vw_ap_client_drop(i);
    g_vw.hs[i] = g_vw.ap;
    wifi_ap_start_client(&g_vw.hs[i], mac);
    g_vw.tries[i] = 0u;
    g_vw.t_due[i] = fm1_ms + VIZ_WA_M1_DELAY_MS;
    if (!g_vw.t_due[i]) g_vw.t_due[i] = 1u;
}

static void vw_ap_hs_step(uint32_t i, uint32_t now) {
    if (!g_vw.t_due[i] || (int32_t)(now - g_vw.t_due[i]) < 0) return;
    if (g_vw.keyed[i] || g_vw.ap.clients[i].state != WIFI_AP_CL_ASSOC) {
        g_vw.t_due[i] = 0u;
        return;
    }
    if (++g_vw.tries[i] > VIZ_WA_HS_TRIES) {
        vw_ap_deauth(g_vw.ap.clients[i].mac, 15u);
        memset(&g_vw.ap.clients[i], 0, sizeof(g_vw.ap.clients[i]));
        vw_ap_client_drop(i);
        return;
    }
    uint8_t eb[WIFI_AP_FRAME_MAX];
    struct wifi_ap *h = &g_vw.hs[i];
    uint32_t elen = (h->state == WIFI_AP_STATE_WAIT_M4 || h->state == WIFI_AP_STATE_PTK)
                        ? wifi_ap_build_m3(h, eb)
                        : wifi_ap_build_m1(h, eb);
    vw_ap_send_eapol(i, eb, elen);
    g_vw.t_due[i] = now + VIZ_WA_HS_RETRY_MS;
}

static void vw_ap_on_eapol(uint32_t i, const uint8_t *pkt, uint32_t n) {
    uint8_t eb[WIFI_AP_FRAME_MAX];
    struct wifi_ap *h = &g_vw.hs[i];
    if (h->state == WIFI_AP_STATE_WAIT_M2) {
        if (wifi_ap_rx_m2(h, pkt, n) != 0) return;
        vw_ap_send_eapol(i, eb, wifi_ap_build_m3(h, eb));
        g_vw.tries[i] = 1u;
        g_vw.t_due[i] = fm1_ms + VIZ_WA_HS_RETRY_MS;
    } else if (h->state == WIFI_AP_STATE_WAIT_M4) {
        if (wifi_ap_rx_m4(h, pkt, n) != 0) return;
        vw_key_install(i + 1u, g_vw.ap.clients[i].mac, h->ptk.tk);
        g_vw.keyed[i] = 1u;
        g_vw.t_due[i] = 0u;
    }
}

static void vw_ap_rx(const uint8_t *f, uint32_t len, int8_t rssi, int64_t now_us) {
    /* 802.11 PS-Poll control frame (16 bytes): sleeping client woke up to fetch buffered frames */
    if (len >= 16u && (f[0] & 0xFCu) == 0xA4u && memcmp(f + 4, g_vw.ap.mac, 6u) == 0) {
        int s = vw_ap_slot_of(f + 10);
        if (s >= 0 && g_vw.keyed[s]) {
            mini_tcp_poke_mac(&g_vw.tcp, f + 10, fm1_ms);
        }
        return;
    }
    if (len < 24u) return;
    /* Management frames */
    if ((f[0] & 0x0Cu) == 0u) {
        uint8_t sub = f[0] & 0xFCu;
        if (sub == 0x80u || sub == 0x50u) return; /* Ignore neighbor beacons/probe resp */
        int s = vw_ap_slot_of(f + 10);
        if (s >= 0 && g_vw.keyed[s] && (sub == 0xB0u || sub == 0x00u)) {
            vw_ap_client_drop((uint32_t)s);
        }
        uint32_t tx_len = 0u;
        int r = wifi_ap_rx_mgmt(&g_vw.ap, f, len, (uint64_t)now_us, vw_frame(), &tx_len);
        if (sub == 0xA0u || sub == 0xC0u) {
            if (s >= 0) vw_ap_client_drop((uint32_t)s);
            return;
        }
        if (r != 1 || tx_len == 0u) return;
        uint8_t *txf = vw_frame();
        bool assoc_ok = (sub == 0x00u && txf[0] == 0x10u && txf[26] == 0u && txf[27] == 0u);
        vw_send_frame(tx_len);
        if (assoc_ok) {
            s = vw_ap_slot_of(f + 10);
            if (s >= 0) vw_ap_start_hs((uint32_t)s, f + 10);
        }
        return;
    }

    /* Data frames from associated station to AP */
    if ((f[0] & 0x0Cu) != 0x08u || (f[1] & 0x03u) != 0x01u ||
        memcmp(f + 4, g_vw.ap.mac, 6u) != 0) {
        return;
    }
    uint32_t hl = (f[0] & 0x80u) ? 26u : 24u;
    int s = vw_ap_slot_of(f + 10);
    if (s >= 0) g_vw.rssi = rssi;

    uint32_t el = 0u;
    const uint8_t *e = wifi_ap_unwrap_eapol(&g_vw.ap, f, len, &el);
    if (e) {
        if (s >= 0) vw_ap_on_eapol((uint32_t)s, e, el);
        return;
    }
    if (s < 0) {
        if ((fm1_ms - g_vw.t_stray) >= VIZ_WA_STRAY_MS && !(f[10] & 1u)) {
            g_vw.t_stray = fm1_ms;
            vw_ap_deauth(f + 10, 7u);
        }
        return;
    }
    if (!g_vw.keyed[s]) return;
    /* Null Data (0x48) / QoS Null (0xC8) with PM=0 means client just woke from 802.11 power-save */
    if ((f[0] & 0x7Cu) == 0x48u) {
        if ((f[1] & 0x10u) == 0u) {
            mini_tcp_poke_mac(&g_vw.tcp, f + 10, fm1_ms);
        }
        return;
    }
    if (len < hl + 8u) return;
    g_vw.data_rx_n++;

    /* Accept frames addressed to AP MAC or broadcast/multicast */
    if (memcmp(f + 16, g_vw.ap.mac, 6u) != 0 && !(f[16] & 1u)) {
        return;
    }
    if (!wifi_ip_early_filter(&g_vw.wip, f, len)) return;

    uint32_t tx_len = 0u;
    if (wifi_ip_rx_frame(&g_vw.wip, f, len, now_us, vw_frame(), &tx_len) == 1 && tx_len > 0u) {
        vw_send_frame(tx_len);
    }
}

static void vw_ap_bring_up(void) {
    static const uint8_t k_srv_ip[4] = { 192u, 168u, 4u, 1u };
    vw_init_mac();
    wifi_sta_set_mac_regs(g_vw.mac, g_vw.mac, VIZ_WA_CH);
    wifi_sta_clear_hw_keys();
    for (uint32_t i = 1u; i <= WIFI_AP_CLIENTS; i++) vw_key_clear(i);
    vw_key_clear(VIZ_WA_PLAIN);

    wifi_ap_init(&g_vw.ap, g_vw.mac, g_vw.ap_pmk, vw_rand);
    wifi_ap_set_net(&g_vw.ap, (const uint8_t *)FM1_VIZ_SOFTAP_SSID,
                    (uint32_t)strlen(FM1_VIZ_SOFTAP_SSID), VIZ_WA_CH);
    vw_group_install();
    wifi_ap_dhcp_init(&g_vw.dhcp, k_srv_ip);
    memset(g_vw.keyed, 0, sizeof(g_vw.keyed));
    memset(g_vw.tries, 0, sizeof(g_vw.tries));
    memset(g_vw.t_due, 0, sizeof(g_vw.t_due));

    wifi_ip_ap_init(&g_vw.wip, g_vw.mac, VIZ_WA_IP, vw_rand);
    g_vw.wip.udp_srv = vw_ap_dhcp_srv;
    g_vw.ip = VIZ_WA_IP;
    vw_attach_ip_services();

    g_vw.t_beacon = fm1_ms;
    g_vw.ap_up = true;
    g_vw.state = HAL_WIFI_SOFTAP_ACTIVE;
}

static void vw_ap_teardown(void) {
    if (g_vw.ap_up) {
        for (uint32_t i = 0; i < WIFI_AP_CLIENTS; i++) {
            if (g_vw.ap.clients[i].state != WIFI_AP_CL_NONE) {
                vw_key_clear(i + 1u);
                vw_ap_deauth(g_vw.ap.clients[i].mac, 3u);
            }
        }
        memset(g_vw.keyed, 0, sizeof(g_vw.keyed));
        wifi_sta_clear_hw_keys();
        g_vw.ap_up = false;
    }
    mini_tcp_stop(&g_vw.tcp);
}

static void vw_radio_gate_off(void) {
    if (g_vw.radio_up) {
        /* Halt wl30 MAC TX/RX (MAC_SYS_CTRL 0x1004 bits 2..3) and gate Wi-Fi RF path
         * (FM1_WL_EN bit 1) while leaving bit 0 (BT/BLE) untouched. */
        fm1_wifi_mac_wr(0x1004u, fm1_wifi_mac_rd(0x1004u) & ~0x0Cu);
        fm1_wifi_wr(FM1_WL_EN, fm1_wifi_rd(FM1_WL_EN) & ~FM1_WL_EN_WIFI);
        g_vw.radio_up = false;
    }
}

static void vw_sta_fail(const char *reason) {
    if (g_vw.radio_up) {
        uint32_t f = fm1_wifi_mac_rd(0x170Cu) & 0xFFFFu;
        g_vw.sta_hs_tx_fail = (uint16_t)((g_vw.sta_hs_tx_fail + f) > 999u ? 999u : (g_vw.sta_hs_tx_fail + f));
        wifi_sta_clear_hw_keys();
    }
    mini_tcp_stop(&g_vw.tcp);
    vw_radio_gate_off();
    g_vw.sta_up    = false;
    g_vw.sta_want  = false;
    g_vw.sta_phase = VW_STA_FAILED;
    g_vw.ip        = 0u;
    g_vw.state     = HAL_WIFI_STA_FAILED;
    snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "%s", (reason && reason[0]) ? reason : "CONNECT FAIL");
}

static void vw_send_probe_req(void) {
    static const uint8_t k_rates[10] = { 0x01u, 0x08u, 0x82u, 0x84u, 0x8Bu, 0x96u, 0x0Cu, 0x12u, 0x18u, 0x24u };
    static const uint8_t k_ext[6]    = { 0x32u, 0x04u, 0x30u, 0x48u, 0x60u, 0x6Cu };
    uint8_t *f = vw_frame();
    uint32_t slen = (uint32_t)strlen(g_vw.sta_ssid);
    if (slen > 32u) slen = 32u;
    uint16_t seq = g_vw.sta_probe_seq++;
    memset(f, 0, 24u);
    f[0] = 0x40u; /* Probe Request */
    memset(f + 4, 0xFF, 6u);          /* DA: broadcast */
    memcpy(f + 10, g_vw.mac, 6u);     /* SA: own MAC */
    memset(f + 16, 0xFF, 6u);         /* BSSID: wildcard */
    f[22] = (uint8_t)(seq << 4);
    f[23] = (uint8_t)(seq >> 4);
    uint32_t off = 24u;
    f[off++] = 0x00u;                 /* SSID IE */
    f[off++] = (uint8_t)slen;
    memcpy(f + off, g_vw.sta_ssid, slen);
    off += slen;
    memcpy(f + off, k_rates, sizeof(k_rates));
    off += sizeof(k_rates);
    memcpy(f + off, k_ext, sizeof(k_ext));
    off += sizeof(k_ext);
    vw_tx_raw(off, VIZ_WA_PLAIN, 0u, FM1_WIFI_RATE_CCK1);
}

/* ---- STA connect helper (scans 13 channels for Beacon or ProbeResp with WPA2-PSK) ---- */
static bool vw_parse_beacon_ssid(const uint8_t *f, uint32_t len, const char *want_ssid,
                                 uint32_t want_len, uint8_t bssid_out[6], uint8_t *ch_out) {
    uint8_t sub = f[0] & 0xFCu;
    if (len < 36u || (sub != 0x80u && sub != 0x50u)) return false;
    if (g_vw.sta_beacons_seen < 0xFFFFu) g_vw.sta_beacons_seen++;
    uint32_t pos = 36u;
    bool ssid_ok = false, rsn_ok = false, rsn_has_psk = false, rsn_parsed_akm = false;
    uint8_t ds_ch = 0u;
    uint8_t grp[4] = { 0x00u, 0x0Fu, 0xACu, 0x04u };
    uint8_t akm_mask = 0u;
    uint16_t rsn_cap = 0u;
    while (pos + 2u <= len) {
        uint8_t tag = f[pos], tlen = f[pos + 1u];
        pos += 2u;
        if (pos + tlen > len) break;
        if (tag == 0u && tlen == want_len && memcmp(f + pos, want_ssid, want_len) == 0) {
            ssid_ok = true;
        } else if (tag == 3u && tlen == 1u) {
            ds_ch = f[pos];
        } else if (tag == 48u && tlen >= 10u) {
            rsn_ok = true;
            /* Inspect RSN Group Cipher, AKM suites (PSK=02, PSK-SHA256=06, SAE=08), and RSN Caps */
            const uint8_t *r = f + pos;
            memcpy(grp, r + 2u, 4u);
            uint16_t pc = (uint16_t)r[6] | ((uint16_t)r[7] << 8);
            uint32_t aoff = 8u + (uint32_t)pc * 4u;
            if (aoff + 2u <= tlen) {
                uint16_t ac = (uint16_t)r[aoff] | ((uint16_t)r[aoff + 1u] << 8);
                aoff += 2u;
                if (ac > 0u && aoff + (uint32_t)ac * 4u <= tlen) {
                    rsn_parsed_akm = true;
                    for (uint16_t ai = 0; ai < ac; ai++) {
                        const uint8_t *s = r + aoff + (uint32_t)ai * 4u;
                        if (s[0] == 0x00u && s[1] == 0x0Fu && s[2] == 0xACu) {
                            if (s[3] == 0x02u) { rsn_has_psk = true; akm_mask |= 1u; }
                            else if (s[3] == 0x06u) { akm_mask |= 2u; }
                            else if (s[3] == 0x08u) { akm_mask |= 4u; }
                        }
                    }
                    uint32_t coff = aoff + (uint32_t)ac * 4u;
                    if (coff + 2u <= tlen) {
                        rsn_cap = (uint16_t)r[coff] | ((uint16_t)r[coff + 1u] << 8);
                    }
                }
            }
        }
        pos += tlen;
    }
    if (!ssid_ok) return false;
    memcpy(g_vw.sta_grp_cipher, grp, 4u);
    g_vw.sta_akm_mask = akm_mask;
    g_vw.sta_rsn_cap  = rsn_cap;
    if (!rsn_ok) {
        g_vw.sta_saw_ssid_open = true;
        return false;
    }
    if (rsn_parsed_akm && !rsn_has_psk) {
        g_vw.sta_saw_ssid_wpa3_only = true;
        return false;
    }
    memcpy(bssid_out, f + 16, 6u);
    *ch_out = ds_ch;
    return true;
}

static void vw_sta_rx(const uint8_t *f, uint32_t len, int8_t rssi, int64_t now_us) {
    if (len < 24u) return;
    /* Catch AP Deauth (0xC0) or Disassoc (0xA0) while connected / in DHCP */
    if ((f[0] & 0x0Cu) == 0u) {
        uint8_t sub = f[0] & 0xFCu;
        if ((sub == 0xC0u || sub == 0xA0u) &&
            memcmp(f + 4, g_vw.mac, 6u) == 0 &&
            memcmp(f + 10, g_vw.sta.bssid, 6u) == 0) {
            uint16_t reason = (len >= 26u) ? ((uint16_t)f[24] | ((uint16_t)f[25] << 8)) : 0u;
            char msg[28];
            snprintf(msg, sizeof(msg), "DROPPED (R%u)", (unsigned)reason);
            vw_sta_fail(msg);
        }
        return;
    }
    if ((f[0] & 0x0Cu) != 0x08u || (f[1] & 0x03u) != 0x02u) return;
    if (memcmp(f + 10, g_vw.sta.bssid, 6u) != 0) return;
    g_vw.rssi = rssi;
    uint32_t hl = (f[0] & 0x80u) ? 26u : 24u;
    if (len < hl + 8u) return;
    if (!wifi_ip_early_filter(&g_vw.wip, f, len)) return;
    uint32_t tx_len = 0u;
    /* Handle router EAPOL Group Key (GTK) rekeys so the AP never drops us */
    if (f[hl + 6u] == 0x88u && f[hl + 7u] == 0x8Eu) {
        if (wifi_sta_rx_frame(&g_vw.sta, f, len, vw_frame(), &tx_len) == 1 && tx_len > 0u) {
            vw_send_frame(tx_len);
        }
        return;
    }
    if (wifi_ip_rx_frame(&g_vw.wip, f, len, now_us, vw_frame(), &tx_len) == 1 && tx_len > 0u) {
        vw_send_frame(tx_len);
    }
}

static void vw_drain_rx(uint32_t max_frames) {
    for (uint32_t i = 0; i < max_frames; i++) {
        int32_t n = fm1_wifi_rx(g_wifi_rxb, VIZ_WIFI_RX_MAX);
        if (n <= 0) break;
        const uint8_t *fr = (const uint8_t *)g_wifi_rxb + 4u;
        uint32_t mpdu = fm1_wifi_rx_mpdu_len(fr);
        if (mpdu + FM1_WIFI_RXWI <= (uint32_t)n) {
            int8_t rssi = (int8_t)fm1_wifi_rx_rssi(fr);
            if (g_vw.ap_up) vw_ap_rx(fr + FM1_WIFI_RXWI, mpdu, rssi, vw_now_us());
            else if (g_vw.sta_up || g_vw.sta_phase == VW_STA_DHCP) {
                vw_sta_rx(fr + FM1_WIFI_RXWI, mpdu, rssi, vw_now_us());
                if (g_vw.sta_phase == VW_STA_FAILED) break;
            }
        }
    }
}

/* Priority 2.4 GHz scan order: ch 1, 6, 11 first (90%+ of routers found in <0.8s!), then remaining */
static const uint8_t k_sta_scan_order[13] = {
    1u, 6u, 11u, 2u, 3u, 4u, 5u, 7u, 8u, 9u, 10u, 12u, 13u
};

/* Cooperative non-blocking STA connection state machine (zero blocking during boot or playback) */
static void vw_sta_poll_connect(uint32_t now) {
    if (g_vw.sta_deadline == 0u) {
        vw_init_mac();
        g_vw.sta_deadline = now + g_vw.sta_timeout_ms;
        if (!g_vw.sta_deadline) g_vw.sta_deadline = 1u;
    }

    if ((int32_t)(now - g_vw.sta_deadline) >= 0) {
        const char *why = "STA TIMEOUT";
        if (g_vw.sta_phase == VW_STA_KEYGEN) {
            why = "KEYGEN TIMEOUT";
        } else if (g_vw.sta_phase == VW_STA_SCAN) {
            why = "SCAN TIMEOUT";
        } else if (g_vw.sta_phase == VW_STA_DEAUTH_WAIT || g_vw.sta_phase == VW_STA_HANDSHAKE) {
            if (g_vw.sta.state == WIFI_STA_STATE_AUTH)         why = "AUTH TIMEOUT";
            else if (g_vw.sta.state == WIFI_STA_STATE_ASSOC)   why = "ASSOC TIMEOUT";
            else if (g_vw.sta.state == WIFI_STA_STATE_WAIT_M1) why = "NO EAPOL M1";
            else if (g_vw.sta.state == WIFI_STA_STATE_WAIT_M3) why = "BAD PASS (NO M3)";
            else                                               why = "4WAY TIMEOUT";
        } else if (g_vw.sta_phase == VW_STA_KEY_WAIT || g_vw.sta_phase == VW_STA_DHCP) {
            why = "DHCP TIMEOUT";
        }
        vw_sta_fail(why);
        return;
    }

    if (g_vw.sta_phase == VW_STA_KEYGEN) {
        snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "KEYGEN...");
        if (wc_pmk_step(&g_vw.sta_pmk_job, 256u, g_vw.sta_pmk)) {
            fm1_wifi_mac_wr(FM1_WIFI_RX_FILTER, FM1_WIFI_RX_FILTER_ALL);
            g_vw.sta_scan_idx    = 0u;
            g_vw.sta_scan_pass   = 0u;
            g_vw.sta_probe2_sent = false;
            uint8_t ch = k_sta_scan_order[0];
            fm1_wifi_set_channel(ch);
            vw_send_probe_req();
            g_vw.sta_t_step = now + 260u;
            g_vw.sta_phase = VW_STA_SCAN;
            snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "SCAN CH %u...", (unsigned)ch);
        }
        return;
    }

    if (g_vw.sta_phase == VW_STA_SCAN) {
        uint8_t cur_ch = k_sta_scan_order[g_vw.sta_scan_idx];
        /* Send a second directed Probe Request mid-dwell in case the first overlapped a frame render */
        if (!g_vw.sta_probe2_sent && (int32_t)(now - (g_vw.sta_t_step - 130u)) >= 0) {
            g_vw.sta_probe2_sent = true;
            vw_send_probe_req();
        }
        uint32_t slen = (uint32_t)strlen(g_vw.sta_ssid);
        for (uint32_t i = 0; i < 32u; i++) {
            int32_t n = fm1_wifi_rx(g_wifi_rxb, VIZ_WIFI_RX_MAX);
            if (n <= 0) break;
            const uint8_t *fr = (const uint8_t *)g_wifi_rxb + 4u;
            uint32_t mpdu = fm1_wifi_rx_mpdu_len(fr);
            if (mpdu + FM1_WIFI_RXWI <= (uint32_t)n) {
                uint8_t ds_ch = 0u;
                if (vw_parse_beacon_ssid(fr + FM1_WIFI_RXWI, mpdu, g_vw.sta_ssid, slen,
                                         g_vw.sta_bssid, &ds_ch)) {
                    if (g_vw.sta_rsn_cap & 0x0040u) {
                        vw_sta_fail("PMF REQUIRED (802.11W)");
                        return;
                    }
                    g_vw.sta_ch = (ds_ch >= 1u && ds_ch <= 13u) ? ds_ch : cur_ch;
                    wifi_sta_clear_hw_keys();
                    vw_key_clear(VIZ_WA_PLAIN); /* Ensure unkeyed WCID 8 has zeroed cipher/key attrs on cold boot! */
                    (void)fm1_wifi_mac_rd(0x170Cu); /* Clear TX_STA_CNT0 failure counter before handshake */
                    g_vw.sta_hs_tx_fail = 0u;
                    wifi_sta_set_mac_regs(g_vw.mac, g_vw.sta_bssid, g_vw.sta_ch);
                    wifi_sta_init(&g_vw.sta, g_vw.mac, vw_rand);
                    memcpy(g_vw.sta.group_cipher, g_vw.sta_grp_cipher, 4u);
                    wifi_sta_set_pmk(&g_vw.sta, g_vw.sta_pmk, (const uint8_t *)g_vw.sta_ssid, slen);
                    wifi_sta_set_ap(&g_vw.sta, g_vw.sta_bssid);
                    g_vw.sta.state = WIFI_STA_STATE_AUTH;
                    vw_tx_raw(wifi_sta_build_deauth(&g_vw.sta, vw_frame()),
                              VIZ_WA_PLAIN, 1u, FM1_WIFI_RATE_CCK1);
                    g_vw.sta_t_step = now + 60u;
                    g_vw.sta_last_tx = 0u;
                    g_vw.sta_phase = VW_STA_DEAUTH_WAIT;
                    snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "AUTH CH%u...", (unsigned)g_vw.sta_ch);
                    return;
                }
            }
        }
        if ((int32_t)(now - g_vw.sta_t_step) >= 0) {
            g_vw.sta_scan_idx++;
            if (g_vw.sta_scan_idx >= 13u) {
                if (g_vw.sta_scan_pass == 0u && !g_vw.sta_saw_ssid_wpa3_only && !g_vw.sta_saw_ssid_open) {
                    /* Second full pass over all 13 channels before declaring AP NOT FOUND */
                    g_vw.sta_scan_pass = 1u;
                    g_vw.sta_scan_idx = 0u;
                } else {
                    if (g_vw.sta_saw_ssid_wpa3_only)      vw_sta_fail("WPA3 ONLY (NO WPA2)");
                    else if (g_vw.sta_saw_ssid_open)      vw_sta_fail("NO WPA2 (OPEN AP?)");
                    else if (g_vw.sta_beacons_seen == 0u) vw_sta_fail("NO 2.4G SIGNAL");
                    else                                  vw_sta_fail("AP NOT FOUND");
                    return;
                }
            }
            uint8_t next_ch = k_sta_scan_order[g_vw.sta_scan_idx];
            g_vw.sta_probe2_sent = false;
            fm1_wifi_set_channel(next_ch);
            vw_send_probe_req();
            g_vw.sta_t_step = now + 260u;
            snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "SCAN CH %u...", (unsigned)next_ch);
        }
        return;
    }

    if (g_vw.sta_phase == VW_STA_DEAUTH_WAIT) {
        if ((int32_t)(now - g_vw.sta_t_step) >= 0) {
            g_vw.sta_phase = VW_STA_HANDSHAKE;
            g_vw.sta_last_tx = 0u;
        }
        return;
    }

    if (g_vw.sta_phase == VW_STA_HANDSHAKE) {
        if (g_vw.sta_last_tx == 0u || (now - g_vw.sta_last_tx) >= 350u) {
            if (g_vw.sta.state == WIFI_STA_STATE_IDLE || g_vw.sta.state == WIFI_STA_STATE_AUTH) {
                g_vw.sta.state = WIFI_STA_STATE_AUTH;
                vw_tx_raw(wifi_sta_build_auth(&g_vw.sta, vw_frame()),
                          VIZ_WA_PLAIN, 1u, FM1_WIFI_RATE_CCK1);
                g_vw.sta_last_tx = now;
                snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "AUTH CH%u...", (unsigned)g_vw.sta_ch);
            } else if (g_vw.sta.state == WIFI_STA_STATE_ASSOC) {
                vw_tx_raw(wifi_sta_build_assoc_req(&g_vw.sta, vw_frame()),
                          VIZ_WA_PLAIN, 1u, FM1_WIFI_RATE_CCK1);
                g_vw.sta_last_tx = now;
                snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "ASSOC CH%u...", (unsigned)g_vw.sta_ch);
            }
        }
        for (uint32_t i = 0; i < 24u; i++) {
            int32_t n = fm1_wifi_rx(g_wifi_rxb, VIZ_WIFI_RX_MAX);
            if (n <= 0) break;
            const uint8_t *fr = (const uint8_t *)g_wifi_rxb + 4u;
            uint32_t mpdu = fm1_wifi_rx_mpdu_len(fr);
            if (mpdu + FM1_WIFI_RXWI > (uint32_t)n) continue;
            const uint8_t *f = fr + FM1_WIFI_RXWI;

            /* Inspect explicit AP rejection status / deauth reason codes for clear diagnostics */
            if (mpdu >= 26u && (f[0] & 0x0Cu) == 0u &&
                memcmp(f + 4, g_vw.mac, 6u) == 0 && memcmp(f + 10, g_vw.sta.bssid, 6u) == 0) {
                uint8_t sub = f[0] & 0xFCu;
                if (sub == 0xB0u && mpdu >= 30u && g_vw.sta.state == WIFI_STA_STATE_AUTH) {
                    uint16_t st = (uint16_t)f[28] | ((uint16_t)f[29] << 8);
                    if (st != 0u) {
                        char msg[28];
                        snprintf(msg, sizeof(msg), "AUTH REJ #%u", (unsigned)st);
                        vw_sta_fail(msg);
                        return;
                    }
                } else if (sub == 0x10u && mpdu >= 30u && g_vw.sta.state == WIFI_STA_STATE_ASSOC) {
                    uint16_t st = (uint16_t)f[26] | ((uint16_t)f[27] << 8);
                    if (st != 0u) {
                        char msg[28];
                        snprintf(msg, sizeof(msg), "ASSOC REJ #%u", (unsigned)st);
                        vw_sta_fail(msg);
                        return;
                    }
                } else if ((sub == 0xC0u || sub == 0xA0u) &&
                           (g_vw.sta.state == WIFI_STA_STATE_WAIT_M1 ||
                            g_vw.sta.state == WIFI_STA_STATE_WAIT_M3)) {
                    uint16_t rsn = (uint16_t)f[24] | ((uint16_t)f[25] << 8);
                    char msg[28];
                    snprintf(msg, sizeof(msg), g_vw.sta_sent_m2 ? "BAD PASS (R%u)" : "DEAUTH R%u",
                             (unsigned)rsn);
                    vw_sta_fail(msg);
                    return;
                }
            }

            /* Inspect incoming EAPOL-Key M1/M3 from our AP for clear diagnostics */
            if ((f[0] & 0x0Cu) == 0x08u && (f[1] & 0x03u) == 0x02u &&
                memcmp(f + 4, g_vw.mac, 6u) == 0 && memcmp(f + 10, g_vw.sta.bssid, 6u) == 0) {
                uint32_t hl = (f[0] & 0x80u) ? 26u : 24u;
                if ((f[0] & 0x80u) && (f[1] & 0x80u)) hl += 4u;
                if (mpdu >= hl + 8u + 7u &&
                    f[hl + 0] == 0xAAu && f[hl + 1] == 0xAAu && f[hl + 2] == 0x03u &&
                    f[hl + 6] == 0x88u && f[hl + 7] == 0x8Eu &&
                    f[hl + 8 + 1] == 0x03u && f[hl + 8 + 4] == 0x02u) {
                    uint16_t ki = ((uint16_t)f[hl + 8 + 5] << 8) | f[hl + 8 + 6];
                    if ((ki & (1u << 3)) && (ki & (1u << 7)) && !(ki & (1u << 8))) {
                        g_vw.sta_m1_keyinfo = ki;
                        if (g_vw.sta_m1_cnt < 99u) g_vw.sta_m1_cnt++;
                        if ((ki & 7u) == 3u) {
                            vw_sta_fail("NEEDS WPA2-SHA1");
                            return;
                        }
                        if ((ki & 7u) == 1u) {
                            vw_sta_fail("TKIP ONLY (NO AES)");
                            return;
                        }
                    } else if ((ki & (1u << 3)) && (ki & (1u << 7)) && (ki & (1u << 8))) {
                        if (g_vw.sta_m3_cnt < 99u) g_vw.sta_m3_cnt++;
                    }
                }
            }

            uint32_t tx_len = 0u;
            int rc = wifi_sta_rx_frame(&g_vw.sta, f, mpdu, vw_frame(), &tx_len);
            if (rc == 1 && tx_len > 0u) {
                vw_tx_raw(tx_len, VIZ_WA_PLAIN, 1u, FM1_WIFI_RATE_CCK1);
                g_vw.sta_last_tx = now;
                if (g_vw.sta.state == WIFI_STA_STATE_WAIT_M3) {
                    g_vw.sta_sent_m2 = true;
                    if (g_vw.sta_m2_cnt < 99u) g_vw.sta_m2_cnt++;
                    snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "4WAY M2/M3...");
                }
            } else if (rc == 0 && g_vw.sta.state == WIFI_STA_STATE_ASSOC) {
                vw_tx_raw(wifi_sta_build_assoc_req(&g_vw.sta, vw_frame()),
                          VIZ_WA_PLAIN, 1u, FM1_WIFI_RATE_CCK1);
                g_vw.sta_last_tx = now;
                snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "ASSOC CH%u...", (unsigned)g_vw.sta_ch);
            } else if (rc == 0 && g_vw.sta.state == WIFI_STA_STATE_WAIT_M1) {
                snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "4WAY CH%u...", (unsigned)g_vw.sta_ch);
            }

            if (g_vw.sta.state == WIFI_STA_STATE_CONNECTED) {
                wifi_sta_install_hw_keys(&g_vw.sta);
                fm1_wifi_mac_wr(FM1_WIFI_RX_FILTER, FM1_WIFI_RX_FILTER_STA);
                g_vw.sta_t_step = now + 200u;
                g_vw.sta_phase = VW_STA_KEY_WAIT;
                snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "DHCP CH%u...", (unsigned)g_vw.sta_ch);
                return;
            }
            if (g_vw.sta.state == WIFI_STA_STATE_FAILED) {
                vw_sta_fail("BAD PASSWORD");
                return;
            }
        }
        return;
    }

    if (g_vw.sta_phase == VW_STA_KEY_WAIT) {
        if ((int32_t)(now - g_vw.sta_t_step) >= 0) {
            wifi_ip_init(&g_vw.wip, g_vw.mac, g_vw.sta_bssid, vw_rand);
            g_vw.wip.protect = 1u;
            g_vw.sta_phase = VW_STA_DHCP;
            uint32_t dlen = wifi_ip_dhcp_start(&g_vw.wip, vw_frame());
            if (dlen > 0u) vw_send_frame(dlen);
            g_vw.wip.dhcp_t0 = vw_now_us();
            snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "DHCP CH%u...", (unsigned)g_vw.sta_ch);
        }
        return;
    }

    if (g_vw.sta_phase == VW_STA_DHCP) {
        vw_drain_rx(16u);
        if (g_vw.sta_phase != VW_STA_DHCP) return; /* Dropped via Deauth during DHCP */
        uint32_t plen = wifi_ip_poll(&g_vw.wip, vw_now_us(), vw_frame());
        if (plen > 0u) vw_send_frame(plen);
        if (g_vw.wip.dhcp_state == WIFI_IP_DHCP_BOUND && g_vw.wip.ip != 0u) {
            g_vw.ip = g_vw.wip.ip;
            g_vw.sta_up = true;
            g_vw.sta_phase = VW_STA_CONNECTED;
            g_vw.state = HAL_WIFI_STA_CONNECTED;
            snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "OK CH%u", (unsigned)g_vw.sta_ch);
            vw_attach_ip_services();
        }
    }
}

static bool vizard_wifi_http_busy(void) {
    return ((g_vw.ap_up || g_vw.sta_up) && mini_tcp_is_streaming(&g_vw.tcp)) ||
           usb_ncm_net_is_streaming(&g_usb_ncm_net);
}

/* Main-loop cooperative Wi-Fi poll (called continuously between display frames) */
static void vizard_wifi_poll(void) {
    uint32_t now = fm1_ms;

    /* Deferred radio start: let boot guard clear (t > 2s) and boot splash play first */
    if ((g_vw.ap_want || g_vw.sta_want) && !g_vw.radio_up) {
        if (!g_boots_ok) return;
        if (!vw_bring_radio_up()) {
            if (g_vw.sta_want) vw_sta_fail("RADIO FAIL");
            return;
        }
    }

    /* SoftAP non-blocking PMK derivation + bring-up */
    if (g_vw.ap_want && !g_vw.ap_up && g_vw.radio_up) {
        if (!g_vw.ap_pmk_ready) {
            if (!g_vw.ap_pmk_busy) {
                wc_pmk_begin(&g_vw.ap_pmk_job, FM1_VIZ_SOFTAP_PASS,
                             (const uint8_t *)FM1_VIZ_SOFTAP_SSID,
                             (uint32_t)strlen(FM1_VIZ_SOFTAP_SSID));
                g_vw.ap_pmk_busy = true;
            }
            if (wc_pmk_step(&g_vw.ap_pmk_job, 256u, g_vw.ap_pmk)) {
                g_vw.ap_pmk_busy = false;
                g_vw.ap_pmk_ready = true;
            }
            return;
        }
        vw_ap_bring_up();
    }

    /* STA non-blocking background connection (KEYGEN -> SCAN -> AUTH/ASSOC/4WAY -> DHCP) */
    if (g_vw.sta_want && !g_vw.sta_up && g_vw.radio_up) {
        vw_sta_poll_connect(now);
        return;
    }

    if (g_vw.ap_up || g_vw.sta_up) {
        if ((now - g_vw.t_stat) >= 1000u) {
            g_vw.t_stat = now;
            /* RT3070 TX_STA_CNT0 (0x170C): [15:0] frames unacknowledged after all retries */
            uint32_t fails = fm1_wifi_mac_rd(0x170Cu) & 0xFFFFu;
            g_vw.mac_tx_fail += fails;
            if (fails >= 3u) {
                g_vw.slow_until_ms = now + 10000u;
                if (!g_vw.slow_until_ms) g_vw.slow_until_ms = 1u;
            }
        }
    }

    if (g_vw.ap_up) {
        vw_drain_rx(32u);
        uint32_t tnow = fm1_ms;
        /* Adaptive SoftAP Beacon: 102 ms active / 300 ms idle (0 clients) */
        uint32_t beacon_ms = g_vw.slow_beacon ? VIZ_WA_BEACON_IDLE_MS : VIZ_WA_BEACON_MS;
        if ((int32_t)(tnow - g_vw.t_beacon) >= (int32_t)beacon_ms) {
            g_vw.t_beacon = tnow;
            uint32_t blen = wifi_ap_build_beacon(&g_vw.ap, (uint64_t)vw_now_us(), vw_frame());
            vw_tx_raw(blen, VIZ_WA_PLAIN, 0u, FM1_WIFI_RATE_CCK1);
        }
        /* WPA2 4-way handshake timers */
        for (uint32_t i = 0; i < WIFI_AP_CLIENTS; i++) {
            vw_ap_hs_step(i, tnow);
        }
        mini_tcp_poll(&g_vw.tcp, fm1_ms);
    } else if (g_vw.sta_up) {
        vw_drain_rx(32u);
        if (!g_vw.sta_up) return; /* Dropped via Deauth */
        uint32_t tx_len = wifi_ip_poll(&g_vw.wip, vw_now_us(), vw_frame());
        if (tx_len > 0u) vw_send_frame(tx_len);
        mini_tcp_poll(&g_vw.tcp, fm1_ms);
    }
}

/* ================= Vizard HAL Wi-Fi & Net Server Hooks ================= */

static void vw_stop_sessions(void) {
    vw_ap_teardown();
    if (g_vw.sta_up && g_vw.radio_up) {
        uint32_t dlen = wifi_sta_build_deauth(&g_vw.sta, vw_frame());
        vw_tx_raw(dlen, VIZ_WA_PLAIN, 1u, FM1_WIFI_RATE_CCK1);
        wifi_sta_clear_hw_keys();
    }
    g_vw.sta_up    = false;
    g_vw.ap_want   = false;
    g_vw.sta_want  = false;
    g_vw.sta_phase = VW_STA_NONE;
    g_vw.ip        = 0u;
    g_vw.state     = HAL_WIFI_OFF;
    g_vw.sta_err[0] = '\0';
}

bool hal_wifi_power_off(void) {
    vw_stop_sessions();
    vw_radio_gate_off();
    return true;
}

bool hal_wifi_start_softap(const char *ssid, const char *ip_addr) {
    (void)ssid; (void)ip_addr;
    vw_stop_sessions();
    g_vw.ap_want = true;
    g_vw.ip = VIZ_WA_IP;
    g_vw.state = HAL_WIFI_SOFTAP_ACTIVE;
    /* Radio + PMK will finish bringing up cleanly in vizard_wifi_poll() */
    return true;
}

bool hal_wifi_start_sta(const char *ssid, const char *pass, uint32_t timeout_ms) {
    vw_stop_sessions();
    if (!ssid || ssid[0] == '\0') {
        vw_sta_fail("NO SAVED SSID");
        return false;
    }

    snprintf(g_vw.sta_ssid, sizeof(g_vw.sta_ssid), "%s", ssid);
    snprintf(g_vw.sta_pass, sizeof(g_vw.sta_pass), "%s", pass ? pass : "");

    g_vw.sta_timeout_ms         = (timeout_ms >= 20000u) ? timeout_ms : 20000u;
    g_vw.sta_deadline           = 0u; /* Armed once radio is up (after 2s boot guard) */
    g_vw.sta_beacons_seen       = 0u;
    g_vw.sta_saw_ssid_open      = false;
    g_vw.sta_saw_ssid_wpa3_only = false;
    g_vw.sta_sent_m2            = false;
    g_vw.sta_last_rej_code      = 0u;
    g_vw.sta_akm_mask           = 0u;
    g_vw.sta_rsn_cap            = 0u;
    g_vw.sta_m1_keyinfo         = 0u;
    g_vw.sta_m1_cnt             = 0u;
    g_vw.sta_m2_cnt             = 0u;
    g_vw.sta_m3_cnt             = 0u;
    g_vw.sta_hs_tx_fail         = 0u;
    g_vw.sta_grp_cipher[0] = 0x00u; g_vw.sta_grp_cipher[1] = 0x0Fu;
    g_vw.sta_grp_cipher[2] = 0xACu; g_vw.sta_grp_cipher[3] = 0x04u;

    wc_pmk_begin(&g_vw.sta_pmk_job, g_vw.sta_pass,
                 (const uint8_t *)g_vw.sta_ssid, (uint32_t)strlen(g_vw.sta_ssid));
    g_vw.sta_phase = VW_STA_KEYGEN;
    g_vw.sta_want  = true;
    g_vw.sta_up    = false;
    g_vw.state     = HAL_WIFI_STA_CONNECTING;
    snprintf(g_vw.sta_err, sizeof(g_vw.sta_err), "STARTING...");
    /* Connects completely asynchronously in vizard_wifi_poll() with zero boot stall! */
    return true;
}

hal_wifi_state_t hal_wifi_get_state(void) { return g_vw.state; }

bool hal_wifi_get_ip_str(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return false;
    uint32_t ip = g_vw.ip;
    if (ip == 0u && (g_vw.ap_want || g_vw.ap_up)) {
        ip = VIZ_WA_IP;
    }
    if (ip == 0u) {
        snprintf(buf, buf_len, "0.0.0.0");
        return false;
    }
    snprintf(buf, buf_len, "%u.%u.%u.%u",
             (unsigned)((ip >> 24) & 0xFFu), (unsigned)((ip >> 16) & 0xFFu),
             (unsigned)((ip >> 8) & 0xFFu),  (unsigned)(ip & 0xFFu));
    return true;
}

int8_t hal_wifi_get_rssi(void) { return g_vw.rssi; }

uint8_t hal_wifi_client_count(void) {
    if (g_vw.ap_up) {
        uint8_t cl = 0u;
        for (uint32_t i = 0; i < WIFI_AP_CLIENTS; i++) {
            if (g_vw.keyed[i]) cl++;
        }
        return cl;
    }
    return g_vw.sta_up ? 1u : 0u;
}

void hal_wifi_set_fast_beacon(bool fast) {
    g_vw.slow_beacon = !fast;
}

void hal_wifi_get_err(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    snprintf(buf, buf_len, "%s", g_vw.sta_err);
}

void hal_wifi_get_diag(char *buf, size_t buf_len) {
    if (!buf || !buf_len) return;
    if (g_vw.state == HAL_WIFI_STA_FAILED) {
        snprintf(buf, buf_len, "STA ERR: %s\nPL:%u M:%u/%u/%u TF:%u",
                 g_vw.sta_err[0] ? g_vw.sta_err : "CONNECT FAIL",
                 (unsigned)strlen(g_vw.sta_pass),
                 (unsigned)g_vw.sta_m1_cnt, (unsigned)g_vw.sta_m2_cnt,
                 (unsigned)g_vw.sta_m3_cnt, (unsigned)g_vw.sta_hs_tx_fail);
        return;
    }
    if (g_vw.state == HAL_WIFI_STA_CONNECTING) {
        snprintf(buf, buf_len, "STA: %s\nSSID: %.20s",
                 g_vw.sta_err[0] ? g_vw.sta_err : "CONNECTING...",
                 g_vw.sta_ssid);
        return;
    }
    if (!g_vw.radio_up) {
        if (!g_vw.ap_want && !g_vw.sta_want) {
            snprintf(buf, buf_len, "WIFI RF OFF%s",
                     usb_ncm_ready() ? " | USB-NET UP" : "");
        } else {
            snprintf(buf, buf_len, "RADIO STARTING...");
        }
        return;
    }
    if (g_vw.ap_want && !g_vw.ap_up) {
        snprintf(buf, buf_len, "AP KEYGEN...");
        return;
    }
    uint32_t cl = 0u;
    for (uint32_t i = 0; i < WIFI_AP_CLIENTS; i++) {
        if (g_vw.keyed[i]) cl++;
    }
    if (g_vw.sta_up) {
        snprintf(buf, buf_len, "STA:%s WS:%u AK:%uK\nTC:%u TX:%u E:%u F:%u",
                 g_vw.sta_err[0] ? g_vw.sta_err : "OK",
                 (unsigned)mini_tcp_ws_client_count(&g_vw.tcp),
                 (unsigned)((g_vw.tcp.bytes_acked / 1024u) % 1000u),
                 (unsigned)(g_vw.tcp.rx_segs % 1000u), (unsigned)(g_vw.tcp.tx_segs % 1000u),
                 (unsigned)(g_vw.tx_err % 100u), (unsigned)(g_vw.mac_tx_fail % 1000u));
        return;
    }
    snprintf(buf, buf_len, "CL:%u DH:%u WS:%u AK:%uK\nTC:%u TX:%u E:%u F:%u",
             (unsigned)cl, (unsigned)(g_vw.dhcp_n % 100u),
             (unsigned)mini_tcp_ws_client_count(&g_vw.tcp),
             (unsigned)((g_vw.tcp.bytes_acked / 1024u) % 1000u),
             (unsigned)(g_vw.tcp.rx_segs % 1000u), (unsigned)(g_vw.tcp.tx_segs % 1000u),
             (unsigned)(g_vw.tx_err % 100u), (unsigned)(g_vw.mac_tx_fail % 1000u));
}

/* ---- http_ws_server.c bare-metal hooks (Wi-Fi + USB CDC-NCM) ---- */
bool fm1_wifi_net_start(uint16_t port, bool captive_portal, const net_server_cb_t *cb) {
    static const uint8_t k_ncm_dev_mac[6] = { 0x02u, 0x56u, 0x49u, 0x5Au, 0x46u, 0x4Du };
    g_vw.net_want = true;
    g_vw.net_port = port ? port : 80u;
    g_vw.net_captive = captive_portal;
    if (cb) g_vw.net_cb = *cb;
    uint32_t ip = g_vw.ip ? g_vw.ip : VIZ_WA_IP;
    mini_tcp_init(&g_vw.tcp, g_vw.net_port, ip, captive_portal, cb, vw_tcp_tx_cb, NULL);
    usb_ncm_net_init(&g_usb_ncm_net, k_ncm_dev_mac, g_vw.net_port, cb, vizard_ncm_eth_tx, NULL);
    return true;
}

void fm1_wifi_net_stop(void) {
    g_vw.net_want = false;
    mini_tcp_stop(&g_vw.tcp);
    usb_ncm_net_stop(&g_usb_ncm_net);
}

void fm1_wifi_net_poll(void) {
    vizard_usb_ncm_poll();
    vizard_wifi_poll();
}

bool fm1_wifi_net_broadcast_ctrl(const viz_ctrl_pkt_t *evt) {
    bool ok = false;
    if (g_usb_ncm_net.running && usb_ncm_ready()) {
        ok |= usb_ncm_net_broadcast_ctrl(&g_usb_ncm_net, evt, fm1_ms);
    }
    if (g_vw.ap_up || g_vw.sta_up) {
        ok |= mini_tcp_broadcast_ctrl(&g_vw.tcp, evt, fm1_ms);
    }
    return ok;
}

bool fm1_wifi_net_broadcast_telemetry(const viz_telemetry_pkt_t *pkt) {
    if (!pkt) return false;
    bool ok = false;
    if (g_usb_ncm_net.running && usb_ncm_ready()) {
        ok |= usb_ncm_net_broadcast_bin(&g_usb_ncm_net, (const uint8_t *)pkt, (uint16_t)sizeof(*pkt), fm1_ms);
    }
    if (g_vw.ap_up || g_vw.sta_up) {
        ok |= mini_tcp_broadcast_bin(&g_vw.tcp, (const uint8_t *)pkt, (uint16_t)sizeof(*pkt), fm1_ms);
    }
    return ok;
}

uint8_t fm1_wifi_net_ws_client_count(void) {
    uint8_t n = 0u;
    if (g_usb_ncm_net.running && usb_ncm_ready()) {
        n = (uint8_t)(n + usb_ncm_net_ws_client_count(&g_usb_ncm_net));
    }
    if (g_vw.ap_up || g_vw.sta_up) {
        n = (uint8_t)(n + mini_tcp_ws_client_count(&g_vw.tcp));
    }
    return n;
}

#endif /* VIZARD_WIFI_FM1_H */
