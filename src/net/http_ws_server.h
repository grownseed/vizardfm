#ifndef FM1_HTTP_WS_SERVER_H
#define FM1_HTTP_WS_SERVER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/viz_frame.h"
#include "../core/protocol.h"

/*
 * Lightweight Single-Threaded HTTP + RFC 6455 WebSocket + Captive Portal Server
 * Portable across JieLi wl82 lwIP sockets and Linux POSIX sockets.
 * Serves gzipped BBS app directly from XIP flash (Content-Encoding: gzip).
 */

#ifdef FM1_TARGET_HOST
#define NET_MAX_WS_CLIENTS  32u
#else
#define NET_MAX_WS_CLIENTS  2u
#endif
#define NET_RX_BUF_SIZE     8192u

typedef struct {
    void (*on_telemetry)(const viz_telemetry_pkt_t *pkt, void *ctx);
    void (*on_preset_push)(const viz_user_preset_t *preset, void *ctx);
    void (*on_preview_frame)(const uint8_t *raw_pkt, size_t len, void *ctx);
    void (*on_rec_state)(uint8_t rec_state, int8_t threshold_db, void *ctx);
    bool (*on_wifi_provision)(const char *ssid, const char *pass, void *ctx);
    void (*on_get_status_json)(char *buf, size_t cap, void *ctx);
    void *ctx;
} net_server_cb_t;

typedef struct {
    int      fd;
    bool     is_ws;
#ifdef FM1_TARGET_HOST
    bool     is_sim_ws;
#endif
    size_t   rx_len;
    uint8_t  rx_buf[NET_RX_BUF_SIZE];
} net_client_t;

typedef struct {
    int             listen_fd;
    uint16_t        port;
    bool            running;
    bool            captive_portal;
    net_client_t    clients[NET_MAX_WS_CLIENTS];
    net_server_cb_t cb;
    uint32_t        http_requests;
    uint32_t        ws_rx_frames;
    uint32_t        ws_tx_frames;
} net_server_t;

bool net_server_start(net_server_t *srv, uint16_t port, bool captive_portal, const net_server_cb_t *cb);
void net_server_stop(net_server_t *srv);
void net_server_poll(net_server_t *srv, uint32_t timeout_ms);
bool net_server_broadcast_ctrl(net_server_t *srv, const viz_ctrl_pkt_t *evt);
bool net_server_broadcast_telemetry(net_server_t *srv, const viz_telemetry_pkt_t *pkt);
uint8_t net_server_ws_client_count(const net_server_t *srv);

/* RFC 6455 WebSocket Sec-WebSocket-Accept helper (exposed for direct unit tests) */
void ws_compute_accept_key(const char *client_key, char accept_out[32]);

#endif /* FM1_HTTP_WS_SERVER_H */
