#ifndef FM1_WIFI_MANAGER_H
#define FM1_WIFI_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "../core/viz_frame.h"
#include "../storage/flash_store.h"

/*
 * Sequential Wi-Fi Manager (specs.md Sections 2 & 4)
 * Guarantees strict SRAM discipline:
 *  - Never runs concurrent AP+STA
 *  - Always powers down active mode before starting another
 *  - Auto-falls back from STA (5s timeout) -> SoftAP (SSID: FM1-VIZ, 192.168.4.1)
 */

typedef struct {
    fm1_op_mode_t active_mode;
    bool          mdns_registered;
    char          ip_str[20];
    char          url_str[48];
    char          net_label[32];
} wifi_manager_t;

void wifi_manager_init(wifi_manager_t *wm);
void wifi_manager_stop(wifi_manager_t *wm);

/* Try Mode 2 (STA) using saved flash creds with 5s timeout; auto-fallback to Mode 3 (SoftAP) */
fm1_op_mode_t wifi_manager_connect_auto(wifi_manager_t *wm, const fm1_stored_config_t *cfg);

/* Explicit sequential mode entry */
bool wifi_manager_enter_sta(wifi_manager_t *wm, const char *ssid, const char *pass);
bool wifi_manager_enter_softap(wifi_manager_t *wm);

/* Build RFC 6762 mDNS A-record response packet for fm1-viz.local */
size_t mdns_build_a_response(const char *hostname, const uint8_t ip4[4], uint8_t *out, size_t cap);

/* Build SoftAP captive-portal DNS reply answering any A query with 192.168.4.1 */
size_t dns_build_captive_reply(const uint8_t *query, size_t qlen, const uint8_t ip4[4],
                               uint8_t *out, size_t cap);

#endif /* FM1_WIFI_MANAGER_H */
