#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "../src/storage/flash_store.h"
#include "../src/viz/qr_code.h"
#include "../src/viz/gfx.h"
#include "../src/viz/palettes.h"
#include "../src/net/wifi_manager.h"
#include "../src/net/http_ws_server.h"
#include "../src/net/mini_tcp.h"
#include "../src/net/bbs_assets.h"
#include "../src/platform/host/hal_host.h"

static int g_ws_telem = 0;
static viz_telemetry_pkt_t g_last_telem;
static bool g_wifi_prov_ok = false;

static void on_ws_telem(const viz_telemetry_pkt_t *p, void *ctx) {
    (void)ctx;
    g_ws_telem++;
    g_last_telem = *p;
}

static bool on_wifi_prov(const char *ssid, const char *pass, void *ctx) {
    (void)ctx;
    g_wifi_prov_ok = flash_store_save_wifi_creds(ssid, pass);
    return g_wifi_prov_ok;
}

static int connect_local(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    assert(fd >= 0);
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = htons(port);
    assert(connect(fd, (struct sockaddr *)&a, sizeof(a)) == 0);
    return fd;
}

static void pump_server(net_server_t *srv, int iters) {
    for (int i = 0; i < iters; i++) net_server_poll(srv, 5);
}

static void test_flash_store(void) {
    hal_host_reset();
    fm1_stored_config_t cfg;
    /* Blank flash -> loads defaults */
    assert(!flash_store_load_config(&cfg));
    assert(cfg.has_wifi == 0 && cfg.globals.tft_brightness == 220);
    assert(cfg.version == 4 && cfg.globals.boot_preset_slot == 0xFFu);

    assert(flash_store_save_wifi_creds("StudioWiFi", "s3cr3tpass"));
    assert(flash_store_load_config(&cfg));
    assert(cfg.has_wifi == 1);
    assert(strcmp(cfg.wifi_ssid, "StudioWiFi") == 0);
    assert(strcmp(cfg.wifi_pass, "s3cr3tpass") == 0);
    assert(cfg.globals.boot_preset_slot == 0xFFu);
    cfg.globals.boot_preset_slot = 3u;
    assert(flash_store_save_config(&cfg));
    assert(flash_store_load_config(&cfg));
    assert(cfg.globals.boot_preset_slot == 3u);

    viz_palettes_init();
    viz_frame_t f;
    viz_frame_init(&f);
    f.scene_id = 4;
    f.palette_id = 2;
    f.params[0] = 200;
    assert(flash_store_snapshot_frame(5, &f, "DX7 GOLD"));

    viz_user_preset_t loaded;
    assert(flash_store_load_preset(5, &loaded));
    assert(loaded.scene_id == 4 && loaded.palette_id == 2 && loaded.params[0] == 200);
    assert(strcmp(loaded.name, "DX7 GOLD") == 0);

    /* Corrupt preset flash byte -> CRC must reject */
    hal_host_state()->flash_presets[5 * sizeof(viz_user_preset_t) + 10] ^= 0xFF;
    assert(!flash_store_load_preset(5, &loaded));

    /* Factory preset seeding populates empty slots without overwriting user saves */
    assert(flash_store_snapshot_frame(1, &f, "USER KEEP"));
    flash_store_seed_factory_presets();
    assert(flash_store_load_preset(0, &loaded) && loaded.scene_id == VIZ_SCENE_HORIZON);
    assert(flash_store_load_preset(5, &loaded) && loaded.scene_id == VIZ_SCENE_HORIZON);
    assert(flash_store_load_preset(6, &loaded) && loaded.scene_id == VIZ_SCENE_ZENITH);
    assert(flash_store_load_preset(8, &loaded) && loaded.scene_id == VIZ_SCENE_ZENITH);
    assert(flash_store_load_preset(9, &loaded) && loaded.scene_id == VIZ_SCENE_TALKING_HEAD);
    assert(flash_store_load_preset(11, &loaded) && loaded.scene_id == VIZ_SCENE_TALKING_HEAD);
    assert(flash_store_load_preset(1, &loaded) && strcmp(loaded.name, "USER KEEP") == 0);
}

static void test_qr_code(void) {
    qr_matrix_t qr;
    assert(qr_encode_text("http://vizardfm.local", &qr));
    assert(qr.size == 25);
    /* Verify top-left 7x7 finder pattern dark ring & center */
    assert(qr.modules[0][0] == 1 && qr.modules[3][3] == 1 && qr.modules[1][1] == 0);

    /* Long URL -> Version 3 (29x29) */
    assert(qr_encode_text("http://192.168.100.200/vizard-bbs-long-path-check", &qr));
    assert(qr.size == 29);

    uint16_t fb[VIZ_DISP_PIXELS];
    gfx_clear(fb, 0);
    qr_render_fb(&qr, fb, 60, 60, 116, 0x0000, 0xFFFF);
    assert(fb[60 * 240 + 60] == 0xFFFF);
    /* Inside QR area must have both black and white modules */
    int black = 0, white = 0;
    for (int y = 60; y < 176; y++) {
        for (int x = 60; x < 176; x++) {
            if (fb[y * 240 + x] == 0x0000) black++;
            else if (fb[y * 240 + x] == 0xFFFF) white++;
        }
    }
    assert(black > 2000 && white > 2000);
}

static void test_wifi_manager_and_dns(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    wifi_manager_t wm;
    wifi_manager_init(&wm);

    fm1_stored_config_t cfg;
    flash_store_default_config(&cfg);
    /* No saved creds -> immediate SoftAP */
    assert(wifi_manager_connect_auto(&wm, &cfg) == FM1_MODE_WIFI_SOFTAP);
    assert(strcmp(wm.url_str, "http://192.168.4.1") == 0);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);

    /* Saved creds + STA succeeds -> Mode 2 STA with actual numeric IP URL */
    cfg.has_wifi = 1;
    snprintf(cfg.wifi_ssid, sizeof(cfg.wifi_ssid), "LiveRouter");
    hs->sta_should_succeed = true;
    assert(wifi_manager_connect_auto(&wm, &cfg) == FM1_MODE_WIFI_STA);
    assert(wm.mdns_registered);
    assert(strcmp(wm.url_str, "http://192.168.1.42") == 0);

    /* Saved creds + STA fails -> stays in STA with error (NO automatic SoftAP fallback!) */
    hs->sta_should_succeed = false;
    assert(wifi_manager_connect_auto(&wm, &cfg) == FM1_MODE_WIFI_STA);
    assert(hs->wifi_state == HAL_WIFI_STA_FAILED);
    assert(strstr(wm.url_str, "ERR:") != NULL);

    /* User can still switch explicitly to SoftAP anytime */
    assert(wifi_manager_enter_softap(&wm));
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);
    assert(strcmp(wm.url_str, "http://192.168.4.1") == 0);

    /* mDNS A-record builder */
    uint8_t ip4[4] = {192, 168, 1, 42};
    uint8_t pkt[128];
    size_t mlen = mdns_build_a_response("vizardfm", ip4, pkt, sizeof(pkt));
    assert(mlen > 30);
    assert(memcmp(pkt + mlen - 4, ip4, 4) == 0);

    /* Captive portal DNS reply */
    uint8_t dns_q[] = {
        0x12, 0x34, 0x01, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        7, 'c','a','p','t','i','v','e', 5, 'a','p','p','l','e', 3, 'c','o','m', 0,
        0x00, 0x01, 0x00, 0x01
    };
    uint8_t ap_ip[4] = {192, 168, 4, 1};
    size_t dlen = dns_build_captive_reply(dns_q, sizeof(dns_q), ap_ip, pkt, sizeof(pkt));
    assert(dlen == sizeof(dns_q) + 16);
    assert(memcmp(pkt + dlen - 4, ap_ip, 4) == 0);
}

static void test_http_ws_server(void) {
    /* RFC 6455 Section 1.3 exact SHA-1/Base64 test vector */
    char accept[32];
    ws_compute_accept_key("dGhlIHNhbXBsZSBub25jZQ==", accept);
    assert(strcmp(accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") == 0);

    hal_host_reset();
    net_server_t srv;
    net_server_cb_t cb = {
        .on_telemetry = on_ws_telem,
        .on_wifi_provision = on_wifi_prov
    };
    assert(net_server_start(&srv, 0, true, &cb));

    /* 1. GET / serves gzipped BBS HTML */
    int c1 = connect_local(srv.port);
    const char *req1 = "GET / HTTP/1.1\r\nHost: 192.168.4.1\r\n\r\n";
    assert(send(c1, req1, strlen(req1), 0) > 0);
    pump_server(&srv, 4);
    char resp[4096];
    ssize_t n1 = recv(c1, resp, sizeof(resp) - 1, 0);
    assert(n1 > 100);
    resp[n1] = '\0';
    assert(strstr(resp, "200 OK") != NULL);
    assert(strstr(resp, "Content-Encoding: gzip") != NULL);
    close(c1);

    /* 1b. GET /docs redirects straight into BBS User Guide (/?docs=1) */
    int c1b = connect_local(srv.port);
    const char *req1b = "GET /docs HTTP/1.1\r\nHost: vizard.local\r\n\r\n";
    assert(send(c1b, req1b, strlen(req1b), 0) > 0);
    pump_server(&srv, 4);
    ssize_t n1b = recv(c1b, resp, sizeof(resp) - 1, 0);
    assert(n1b > 0);
    resp[n1b] = '\0';
    assert(strstr(resp, "302 Found") != NULL && strstr(resp, "/?docs=1") != NULL);
    close(c1b);

    /* 2. Captive portal probe /generate_204 -> 302 redirect */
    int c2 = connect_local(srv.port);
    const char *req2 = "GET /generate_204 HTTP/1.1\r\nHost: connectivitycheck.gstatic.com\r\n\r\n";
    assert(send(c2, req2, strlen(req2), 0) > 0);
    pump_server(&srv, 4);
    ssize_t n2 = recv(c2, resp, sizeof(resp) - 1, 0);
    assert(n2 > 0);
    resp[n2] = '\0';
    assert(strstr(resp, "302 Found") != NULL && strstr(resp, "192.168.4.1") != NULL);
    close(c2);

    /* 3. POST /api/wifi saves STA credentials to flash */
    int c3 = connect_local(srv.port);
    const char *req3 =
        "POST /api/wifi HTTP/1.1\r\nHost: 192.168.4.1\r\nContent-Length: 38\r\n\r\n"
        "{\"ssid\":\"GigRouter\",\"pass\":\"fm1music\"}";
    assert(send(c3, req3, strlen(req3), 0) > 0);
    pump_server(&srv, 4);
    ssize_t n3 = recv(c3, resp, sizeof(resp) - 1, 0);
    assert(n3 > 0);
    resp[n3] = '\0';
    assert(strstr(resp, "200 OK") != NULL);
    assert(g_wifi_prov_ok);
    fm1_stored_config_t loaded;
    assert(flash_store_load_config(&loaded));
    assert(strcmp(loaded.wifi_ssid, "GigRouter") == 0);
    close(c3);

    /* 4. WebSocket upgrade + binary telemetry RX + upstream ctrl TX */
    int c4 = connect_local(srv.port);
    const char *req4 =
        "GET /ws HTTP/1.1\r\nHost: vizard.local\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
        "Sec-WebSocket-Version: 13\r\n\r\n";
    assert(send(c4, req4, strlen(req4), 0) > 0);
    pump_server(&srv, 4);
    ssize_t n4 = recv(c4, resp, sizeof(resp) - 1, 0);
    assert(n4 > 0);
    resp[n4] = '\0';
    assert(strstr(resp, "101 Switching Protocols") != NULL);
    assert(strstr(resp, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") != NULL);

    /* Send masked client binary frame containing 48B viz_telemetry_pkt_t */
    viz_frame_t f;
    viz_frame_init(&f);
    f.rms = 211;
    viz_telemetry_pkt_t tpkt;
    viz_proto_pack_telemetry(&tpkt, 99, &f, 0, 1, -20, 125, 0);
    uint8_t ws_frame[2 + 4 + 48];
    uint8_t mask[4] = { 0x37, 0xFA, 0x21, 0x3D };
    ws_frame[0] = 0x82; /* FIN + Binary */
    ws_frame[1] = 0x80 | 48;
    memcpy(ws_frame + 2, mask, 4);
    const uint8_t *raw = (const uint8_t *)&tpkt;
    for (int i = 0; i < 48; i++) ws_frame[6 + i] = raw[i] ^ mask[i & 3];
    assert(send(c4, ws_frame, sizeof(ws_frame), 0) == (ssize_t)sizeof(ws_frame));
    pump_server(&srv, 4);
    assert(g_ws_telem == 1 && g_last_telem.seq == 99 && g_last_telem.frame.rms == 211);

    /* Broadcast upstream viz_ctrl_pkt_t from FM-1 B -> Browser */
    viz_ctrl_pkt_t ctrl;
    viz_proto_pack_ctrl(&ctrl, 5, VIZ_CTRL_KNOB, 2, 180, 0);
    assert(net_server_broadcast_ctrl(&srv, &ctrl));
    uint8_t rx_ws[32];
    ssize_t rn = recv(c4, rx_ws, sizeof(rx_ws), 0);
    assert(rn == 2 + (ssize_t)sizeof(viz_ctrl_pkt_t));
    assert(rx_ws[0] == 0x82 && rx_ws[1] == sizeof(viz_ctrl_pkt_t));
    viz_ctrl_pkt_t rx_ctrl;
    assert(viz_proto_validate_ctrl(rx_ws + 2, sizeof(viz_ctrl_pkt_t), &rx_ctrl));
    assert(rx_ctrl.subtype == VIZ_CTRL_KNOB && rx_ctrl.id == 2 && rx_ctrl.val == 180);

    close(c4);
    net_server_stop(&srv);
}

/* Mock TCP capture ring for bare-metal mini_tcp unit testing */
typedef struct {
    uint8_t  data[128 * 1024];
    uint32_t data_len;
    uint32_t last_seq;
    uint32_t last_ack;
    uint8_t  last_flags;
    uint32_t seg_count;
    bool     drop_next;
} mock_tcp_cap_t;

static bool mock_tcp_tx(void *ctx, uint32_t dst_ip, const uint8_t dst_mac[6],
                        const uint8_t *seg, uint32_t len) {
    (void)dst_ip; (void)dst_mac;
    mock_tcp_cap_t *cap = (mock_tcp_cap_t *)ctx;
    if (len < 20u) return false;
    if (cap->drop_next) {
        cap->drop_next = false;
        return true; /* Simulate wireless packet loss */
    }
    uint32_t hdr = (uint32_t)(seg[12] >> 4) * 4u;
    uint32_t plen = len - hdr;
    cap->last_seq   = ((uint32_t)seg[4] << 24) | ((uint32_t)seg[5] << 16) | ((uint32_t)seg[6] << 8) | seg[7];
    cap->last_ack   = ((uint32_t)seg[8] << 24) | ((uint32_t)seg[9] << 16) | ((uint32_t)seg[10] << 8) | seg[11];
    cap->last_flags = seg[13];
    cap->seg_count++;
    if (plen > 0 && cap->data_len + plen <= sizeof(cap->data)) {
        memcpy(cap->data + cap->data_len, seg + hdr, plen);
        cap->data_len += plen;
    }
    return true;
}

static void feed_client_tcp(mini_tcp_server_t *srv, uint16_t cli_port, uint32_t seq, uint32_t ack,
                            uint8_t flags, const uint8_t *payload, uint32_t plen, uint32_t now_ms) {
    uint8_t seg[20 + 1500];
    assert(plen <= 1500u);
    memset(seg, 0, 20u);
    seg[0] = (uint8_t)(cli_port >> 8); seg[1] = (uint8_t)cli_port;
    seg[2] = 0; seg[3] = 80;
    seg[4] = (uint8_t)(seq >> 24); seg[5] = (uint8_t)(seq >> 16); seg[6] = (uint8_t)(seq >> 8); seg[7] = (uint8_t)seq;
    seg[8] = (uint8_t)(ack >> 24); seg[9] = (uint8_t)(ack >> 16); seg[10] = (uint8_t)(ack >> 8); seg[11] = (uint8_t)ack;
    seg[12] = 0x50u;
    seg[13] = flags;
    seg[14] = 0x20u; seg[15] = 0x00u; /* 8192 window */
    if (payload && plen) memcpy(seg + 20u, payload, plen);
    uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
    mini_tcp_rx(srv, 0xC0A80402u, mac, seg, 20u + plen, now_ms);
}

static void test_mini_tcp_http_ws(void) {
    hal_host_reset();
    g_ws_telem = 0;
    g_wifi_prov_ok = false;

    static mock_tcp_cap_t cap;
    memset(&cap, 0, sizeof(cap));
    static mini_tcp_server_t srv;
    net_server_cb_t cb = {
        .on_telemetry = on_ws_telem,
        .on_wifi_provision = on_wifi_prov
    };
    mini_tcp_init(&srv, 80u, 0xC0A80401u, true, &cb, mock_tcp_tx, &cap);

    /* 1. Full TCP handshake + GET / streaming full gzipped BBS + simulated packet drop & RTO retransmit */
    uint32_t t = 1000u;
    uint32_t cseq = 10000u;
    feed_client_tcp(&srv, 45001u, cseq, 0u, 0x02u, NULL, 0u, t); /* SYN */
    assert((cap.last_flags & 0x12u) == 0x12u); /* SYN|ACK */
    uint32_t srv_seq = cap.last_seq + 1u;
    cseq++;
    feed_client_tcp(&srv, 45001u, cseq, srv_seq, 0x10u, NULL, 0u, t + 10u); /* ACK */

    const char *req = "GET / HTTP/1.1\r\nHost: 192.168.4.1\r\n\r\n";
    cap.drop_next = true; /* Drop the very first HTTP response segment to test RTO retransmit! */
    feed_client_tcp(&srv, 45001u, cseq, srv_seq, 0x18u, (const uint8_t *)req, (uint32_t)strlen(req), t + 20u);
    cseq += (uint32_t)strlen(req);

    /* Advance past 320ms RTO -> server rewinds and retransmits from srv_seq */
    cap.data_len = 0u;
    t += 400u;
    mini_tcp_poll(&srv, t);
    assert(cap.data_len > 0u);

    /* ACK segments + run 4ms TX pacer until server sends FIN */
    int guard = 0;
    while (!(cap.last_flags & 0x01u) && guard++ < 600) {
        t += 5u;
        mini_tcp_poll(&srv, t);
        feed_client_tcp(&srv, 45001u, cseq, srv_seq + cap.data_len, 0x10u, NULL, 0u, t);
    }
    assert((cap.last_flags & 0x01u) != 0u); /* Clean FIN after full BBS transfer */
    assert(srv.bytes_acked >= g_bbs_html_gz_len);
    /* Verify Chrome-style 2-step close (ACK for server FIN, then client FIN|ACK) gets clean ACK, NEVER RST */
    uint32_t fin_ack_seq = srv_seq + cap.data_len + 1u;
    cap.last_flags = 0u;
    feed_client_tcp(&srv, 45001u, cseq, fin_ack_seq, 0x10u, NULL, 0u, t + 5u); /* ACK server FIN -> FIN_WAIT_2 */
    assert((cap.last_flags & 0x04u) == 0u); /* No RST! */
    feed_client_tcp(&srv, 45001u, cseq, fin_ack_seq, 0x11u, NULL, 0u, t + 10u); /* Client FIN|ACK -> clean ACK */
    assert((cap.last_flags & 0x10u) != 0u && (cap.last_flags & 0x04u) == 0u); /* Clean ACK, zero RST! */
    /* Locate body after \r\n\r\n and verify exact gzipped BBS byte-for-byte match */
    const uint8_t *hdr_end = NULL;
    for (uint32_t i = 0; i + 3u < cap.data_len; i++) {
        if (cap.data[i] == '\r' && cap.data[i+1] == '\n' && cap.data[i+2] == '\r' && cap.data[i+3] == '\n') {
            hdr_end = cap.data + i + 4u;
            break;
        }
    }
    assert(hdr_end != NULL);
    uint32_t body_got = cap.data_len - (uint32_t)(hdr_end - cap.data);
    assert(body_got == g_bbs_html_gz_len);
    assert(memcmp(hdr_end, g_bbs_html_gz, g_bbs_html_gz_len) == 0);

    /* 1b. GET /favicon.ico returns fast 204 No Content (never 302 redirect) */
    memset(&cap, 0, sizeof(cap));
    cseq = 15000u;
    feed_client_tcp(&srv, 45003u, cseq, 0u, 0x02u, NULL, 0u, t + 10u);
    srv_seq = cap.last_seq + 1u;
    cseq++;
    feed_client_tcp(&srv, 45003u, cseq, srv_seq, 0x10u, NULL, 0u, t + 15u);
    const char *fav_req = "GET /favicon.ico HTTP/1.1\r\nHost: 192.168.4.1\r\n\r\n";
    feed_client_tcp(&srv, 45003u, cseq, srv_seq, 0x18u, (const uint8_t *)fav_req, (uint32_t)strlen(fav_req), t + 20u);
    cap.data[cap.data_len] = '\0';
    assert(strstr((const char *)cap.data, "204 No Content") != NULL);

    /* 2. WebSocket upgrade + masked binary telemetry RX + control broadcast TX */
    memset(&cap, 0, sizeof(cap));
    cseq = 20000u;
    feed_client_tcp(&srv, 45002u, cseq, 0u, 0x02u, NULL, 0u, t + 10u);
    srv_seq = cap.last_seq + 1u;
    cseq++;
    feed_client_tcp(&srv, 45002u, cseq, srv_seq, 0x10u, NULL, 0u, t + 15u);

    const char *ws_req =
        "GET /ws HTTP/1.1\r\nHost: 192.168.4.1\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
        "Sec-WebSocket-Version: 13\r\n\r\n";
    feed_client_tcp(&srv, 45002u, cseq, srv_seq, 0x18u, (const uint8_t *)ws_req, (uint32_t)strlen(ws_req), t + 20u);
    cseq += (uint32_t)strlen(ws_req);
    cap.data[cap.data_len] = '\0';
    assert(strstr((const char *)cap.data, "101 Switching Protocols") != NULL);
    assert(strstr((const char *)cap.data, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") != NULL);
    assert(mini_tcp_ws_client_count(&srv) == 1u);
    /* Regression: polling with a 1ms-stale timestamp must NEVER underflow & drop an active WS */
    mini_tcp_poll(&srv, t + 19u);
    assert(mini_tcp_ws_client_count(&srv) == 1u);
    uint32_t ws_ack = srv_seq + cap.data_len;

    /* Send masked binary telemetry frame */
    viz_frame_t f;
    viz_frame_init(&f);
    f.rms = 199;
    viz_telemetry_pkt_t tpkt;
    viz_proto_pack_telemetry(&tpkt, 123, &f, 0, 1, -18, 126, 0);
    uint8_t ws_frame[2 + 4 + 48];
    uint8_t mask[4] = { 0x12, 0x34, 0x56, 0x78 };
    ws_frame[0] = 0x82; ws_frame[1] = 0x80 | 48;
    memcpy(ws_frame + 2, mask, 4);
    const uint8_t *raw = (const uint8_t *)&tpkt;
    for (int i = 0; i < 48; i++) ws_frame[6 + i] = raw[i] ^ mask[i & 3];
    feed_client_tcp(&srv, 45002u, cseq, ws_ack, 0x18u, ws_frame, sizeof(ws_frame), t + 30u);
    cseq += sizeof(ws_frame);
    assert(g_ws_telem == 1 && g_last_telem.seq == 123 && g_last_telem.frame.rms == 199);

    /* Broadcast upstream control packet -> unmasked server WS frame */
    cap.data_len = 0u;
    viz_ctrl_pkt_t ctrl;
    viz_proto_pack_ctrl(&ctrl, 9, VIZ_CTRL_SCENE, 0, 4, 0);
    assert(mini_tcp_broadcast_ctrl(&srv, &ctrl, t + 40u));
    assert(cap.data_len == 2u + sizeof(viz_ctrl_pkt_t));
    assert(cap.data[0] == 0x82u && cap.data[1] == sizeof(viz_ctrl_pkt_t));
    viz_ctrl_pkt_t rx_ctrl;
    assert(viz_proto_validate_ctrl(cap.data + 2u, sizeof(viz_ctrl_pkt_t), &rx_ctrl));
    assert(rx_ctrl.subtype == VIZ_CTRL_SCENE && rx_ctrl.val == 4u);
}

int main(void) {
    test_flash_store();
    test_qr_code();
    test_wifi_manager_and_dns();
    test_http_ws_server();
    test_mini_tcp_http_ws();
    printf("PASS: Milestone 3 test suite (flash store, QR code, Wi-Fi STA/SoftAP, mDNS/DNS, HTTP/WS server, bare-metal mini_tcp)\n");
    return 0;
}
