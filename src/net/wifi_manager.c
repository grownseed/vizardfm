#include "wifi_manager.h"
#include "../hal/hal.h"
#include <stdio.h>
#include <string.h>

void wifi_manager_init(wifi_manager_t *wm) {
    memset(wm, 0, sizeof(*wm));
    wm->active_mode = FM1_MODE_USB_HOST_STANDALONE;
    snprintf(wm->ip_str, sizeof(wm->ip_str), "0.0.0.0");
    snprintf(wm->net_label, sizeof(wm->net_label), "WIFI OFF");
}

void wifi_manager_stop(wifi_manager_t *wm) {
    if (!wm) return;
    hal_wifi_power_off();
    wm->mdns_registered = false;
    wm->active_mode = FM1_MODE_USB_HOST_STANDALONE;
    snprintf(wm->ip_str, sizeof(wm->ip_str), "0.0.0.0");
    snprintf(wm->url_str, sizeof(wm->url_str), "USB-C DIRECT");
    snprintf(wm->net_label, sizeof(wm->net_label), "WIFI OFF");
}

static bool wifi_manager_sync_sta(wifi_manager_t *wm) {
    if (!wm || wm->active_mode != FM1_MODE_WIFI_STA) return false;
    char prev_url[48];
    char prev_ip[20];
    snprintf(prev_url, sizeof(prev_url), "%s", wm->url_str);
    snprintf(prev_ip, sizeof(prev_ip), "%s", wm->ip_str);

    hal_wifi_state_t st = hal_wifi_get_state();
    char err[32] = {0};
    hal_wifi_get_err(err, sizeof(err));

    if (st == HAL_WIFI_STA_CONNECTED) {
        hal_wifi_get_ip_str(wm->ip_str, sizeof(wm->ip_str));
        wm->mdns_registered = true;
        snprintf(wm->url_str, sizeof(wm->url_str), "http://%s", wm->ip_str);
        snprintf(wm->net_label, sizeof(wm->net_label), "STA:%.10s %.15s", wm->sta_ssid, wm->ip_str);
    } else if (st == HAL_WIFI_STA_CONNECTING) {
        snprintf(wm->ip_str, sizeof(wm->ip_str), "0.0.0.0");
        wm->mdns_registered = false;
        snprintf(wm->url_str, sizeof(wm->url_str), "%s", err[0] ? err : "JOINING...");
        snprintf(wm->net_label, sizeof(wm->net_label), "STA: %.20s", err[0] ? err : "JOINING...");
    } else {
        snprintf(wm->ip_str, sizeof(wm->ip_str), "0.0.0.0");
        wm->mdns_registered = false;
        snprintf(wm->url_str, sizeof(wm->url_str), "ERR: %.24s", err[0] ? err : "CONNECT FAIL");
        snprintf(wm->net_label, sizeof(wm->net_label), "STA ERR: %.20s", err[0] ? err : "FAILED");
    }

    return (strcmp(prev_url, wm->url_str) != 0) || (strcmp(prev_ip, wm->ip_str) != 0);
}

bool wifi_manager_poll(wifi_manager_t *wm) {
    return wifi_manager_sync_sta(wm);
}

bool wifi_manager_enter_sta(wifi_manager_t *wm, const char *ssid, const char *pass) {
    if (!wm) return false;
    /* Always tear down any existing Wi-Fi mode first (never AP+STA) */
    hal_wifi_power_off();
    wm->mdns_registered = false;
    wm->active_mode = FM1_MODE_WIFI_STA;
    snprintf(wm->sta_ssid, sizeof(wm->sta_ssid), "%s", ssid ? ssid : "");

    bool started = hal_wifi_start_sta(ssid, pass, VIZ_WIFI_STA_TIMEOUT_MS);
    wifi_manager_sync_sta(wm);
    hal_wifi_state_t st = hal_wifi_get_state();
    return started && (st == HAL_WIFI_STA_CONNECTED || st == HAL_WIFI_STA_CONNECTING);
}

bool wifi_manager_enter_softap(wifi_manager_t *wm) {
    if (!wm) return false;
    /* Tear down STA before starting SoftAP */
    hal_wifi_power_off();
    wm->mdns_registered = false;

    if (!hal_wifi_start_softap(FM1_VIZ_SOFTAP_SSID, FM1_VIZ_SOFTAP_IP)) {
        return false;
    }
    hal_wifi_get_ip_str(wm->ip_str, sizeof(wm->ip_str));
    wm->active_mode = FM1_MODE_WIFI_SOFTAP;
    snprintf(wm->url_str, sizeof(wm->url_str), "http://%s", wm->ip_str);
    snprintf(wm->net_label, sizeof(wm->net_label), "AP: %s", FM1_VIZ_SOFTAP_SSID);
    return true;
}

fm1_op_mode_t wifi_manager_connect_auto(wifi_manager_t *wm, const fm1_stored_config_t *cfg) {
    if (cfg && cfg->has_wifi && cfg->wifi_ssid[0] != '\0') {
        /* Saved credentials exist: stay in STA mode (no automatic SoftAP fallback on error) */
        wifi_manager_enter_sta(wm, cfg->wifi_ssid, cfg->wifi_pass);
        return FM1_MODE_WIFI_STA;
    }
    wifi_manager_enter_softap(wm);
    return FM1_MODE_WIFI_SOFTAP;
}

/* Build minimal RFC 6762 mDNS A-record answer for <hostname>.local -> ip4 */
size_t mdns_build_a_response(const char *hostname, const uint8_t ip4[4], uint8_t *out, size_t cap) {
    if (!hostname || !ip4 || !out) return 0;
    size_t hlen = strlen(hostname);
    if (hlen == 0 || hlen > 63u) return 0;
    /* Header(12) + label(1+hlen) + "local"(6) + 0(1) + type(2)+class(2)+ttl(4)+rdlen(2)+ip(4) */
    size_t needed = 12u + 1u + hlen + 6u + 1u + 14u;
    if (needed > cap) return 0;

    size_t o = 0;
    memset(out, 0, needed);
    /* Flags: 0x8400 (Standard query response, authoritative) */
    out[2] = 0x84u; out[3] = 0x00u;
    out[7] = 1u; /* ANCOUNT = 1 */
    o = 12u;

    out[o++] = (uint8_t)hlen;
    memcpy(out + o, hostname, hlen);
    o += hlen;
    out[o++] = 5u;
    memcpy(out + o, "local", 5u);
    o += 5u;
    out[o++] = 0u;

    /* TYPE A (1), CLASS IN + Cache-Flush (0x8001), TTL 120s, RDLENGTH 4 */
    out[o++] = 0x00u; out[o++] = 0x01u;
    out[o++] = 0x80u; out[o++] = 0x01u;
    out[o++] = 0x00u; out[o++] = 0x00u; out[o++] = 0x00u; out[o++] = 120u;
    out[o++] = 0x00u; out[o++] = 0x04u;
    memcpy(out + o, ip4, 4u);
    o += 4u;
    return o;
}

/* Build SoftAP captive-portal DNS reply pointing any queried domain to ip4 (192.168.4.1) */
size_t dns_build_captive_reply(const uint8_t *query, size_t qlen, const uint8_t ip4[4],
                               uint8_t *out, size_t cap) {
    if (!query || !ip4 || !out || qlen < 17u) return 0;
    /* Locate end of QNAME */
    size_t pos = 12u;
    while (pos < qlen && query[pos] != 0) {
        pos += (size_t)query[pos] + 1u;
    }
    if (pos + 5u > qlen) return 0; /* Need null + QTYPE(2) + QCLASS(2) */
    size_t q_end = pos + 5u;
    size_t needed = q_end + 16u;
    if (needed > cap) return 0;

    memcpy(out, query, q_end);
    out[2] = 0x81u; out[3] = 0x80u; /* Response, recursion available, no error */
    out[6] = 0x00u; out[7] = 0x01u; /* ANCOUNT = 1 */
    out[8] = 0x00u; out[9] = 0x00u;
    out[10] = 0x00u; out[11] = 0x00u;

    size_t o = q_end;
    out[o++] = 0xC0u; out[o++] = 0x0Cu; /* Pointer to QNAME at offset 12 */
    out[o++] = 0x00u; out[o++] = 0x01u; /* TYPE A */
    out[o++] = 0x00u; out[o++] = 0x01u; /* CLASS IN */
    out[o++] = 0x00u; out[o++] = 0x00u; out[o++] = 0x00u; out[o++] = 60u; /* TTL 60s */
    out[o++] = 0x00u; out[o++] = 0x04u; /* RDLENGTH 4 */
    memcpy(out + o, ip4, 4u);
    o += 4u;
    return o;
}
