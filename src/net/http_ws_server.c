#define _POSIX_C_SOURCE 200809L
#include "http_ws_server.h"
#include "bbs_assets.h"
#include "../hal/hal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- Minimal RFC 3174 SHA-1 + Base64 for RFC 6455 WebSocket Handshake ---------- */
static inline uint32_t rol32(uint32_t v, int bits) {
    return (v << bits) | (v >> (32 - bits));
}

static void sha1_hash(const uint8_t *msg, size_t len, uint8_t digest[20]) {
    uint32_t h0 = 0x67452301u, h1 = 0xEFCDAB89u, h2 = 0x98BADCFEu, h3 = 0x10325476u, h4 = 0xC3D2E1F0u;
    uint8_t buf[128];
    memset(buf, 0, sizeof(buf));
    if (len > 119u) len = 119u; /* WebSocket key + GUID is always 60 bytes */
    memcpy(buf, msg, len);
    buf[len] = 0x80u;
    size_t blocks = (len + 9u <= 64u) ? 1u : 2u;
    uint64_t bitlen = (uint64_t)len * 8u;
    size_t end = blocks * 64u;
    for (int i = 0; i < 8; i++) buf[end - 1u - (size_t)i] = (uint8_t)(bitlen >> (i * 8));

    for (size_t b = 0; b < blocks; b++) {
        uint32_t w[80];
        const uint8_t *p = buf + b * 64u;
        for (int i = 0; i < 16; i++) {
            w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
                   ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
        }
        for (int i = 16; i < 80; i++) {
            w[i] = rol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        uint32_t a = h0, bb = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20)      { f = (bb & c) | ((~bb) & d); k = 0x5A827999u; }
            else if (i < 40) { f = bb ^ c ^ d;             k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (bb & c) | (bb & d) | (c & d); k = 0x8F1BBCDCu; }
            else             { f = bb ^ c ^ d;             k = 0xCA62C1D6u; }
            uint32_t tmp = rol32(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol32(bb, 30); bb = a; a = tmp;
        }
        h0 += a; h1 += bb; h2 += c; h3 += d; h4 += e;
    }

    uint32_t hs[5] = { h0, h1, h2, h3, h4 };
    for (int i = 0; i < 5; i++) {
        digest[i * 4 + 0] = (uint8_t)(hs[i] >> 24);
        digest[i * 4 + 1] = (uint8_t)(hs[i] >> 16);
        digest[i * 4 + 2] = (uint8_t)(hs[i] >> 8);
        digest[i * 4 + 3] = (uint8_t)(hs[i]);
    }
}

static void base64_encode20(const uint8_t in[20], char out[32]) {
    static const char k_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t o = 0;
    for (size_t i = 0; i < 20u; i += 3u) {
        uint32_t v = ((uint32_t)in[i] << 16) |
                     ((i + 1u < 20u ? (uint32_t)in[i + 1u] : 0u) << 8) |
                     (i + 2u < 20u ? (uint32_t)in[i + 2u] : 0u);
        out[o++] = k_b64[(v >> 18) & 63u];
        out[o++] = k_b64[(v >> 12) & 63u];
        out[o++] = (i + 1u < 20u) ? k_b64[(v >> 6) & 63u] : '=';
        out[o++] = (i + 2u < 20u) ? k_b64[v & 63u] : '=';
    }
    out[o] = '\0';
}

void ws_compute_accept_key(const char *client_key, char accept_out[32]) {
    static const char k_guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    char combo[96];
    snprintf(combo, sizeof(combo), "%s%s", client_key ? client_key : "", k_guid);
    uint8_t sha[20];
    sha1_hash((const uint8_t *)combo, strlen(combo), sha);
    base64_encode20(sha, accept_out);
}

#ifdef FM1_TARGET_FM1_BAREMETAL
/* Bare-metal FM-1 hooks implemented in src/platform/fm1/vizard_fm1.c via mini_tcp + wifi_ip */
extern bool fm1_wifi_net_start(uint16_t port, bool captive_portal, const net_server_cb_t *cb);
extern void fm1_wifi_net_stop(void);
extern void fm1_wifi_net_poll(void);
extern bool fm1_wifi_net_broadcast_ctrl(const viz_ctrl_pkt_t *evt);
extern bool fm1_wifi_net_broadcast_telemetry(const viz_telemetry_pkt_t *pkt);
extern uint8_t fm1_wifi_net_ws_client_count(void);

bool net_server_start(net_server_t *srv, uint16_t port, bool captive_portal, const net_server_cb_t *cb) {
    if (!srv) return false;
    memset(srv, 0, sizeof(*srv));
    srv->listen_fd = -1;
    srv->port = port ? port : 80u;
    srv->captive_portal = captive_portal;
    if (cb) srv->cb = *cb;
    srv->running = fm1_wifi_net_start(srv->port, captive_portal, cb);
    return srv->running;
}
void net_server_stop(net_server_t *srv) {
    fm1_wifi_net_stop();
    if (srv) srv->running = false;
}
void net_server_poll(net_server_t *srv, uint32_t timeout_ms) {
    (void)timeout_ms;
    if (srv && srv->running) fm1_wifi_net_poll();
}
bool net_server_broadcast_ctrl(net_server_t *srv, const viz_ctrl_pkt_t *evt) {
    if (!srv || !srv->running) return false;
    return fm1_wifi_net_broadcast_ctrl(evt);
}
bool net_server_broadcast_telemetry(net_server_t *srv, const viz_telemetry_pkt_t *pkt) {
    if (!srv || !srv->running) return false;
    return fm1_wifi_net_broadcast_telemetry(pkt);
}
uint8_t net_server_ws_client_count(const net_server_t *srv) {
    if (!srv || !srv->running) return 0u;
    return fm1_wifi_net_ws_client_count();
}
#else

#ifdef FM1_TARGET_WL82
#include "lwip/sockets.h"
#include "lwip/inet.h"
#else
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#endif

#ifdef FM1_TARGET_HOST
#include "../platform/host/hal_host.h"
#include "../platform/host/sim_page.h"
#endif

/* ---------- Socket Helpers ---------- */
static void close_fd(int fd) {
    if (fd >= 0) {
#ifdef FM1_TARGET_WL82
        lwip_close(fd);
#else
        close(fd);
#endif
    }
}

static bool send_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    size_t sent = 0;
#ifdef MSG_NOSIGNAL
    const int flags = MSG_NOSIGNAL;
#else
    const int flags = 0;
#endif
    while (sent < len) {
        ssize_t n = send(fd, p + sent, len - sent, flags);
        if (n < 0) {
#ifndef FM1_TARGET_WL82
            if (errno == EINTR) continue;
#endif
            return false;
        }
        if (n == 0) return false;
        sent += (size_t)n;
    }
    return true;
}

#ifdef FM1_TARGET_HOST
static bool parse_query_int(const char *qs, const char *key, int *out) {
    if (!qs || !key || !out) return false;
    size_t klen = strlen(key);
    const char *p = qs;
    while (*p && *p != ' ' && *p != '\r' && *p != '\n') {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            *out = atoi(p + klen + 1);
            return true;
        }
        while (*p && *p != '&' && *p != ' ' && *p != '\r' && *p != '\n') p++;
        if (*p == '&') p++;
    }
    return false;
}

static void apply_sim_input_query(const char *q) {
    if (!q) return;
    hal_host_state_t *hs = hal_host_state();
    int idx = 0, val = 0;
    if (parse_query_int(q, "enc", &idx) && parse_query_int(q, "d", &val)) {
        if (idx >= 0 && idx < FM1_NUM_ENCODERS) {
            int next = (int)hs->next_input.encoder_delta[idx] + val;
            if (next > 127) next = 127;
            if (next < -127) next = -127;
            hs->next_input.encoder_delta[idx] = (int8_t)next;
        }
    }
    if (parse_query_int(q, "btn", &idx) && parse_query_int(q, "v", &val)) {
        if (idx >= 0 && idx < FM1_NUM_BUTTONS) {
            if (val) hs->next_input.buttons_state |= (uint16_t)(1u << idx);
            else     hs->next_input.buttons_state &= (uint16_t)~(1u << idx);
        }
    }
    if (parse_query_int(q, "key", &idx) && parse_query_int(q, "v", &val)) {
        if (idx >= 0 && idx < FM1_NUM_KEYS) {
            if (val) hs->next_input.keys_state |= (1u << idx);
            else     hs->next_input.keys_state &= ~(1u << idx);
        }
    }
    if (parse_query_int(q, "pot", &val)) {
        if (val < 0) val = 0;
        if (val > 255) val = 255;
        hs->next_input.master_pot = (uint8_t)val;
    }
    if (parse_query_int(q, "reboot", &val) && val) {
        hs->replay_splash_req = true;
    }
}

static void fill_sim_meta(uint8_t meta[48], const hal_host_state_t *hs) {
    memset(meta, 0, 48);
    meta[0] = hs->display_brightness;
    meta[1] = hs->battery_pct;
    meta[2] = (uint8_t)hs->wifi_state;
    meta[3] = hs->dac_active ? 1u : 0u;
    for (size_t i = 0; i < FM1_NUM_BUTTONS; i++) meta[4u + i] = (uint8_t)hs->button_leds[i];
    for (size_t i = 0; i < FM1_NUM_KEYS; i++)    meta[18u + i] = hs->key_leds[i];
    meta[45] = hs->next_input.master_pot;
}

static bool send_sim_ws_frame(int fd) {
    hal_host_state_t *hs = hal_host_state();
    uint8_t meta[48];
    fill_sim_meta(meta, hs);
    uint64_t total = (uint64_t)(sizeof(meta) + sizeof(hs->framebuffer));
    uint8_t hdr[10];
    hdr[0] = 0x82u; /* FIN + Binary */
    hdr[1] = 127u;  /* 64-bit extended length (115248 > 65535) */
    for (int i = 0; i < 8; i++) hdr[2 + i] = (uint8_t)(total >> ((7 - i) * 8));
    return send_all(fd, hdr, sizeof(hdr)) &&
           send_all(fd, meta, sizeof(meta)) &&
           send_all(fd, hs->framebuffer, sizeof(hs->framebuffer));
}
#endif

static void drop_client(net_client_t *c) {
    if (c->fd >= 0) close_fd(c->fd);
    c->fd = -1;
    c->is_ws = false;
#ifdef FM1_TARGET_HOST
    c->is_sim_ws = false;
#endif
    c->rx_len = 0;
}

static bool extract_json_field(const char *json, const char *key, char *out, size_t cap) {
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return false;
    p = strchr(p + strlen(pat), ':');
    if (!p) return false;
    p = strchr(p, '"');
    if (!p) return false;
    p++;
    size_t o = 0;
    while (*p && *p != '"' && o + 1u < cap) {
        if (*p == '\\' && p[1]) p++;
        out[o++] = *p++;
    }
    out[o] = '\0';
    return true;
}

static void dispatch_ws_payload(net_server_t *srv, const uint8_t *raw, size_t len) {
    if (len < 4u || raw[0] != VIZ_PKT_MAGIC_0 || raw[1] != VIZ_PKT_MAGIC_1 ||
        raw[2] != VIZ_PKT_VERSION) {
        return;
    }
    srv->ws_rx_frames++;
    switch ((viz_pkt_type_t)raw[3]) {
    case VIZ_PKT_TELEMETRY: {
        viz_telemetry_pkt_t pkt;
        if (viz_proto_validate_telemetry(raw, len, &pkt) && srv->cb.on_telemetry) {
            srv->cb.on_telemetry(&pkt, srv->cb.ctx);
        }
        break;
    }
    case VIZ_PKT_PRESET_PUSH: {
        viz_user_preset_t p;
        if (viz_proto_validate_preset(raw, len, &p) && srv->cb.on_preset_push) {
            srv->cb.on_preset_push(&p, srv->cb.ctx);
        }
        break;
    }
    case VIZ_PKT_PREVIEW_FRAME:
        if (srv->cb.on_preview_frame) srv->cb.on_preview_frame(raw, len, srv->cb.ctx);
        break;
    case VIZ_PKT_REC_STATE:
        if (len >= 6u && srv->cb.on_rec_state) {
            srv->cb.on_rec_state(raw[4], (int8_t)raw[5], srv->cb.ctx);
        }
        break;
    default:
        break;
    }
}

static void handle_ws_frames(net_server_t *srv, net_client_t *c) {
    while (c->rx_len >= 2u) {
        uint8_t b0 = c->rx_buf[0];
        uint8_t b1 = c->rx_buf[1];
        uint8_t opcode = b0 & 0x0Fu;
        bool masked = (b1 & 0x80u) != 0;
        size_t plen = b1 & 0x7Fu;
        size_t hdr = 2u;

        if (plen == 126u) {
            if (c->rx_len < 4u) return;
            plen = ((size_t)c->rx_buf[2] << 8) | c->rx_buf[3];
            hdr = 4u;
        } else if (plen == 127u) {
            drop_client(c);
            return;
        }
        if (masked) hdr += 4u;
        if (hdr + plen > NET_RX_BUF_SIZE) {
            drop_client(c);
            return;
        }
        if (c->rx_len < hdr + plen) return;

        uint8_t *payload = c->rx_buf + hdr;
        if (masked) {
            const uint8_t *mask = c->rx_buf + hdr - 4u;
            for (size_t i = 0; i < plen; i++) payload[i] ^= mask[i & 3u];
        }

        if (opcode == 0x8u) { /* Close */
            drop_client(c);
            return;
        } else if (opcode == 0x9u) { /* Ping -> Pong */
            uint8_t pong[2] = { 0x8Au, 0x00u };
            send_all(c->fd, pong, 2);
        } else if (opcode == 0x2u || opcode == 0x1u) { /* Binary or Text */
#ifdef FM1_TARGET_HOST
            if (c->is_sim_ws) {
                if (plen == 1u && payload[0] == 'F') {
                    if (!send_sim_ws_frame(c->fd)) {
                        drop_client(c);
                        return;
                    }
                } else if (plen > 0u) {
                    char qbuf[128];
                    size_t ql = (plen < sizeof(qbuf) - 1u) ? plen : (sizeof(qbuf) - 1u);
                    memcpy(qbuf, payload, ql);
                    qbuf[ql] = '\0';
                    apply_sim_input_query(qbuf);
                }
            } else
#endif
            dispatch_ws_payload(srv, payload, plen);
        }

        size_t consumed = hdr + plen;
        if (consumed < c->rx_len) {
            memmove(c->rx_buf, c->rx_buf + consumed, c->rx_len - consumed);
        }
        c->rx_len -= consumed;
    }
}

static void handle_http_request(net_server_t *srv, net_client_t *c) {
    c->rx_buf[c->rx_len] = '\0';
    const char *req = (const char *)c->rx_buf;
    const char *hdr_end = strstr(req, "\r\n\r\n");
    if (!hdr_end) return;

    srv->http_requests++;

    /* Check RFC 6455 WebSocket Upgrade on /ws (or host-only /ws-sim) */
    bool is_bbs_ws = (strncmp(req, "GET /ws ", 8) == 0 || strncmp(req, "GET /ws?", 8) == 0);
#ifdef FM1_TARGET_HOST
    bool is_sim_ws = (strncmp(req, "GET /ws-sim", 11) == 0);
#else
    bool is_sim_ws = false;
#endif
    if ((is_bbs_ws || is_sim_ws) && strstr(req, "Sec-WebSocket-Key:")) {
        const char *k = strstr(req, "Sec-WebSocket-Key:") + 18;
        while (*k == ' ') k++;
        char key[64];
        size_t kl = 0;
        while (k[kl] && k[kl] != '\r' && k[kl] != '\n' && kl + 1u < sizeof(key)) {
            key[kl] = k[kl];
            kl++;
        }
        key[kl] = '\0';
        char accept[32];
        ws_compute_accept_key(key, accept);

        char resp[256];
        int rlen = snprintf(resp, sizeof(resp),
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Accept: %s\r\n\r\n", accept);
        if (!send_all(c->fd, resp, (size_t)rlen)) {
            drop_client(c);
            return;
        }
        c->is_ws = true;
#ifdef FM1_TARGET_HOST
        c->is_sim_ws = is_sim_ws;
#endif

        size_t consumed = (size_t)((hdr_end + 4) - req);
        if (consumed < c->rx_len) {
            memmove(c->rx_buf, c->rx_buf + consumed, c->rx_len - consumed);
        }
        c->rx_len -= consumed;
        if (c->rx_len > 0) handle_ws_frames(srv, c);
        return;
    }

    /* Serve gzipped BBS single-page app on GET /, GET /?..., or GET /index.html */
    if (strncmp(req, "GET / ", 6) == 0 || strncmp(req, "GET /?", 6) == 0 ||
        strncmp(req, "GET /index.html", 15) == 0) {
        char hdr[256];
        int hlen = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/html; charset=utf-8\r\n"
            "Content-Encoding: gzip\r\n"
            "Content-Length: %zu\r\n"
            "Cache-Control: no-cache\r\n"
            "Connection: close\r\n\r\n", g_bbs_html_gz_len);
        send_all(c->fd, hdr, (size_t)hlen);
        send_all(c->fd, g_bbs_html_gz, g_bbs_html_gz_len);
        drop_client(c);
        return;
    }

    /* Convenience shortcut: GET /docs redirects straight into BBS User Guide */
    if (strncmp(req, "GET /docs", 9) == 0) {
        const char *redir =
            "HTTP/1.1 302 Found\r\n"
            "Location: /?docs=1\r\n"
            "Content-Length: 0\r\n"
            "Connection: close\r\n\r\n";
        send_all(c->fd, redir, strlen(redir));
        drop_client(c);
        return;
    }

#ifdef FM1_TARGET_HOST
    /* Host-only Virtual FM-1 Hardware Bench (/sim, /bench, /api/sim/frame, /api/sim/input) */
    if (strncmp(req, "GET /sim ", 9) == 0 || strncmp(req, "GET /sim?", 9) == 0) {
        size_t blen = sizeof(g_sim_page_html) - 1u;
        char hdr[256];
        int hlen = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
            "Content-Length: %zu\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n", blen);
        send_all(c->fd, hdr, (size_t)hlen);
        send_all(c->fd, g_sim_page_html, blen);
        drop_client(c);
        return;
    }
    if (strncmp(req, "GET /bench ", 11) == 0 || strncmp(req, "GET /bench?", 11) == 0) {
        size_t blen = sizeof(g_sim_bench_html) - 1u;
        char hdr[256];
        int hlen = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
            "Content-Length: %zu\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n", blen);
        send_all(c->fd, hdr, (size_t)hlen);
        send_all(c->fd, g_sim_bench_html, blen);
        drop_client(c);
        return;
    }
    if (strncmp(req, "GET /api/sim/frame", 18) == 0) {
        hal_host_state_t *hs = hal_host_state();
        uint8_t meta[48];
        fill_sim_meta(meta, hs);
        size_t total = sizeof(meta) + sizeof(hs->framebuffer);
        char hdr[256];
        int hlen = snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
            "Content-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", total);
        send_all(c->fd, hdr, (size_t)hlen);
        send_all(c->fd, meta, sizeof(meta));
        send_all(c->fd, hs->framebuffer, sizeof(hs->framebuffer));
        drop_client(c);
        return;
    }
    if (strncmp(req, "POST /api/sim/input", 19) == 0) {
        const char *q = strchr(req, '?');
        if (q) apply_sim_input_query(q + 1);
        const char *ok = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 11\r\nConnection: close\r\n\r\n{\"ok\":true}";
        send_all(c->fd, ok, strlen(ok));
        drop_client(c);
        return;
    }
#endif

    /* GET /api/status */
    if (strncmp(req, "GET /api/status", 15) == 0) {
        char body[256];
        if (srv->cb.on_get_status_json) {
            srv->cb.on_get_status_json(body, sizeof(body), srv->cb.ctx);
        } else {
            snprintf(body, sizeof(body), "{\"product\":\"%s\",\"ok\":true}", FM1_VIZ_PRODUCT_STRING);
        }
        char resp[512];
        int rlen = snprintf(resp, sizeof(resp),
            "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
            strlen(body), body);
        send_all(c->fd, resp, (size_t)rlen);
        drop_client(c);
        return;
    }

    /* POST /api/wifi -> Save STA credentials to flash */
    if (strncmp(req, "POST /api/wifi", 14) == 0) {
        const char *body = hdr_end + 4;
        char ssid[33] = {0}, pass[65] = {0};
        bool ok = false;
        if (extract_json_field(body, "ssid", ssid, sizeof(ssid))) {
            extract_json_field(body, "pass", pass, sizeof(pass));
            if (srv->cb.on_wifi_provision) {
                ok = srv->cb.on_wifi_provision(ssid, pass, srv->cb.ctx);
            }
        }
        const char *resp = ok
            ? "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 11\r\nConnection: close\r\n\r\n{\"ok\":true}"
            : "HTTP/1.1 400 Bad Request\r\nContent-Type: application/json\r\nContent-Length: 12\r\nConnection: close\r\n\r\n{\"ok\":false}";
        send_all(c->fd, resp, strlen(resp));
        drop_client(c);
        return;
    }

    /* Captive portal OS probes (Android, iOS, Windows) -> redirect to BBS */
    if (srv->captive_portal &&
        (strstr(req, "/generate_204") || strstr(req, "/hotspot-detect") ||
         strstr(req, "/ncsi.txt") || strstr(req, "/connecttest.txt"))) {
        char resp[256];
        int rlen = snprintf(resp, sizeof(resp),
            "HTTP/1.1 302 Found\r\nLocation: http://%s/\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
            FM1_VIZ_SOFTAP_IP);
        send_all(c->fd, resp, (size_t)rlen);
        drop_client(c);
        return;
    }

    const char *nf = "HTTP/1.1 404 Not Found\r\nContent-Length: 9\r\nConnection: close\r\n\r\nNot Found";
    send_all(c->fd, nf, strlen(nf));
    drop_client(c);
}

bool net_server_start(net_server_t *srv, uint16_t port, bool captive_portal, const net_server_cb_t *cb) {
    if (!srv) return false;
    memset(srv, 0, sizeof(*srv));
    srv->listen_fd = -1;
    for (size_t i = 0; i < NET_MAX_WS_CLIENTS; i++) srv->clients[i].fd = -1;
    if (cb) srv->cb = *cb;
    srv->captive_portal = captive_portal;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

#ifdef FM1_TARGET_HOST
    const int backlog = 16;
#else
    const int backlog = 4;
#endif
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(fd, backlog) < 0) {
        close_fd(fd);
        return false;
    }

    /* Read back actual port (supports port=0 ephemeral bind for tests) */
    socklen_t alen = sizeof(addr);
    if (getsockname(fd, (struct sockaddr *)&addr, &alen) == 0) {
        srv->port = ntohs(addr.sin_port);
    } else {
        srv->port = port;
    }

    srv->listen_fd = fd;
    srv->running = true;
    return true;
}

void net_server_stop(net_server_t *srv) {
    if (!srv) return;
    for (size_t i = 0; i < NET_MAX_WS_CLIENTS; i++) drop_client(&srv->clients[i]);
    close_fd(srv->listen_fd);
    srv->listen_fd = -1;
    srv->running = false;
}

void net_server_poll(net_server_t *srv, uint32_t timeout_ms) {
    if (!srv || !srv->running || srv->listen_fd < 0) return;

    for (int iter = 0; iter < 16; iter++) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(srv->listen_fd, &rfds);
        int maxfd = srv->listen_fd;

        for (size_t i = 0; i < NET_MAX_WS_CLIENTS; i++) {
            if (srv->clients[i].fd >= 0) {
                FD_SET(srv->clients[i].fd, &rfds);
                if (srv->clients[i].fd > maxfd) maxfd = srv->clients[i].fd;
            }
        }

        uint32_t wait = (iter == 0) ? timeout_ms : 0u;
        struct timeval tv;
        tv.tv_sec = (long)(wait / 1000u);
        tv.tv_usec = (long)((wait % 1000u) * 1000u);

        int ready = select(maxfd + 1, &rfds, NULL, NULL, &tv);
        if (ready <= 0) return;

        if (FD_ISSET(srv->listen_fd, &rfds)) {
            int cfd = accept(srv->listen_fd, NULL, NULL);
            if (cfd >= 0) {
#ifndef FM1_TARGET_WL82
                int one = 1;
                setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#endif
                bool placed = false;
                for (size_t i = 0; i < NET_MAX_WS_CLIENTS; i++) {
                    if (srv->clients[i].fd < 0) {
                        srv->clients[i].fd = cfd;
                        srv->clients[i].is_ws = false;
#ifdef FM1_TARGET_HOST
                        srv->clients[i].is_sim_ws = false;
#endif
                        srv->clients[i].rx_len = 0;
                        placed = true;
                        break;
                    }
                }
                if (!placed) close_fd(cfd);
            }
        }

        for (size_t i = 0; i < NET_MAX_WS_CLIENTS; i++) {
            net_client_t *c = &srv->clients[i];
            if (c->fd >= 0 && FD_ISSET(c->fd, &rfds)) {
                size_t avail = NET_RX_BUF_SIZE - 1u - c->rx_len;
                if (avail == 0) {
                    drop_client(c);
                    continue;
                }
                ssize_t n = recv(c->fd, c->rx_buf + c->rx_len, avail, 0);
                if (n <= 0) {
                    drop_client(c);
                    continue;
                }
                c->rx_len += (size_t)n;
                if (c->is_ws) handle_ws_frames(srv, c);
                else          handle_http_request(srv, c);
            }
        }
    }
}

static bool net_server_broadcast_bin(net_server_t *srv, const uint8_t *data, size_t len) {
    if (!srv || !srv->running || !data || len == 0u || len > 125u) return false;
    uint8_t frame[2 + 125];
    frame[0] = 0x82u; /* FIN + Binary opcode */
    frame[1] = (uint8_t)len;
    memcpy(frame + 2, data, len);

    bool sent_any = false;
    for (size_t i = 0; i < NET_MAX_WS_CLIENTS; i++) {
        if (srv->clients[i].fd >= 0 && srv->clients[i].is_ws
#ifdef FM1_TARGET_HOST
            && !srv->clients[i].is_sim_ws
#endif
        ) {
            if (send_all(srv->clients[i].fd, frame, 2u + len)) {
                srv->ws_tx_frames++;
                sent_any = true;
            } else {
                drop_client(&srv->clients[i]);
            }
        }
    }
    return sent_any;
}

bool net_server_broadcast_ctrl(net_server_t *srv, const viz_ctrl_pkt_t *evt) {
    if (!evt) return false;
    return net_server_broadcast_bin(srv, (const uint8_t *)evt, sizeof(*evt));
}

bool net_server_broadcast_telemetry(net_server_t *srv, const viz_telemetry_pkt_t *pkt) {
    if (!pkt) return false;
    return net_server_broadcast_bin(srv, (const uint8_t *)pkt, sizeof(*pkt));
}

uint8_t net_server_ws_client_count(const net_server_t *srv) {
    if (!srv || !srv->running) return 0u;
    uint8_t n = 0u;
    for (size_t i = 0; i < NET_MAX_WS_CLIENTS; i++) {
        if (srv->clients[i].fd >= 0 && srv->clients[i].is_ws
#ifdef FM1_TARGET_HOST
            && !srv->clients[i].is_sim_ws
#endif
        ) {
            n++;
        }
    }
    return n;
}
#endif /* FM1_TARGET_FM1_BAREMETAL */
