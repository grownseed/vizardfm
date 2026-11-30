#ifndef FM1_MINI_TCP_H
#define FM1_MINI_TCP_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "http_ws_server.h"

#define MINI_TCP_MAX_CONNS   8u
#define MINI_TCP_MSS         504u
#define MINI_TCP_RX_CAP      3072u
#define MINI_TCP_HDR_CAP     384u
#define MINI_TCP_WS_TX_CAP   512u

typedef enum {
    MINI_TCP_CLOSED = 0,
    MINI_TCP_SYN_RCVD,
    MINI_TCP_ESTABLISHED,
    MINI_TCP_FIN_WAIT_1,
    MINI_TCP_FIN_WAIT_2,
    MINI_TCP_LAST_ACK
} mini_tcp_state_t;

typedef struct {
    mini_tcp_state_t state;
    uint32_t         peer_ip;        /* host byte order */
    uint16_t         peer_port;      /* host byte order */
    uint8_t          peer_mac[6];

    uint32_t         snd_una;
    uint32_t         snd_nxt;
    uint32_t         rcv_nxt;
    uint16_t         peer_wnd;

    uint32_t         last_tx_ms;
    uint32_t         rto_start_ms;
    uint32_t         last_rx_ms;
    uint8_t          retries;
    uint8_t          dup_acks;

    bool             is_ws;
    bool             close_after_tx;
    bool             fin_sent;

    /* HTTP response streaming: hdr_buf[0..hdr_len) followed by body_ptr[0..body_len) (zero-copy XIP) */
    uint32_t         stream_base_seq;
    char             hdr_buf[MINI_TCP_HDR_CAP];
    uint32_t         hdr_len;
    const uint8_t   *body_ptr;
    uint32_t         body_len;

    /* Outgoing WebSocket server frame buffer (unmasked frames waiting for ACK) */
    uint8_t          ws_tx[MINI_TCP_WS_TX_CAP];
    uint16_t         ws_tx_len;
    uint32_t         ws_tx_base_seq;

    /* Incoming TCP/HTTP/WS payload reassembly */
    uint8_t          rx_buf[MINI_TCP_RX_CAP];
    uint16_t         rx_len;
} mini_tcp_conn_t;

typedef bool (*mini_tcp_tx_fn)(void *ctx, uint32_t dst_ip, const uint8_t dst_mac[6],
                               const uint8_t *tcp_seg, uint32_t tcp_len);

typedef struct {
    bool             running;
    uint16_t         listen_port;
    uint32_t         local_ip;       /* host byte order */
    bool             captive_portal;
    net_server_cb_t  cb;
    mini_tcp_tx_fn   tx_fn;
    void            *tx_ctx;
    mini_tcp_conn_t  conns[MINI_TCP_MAX_CONNS];
    uint32_t         iss_seed;
    uint32_t         rx_segs;
    uint32_t         tx_segs;
    uint32_t         http_reqs;
    uint32_t         bytes_acked;
} mini_tcp_server_t;

void mini_tcp_init(mini_tcp_server_t *srv,
                   uint16_t listen_port,
                   uint32_t local_ip,
                   bool captive_portal,
                   const net_server_cb_t *cb,
                   mini_tcp_tx_fn tx_fn,
                   void *tx_ctx);

void mini_tcp_set_local_ip(mini_tcp_server_t *srv, uint32_t local_ip);
void mini_tcp_stop(mini_tcp_server_t *srv);

/* Feed an incoming IPv4 TCP segment (without IP header) addressed to local_ip */
void mini_tcp_rx(mini_tcp_server_t *srv,
                 uint32_t src_ip,
                 const uint8_t src_mac[6],
                 const uint8_t *tcp,
                 uint32_t tcp_len,
                 uint32_t now_ms);

/* Periodic retransmit / idle timeout tick */
void mini_tcp_poll(mini_tcp_server_t *srv, uint32_t now_ms);

/* Broadcast a binary WebSocket packet (<=125 B) to all connected WS clients */
bool mini_tcp_broadcast_bin(mini_tcp_server_t *srv, const uint8_t *data, uint16_t len, uint32_t now_ms);

/* Broadcast a binary WebSocket control packet (viz_ctrl_pkt_t) to all connected WS clients */
bool mini_tcp_broadcast_ctrl(mini_tcp_server_t *srv, const viz_ctrl_pkt_t *evt, uint32_t now_ms);

/* Count currently connected WebSocket clients */
uint8_t mini_tcp_ws_client_count(const mini_tcp_server_t *srv);

/* True while an HTTP response body > 1 KB is actively streaming (lets main loop prioritize Wi-Fi) */
bool mini_tcp_is_streaming(const mini_tcp_server_t *srv);

/* 802.11 power-save helpers: check if client MAC has pending TX bytes (for beacon TIM) and poke on wakeup */
bool mini_tcp_has_pending_mac(const mini_tcp_server_t *srv, const uint8_t mac[6]);
void mini_tcp_poke_mac(mini_tcp_server_t *srv, const uint8_t mac[6], uint32_t now_ms);

#endif /* FM1_MINI_TCP_H */
