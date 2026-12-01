#include "protocol.h"
#include <string.h>

static inline uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

uint16_t viz_crc16(const uint8_t *data, size_t len) {
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int b = 0; b < 8; b++) {
            if (crc & 0x8000u) {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}

void viz_proto_pack_telemetry(viz_telemetry_pkt_t *pkt,
                              uint16_t seq,
                              const viz_frame_t *frame,
                              uint16_t stingers,
                              uint8_t rec_state,
                              int8_t audio_db,
                              uint8_t bpm,
                              uint8_t control_mask) {
    memset(pkt, 0, sizeof(*pkt));
    pkt->magic[0]     = VIZ_PKT_MAGIC_0;
    pkt->magic[1]     = VIZ_PKT_MAGIC_1;
    pkt->version      = VIZ_PKT_VERSION;
    pkt->type         = (uint8_t)VIZ_PKT_TELEMETRY;
    pkt->seq          = seq;
    pkt->stingers     = stingers;
    pkt->frame        = *frame;
    pkt->rec_state    = rec_state;
    pkt->audio_db     = audio_db;
    pkt->bpm          = bpm;
    pkt->control_mask = control_mask;
    pkt->crc16        = viz_crc16((const uint8_t *)pkt, sizeof(*pkt) - sizeof(uint16_t));
}

bool viz_proto_validate_telemetry(const uint8_t *buf, size_t len, viz_telemetry_pkt_t *out) {
    if (!buf || !out || len < sizeof(viz_telemetry_pkt_t)) {
        return false;
    }
    if (buf[0] != VIZ_PKT_MAGIC_0 || buf[1] != VIZ_PKT_MAGIC_1) {
        return false;
    }
    if (buf[2] != VIZ_PKT_VERSION || buf[3] != (uint8_t)VIZ_PKT_TELEMETRY) {
        return false;
    }
    uint16_t expected_crc = viz_crc16(buf, sizeof(viz_telemetry_pkt_t) - 2u);
    uint16_t actual_crc   = rd_le16(buf + sizeof(viz_telemetry_pkt_t) - 2u);
    if (expected_crc != actual_crc) {
        return false;
    }
    memcpy(out, buf, sizeof(viz_telemetry_pkt_t));
    return true;
}

void viz_proto_pack_ctrl(viz_ctrl_pkt_t *pkt,
                         uint16_t seq,
                         viz_ctrl_subtype_t subtype,
                         uint8_t id,
                         uint8_t val,
                         uint8_t aux) {
    pkt->magic[0] = VIZ_PKT_MAGIC_0;
    pkt->magic[1] = VIZ_PKT_MAGIC_1;
    pkt->version  = VIZ_PKT_VERSION;
    pkt->type     = (uint8_t)VIZ_PKT_CONTROL_EVENT;
    pkt->subtype  = (uint8_t)subtype;
    pkt->id       = id;
    pkt->val      = val;
    pkt->aux      = aux;
    pkt->seq      = seq;
    pkt->crc16    = viz_crc16((const uint8_t *)pkt, sizeof(*pkt) - sizeof(uint16_t));
}

bool viz_proto_validate_ctrl(const uint8_t *buf, size_t len, viz_ctrl_pkt_t *out) {
    if (!buf || !out || len < sizeof(viz_ctrl_pkt_t)) {
        return false;
    }
    if (buf[0] != VIZ_PKT_MAGIC_0 || buf[1] != VIZ_PKT_MAGIC_1 ||
        buf[2] != VIZ_PKT_VERSION || buf[3] != (uint8_t)VIZ_PKT_CONTROL_EVENT) {
        return false;
    }
    uint16_t expected_crc = viz_crc16(buf, sizeof(viz_ctrl_pkt_t) - 2u);
    uint16_t actual_crc   = rd_le16(buf + sizeof(viz_ctrl_pkt_t) - 2u);
    if (expected_crc != actual_crc) {
        return false;
    }
    memcpy(out, buf, sizeof(viz_ctrl_pkt_t));
    return true;
}

bool viz_proto_validate_preset(const uint8_t *buf, size_t len, viz_user_preset_t *out) {
    if (!buf || !out || len < (4u + sizeof(viz_user_preset_t))) {
        return false;
    }
    if (buf[0] != VIZ_PKT_MAGIC_0 || buf[1] != VIZ_PKT_MAGIC_1 ||
        buf[2] != VIZ_PKT_VERSION || buf[3] != (uint8_t)VIZ_PKT_PRESET_PUSH) {
        return false;
    }
    const uint8_t *p = buf + 4u;
    viz_user_preset_t tmp;
    memcpy(&tmp, p, sizeof(tmp));
    if (tmp.magic != VIZ_USER_PRESET_MAGIC) {
        return false;
    }
    uint16_t expected = viz_crc16(p, sizeof(viz_user_preset_t) - 2u);
    if (expected != tmp.crc16) {
        return false;
    }
    if (tmp.slot_id >= VIZ_MAX_USER_PRESETS) {
        return false;
    }
    tmp.name[sizeof(tmp.name) - 1] = '\0';
    *out = tmp;
    return true;
}

/*
 * Preview packet binary layout (~3.6 KB for 60x60 w/ 16-color palette):
 * [0..3]: 'F', 'V', version(1), type(VIZ_PKT_PREVIEW_FRAME)
 * [4]:    width  (<= 80, e.g. 60 or 80)
 * [5]:    height (<= 80, e.g. 60 or 80)
 * [6]:    palette_size (1..64)
 * [7]:    bpp_flags (0 = 8bpp 1 byte/px, 1 = 4bpp 2 px/byte for <=16 colors)
 * [8 .. 8 + pal*2 - 1]: RGB565 palette entries (LE)
 * [..]:   pixel indices (width*height bytes for 8bpp, or (width*height+1)/2 for 4bpp)
 */
bool viz_proto_parse_preview(const uint8_t *buf, size_t len, viz_preview_buf_t *dst, uint32_t now_ms) {
    if (!buf || !dst || len < 8u) {
        return false;
    }
    if (buf[0] != VIZ_PKT_MAGIC_0 || buf[1] != VIZ_PKT_MAGIC_1 ||
        buf[2] != VIZ_PKT_VERSION || buf[3] != (uint8_t)VIZ_PKT_PREVIEW_FRAME) {
        return false;
    }
    uint8_t w = buf[4];
    uint8_t h = buf[5];
    uint8_t pal_n = buf[6];
    uint8_t bpp_flag = buf[7];
    if (w == 0 || h == 0 || w > VIZ_PREVIEW_MAX_DIM || h > VIZ_PREVIEW_MAX_DIM) {
        return false;
    }
    if (pal_n == 0 || pal_n > VIZ_PREVIEW_PALETTE_MAX) {
        return false;
    }
    size_t npx = (size_t)w * (size_t)h;
    size_t pal_bytes = (size_t)pal_n * 2u;
    size_t px_bytes = (bpp_flag == 1u) ? ((npx + 1u) / 2u) : npx;
    if (len < 8u + pal_bytes + px_bytes) {
        return false;
    }

    const uint8_t *pal_ptr = buf + 8u;
    for (uint8_t i = 0; i < pal_n; i++) {
        dst->palette_rgb565[i] = rd_le16(pal_ptr + i * 2u);
    }

    const uint8_t *px_ptr = pal_ptr + pal_bytes;
    if (bpp_flag == 1u) {
        for (size_t i = 0; i < npx; i++) {
            uint8_t packed = px_ptr[i >> 1];
            uint8_t idx = (i & 1u) ? (packed & 0x0Fu) : (packed >> 4);
            dst->pixels[i] = (idx < pal_n) ? idx : 0u;
        }
    } else {
        for (size_t i = 0; i < npx; i++) {
            uint8_t idx = px_ptr[i];
            dst->pixels[i] = (idx < pal_n) ? idx : 0u;
        }
    }

    dst->width = w;
    dst->height = h;
    dst->palette_size = pal_n;
    dst->active = 1u;
    dst->last_rx_ms = now_ms;
    return true;
}

size_t viz_proto_pack_wifi_creds(uint8_t *out, size_t out_cap, const char *ssid, const char *pass) {
    if (!out || !ssid) return 0u;
    size_t slen = strlen(ssid);
    size_t plen = pass ? strlen(pass) : 0u;
    if (slen == 0u) return 0u;
    if (slen > 32u) slen = 32u;
    if (plen > 63u) plen = 63u;
    size_t total = 6u + slen + plen + 2u;
    if (total > out_cap) return 0u;
    out[0] = VIZ_PKT_MAGIC_0;
    out[1] = VIZ_PKT_MAGIC_1;
    out[2] = VIZ_PKT_VERSION;
    out[3] = VIZ_PKT_WIFI_PROVISION;
    out[4] = (uint8_t)slen;
    out[5] = (uint8_t)plen;
    memcpy(out + 6u, ssid, slen);
    if (plen > 0u) memcpy(out + 6u + slen, pass, plen);
    uint16_t crc = viz_crc16(out, 6u + slen + plen);
    out[6u + slen + plen]      = (uint8_t)(crc & 0xFFu);
    out[6u + slen + plen + 1u] = (uint8_t)(crc >> 8);
    return total;
}

bool viz_proto_parse_wifi_creds(const uint8_t *buf, size_t len,
                                char *ssid_out, size_t ssid_cap,
                                char *pass_out, size_t pass_cap) {
    if (!buf || !ssid_out || !pass_out || ssid_cap < 2u || pass_cap < 1u || len < 9u) return false;
    if (buf[0] != VIZ_PKT_MAGIC_0 || buf[1] != VIZ_PKT_MAGIC_1 ||
        buf[2] != VIZ_PKT_VERSION || buf[3] != VIZ_PKT_WIFI_PROVISION) {
        return false;
    }
    size_t slen = buf[4];
    size_t plen = buf[5];
    if (slen == 0u || slen > 32u || plen > 63u) return false;
    if (len < 6u + slen + plen + 2u) return false;
    uint16_t rx_crc = (uint16_t)buf[6u + slen + plen] | ((uint16_t)buf[6u + slen + plen + 1u] << 8);
    if (viz_crc16(buf, 6u + slen + plen) != rx_crc) return false;
    if (slen >= ssid_cap) slen = ssid_cap - 1u;
    if (plen >= pass_cap) plen = pass_cap - 1u;
    memcpy(ssid_out, buf + 6u, slen);
    ssid_out[slen] = '\0';
    if (plen > 0u) memcpy(pass_out, buf + 6u + buf[4], plen);
    pass_out[plen] = '\0';
    return true;
}

/*
 * Standard MIDI 7-bit packing:
 * Every group of up to 7 raw bytes is encoded as:
 *   [msb_byte] [byte0 & 0x7F] ... [byteK & 0x7F]
 * where bit i of msb_byte holds bit 7 of byte_i.
 */
size_t viz_sysex_encode(const uint8_t *raw, size_t raw_len, uint8_t *sysex_out, size_t out_cap) {
    if (!raw || !sysex_out) return 0;
    size_t full_groups = raw_len / 7u;
    size_t rem = raw_len % 7u;
    size_t encoded_body = full_groups * 8u + (rem ? (rem + 1u) : 0u);
    size_t total = 4u + encoded_body + 1u; /* F0 7D 46 31 ... F7 */
    if (total > out_cap) return 0;

    size_t o = 0;
    sysex_out[o++] = VIZ_SYSEX_START;
    sysex_out[o++] = VIZ_SYSEX_MFR_ID;
    sysex_out[o++] = VIZ_SYSEX_DEV_ID_0;
    sysex_out[o++] = VIZ_SYSEX_DEV_ID_1;

    size_t i = 0;
    while (i < raw_len) {
        size_t chunk = raw_len - i;
        if (chunk > 7u) chunk = 7u;
        uint8_t msbs = 0;
        for (size_t j = 0; j < chunk; j++) {
            if (raw[i + j] & 0x80u) {
                msbs |= (uint8_t)(1u << j);
            }
        }
        sysex_out[o++] = msbs;
        for (size_t j = 0; j < chunk; j++) {
            sysex_out[o++] = (uint8_t)(raw[i + j] & 0x7Fu);
        }
        i += chunk;
    }

    sysex_out[o++] = VIZ_SYSEX_END;
    return o;
}

size_t viz_sysex_decode(const uint8_t *sysex, size_t sysex_len, uint8_t *raw_out, size_t out_cap) {
    if (!sysex || !raw_out || sysex_len < 5u) return 0;
    if (sysex[0] != VIZ_SYSEX_START ||
        sysex[1] != VIZ_SYSEX_MFR_ID ||
        sysex[2] != VIZ_SYSEX_DEV_ID_0 ||
        sysex[3] != VIZ_SYSEX_DEV_ID_1 ||
        sysex[sysex_len - 1u] != VIZ_SYSEX_END) {
        return 0;
    }

    size_t i = 4u;
    size_t end = sysex_len - 1u;
    size_t o = 0;
    while (i < end) {
        uint8_t msbs = sysex[i++];
        if (msbs & 0x80u) return 0;
        size_t rem = end - i;
        size_t chunk = (rem > 7u) ? 7u : rem;
        if (chunk == 0) return 0;
        if (o + chunk > out_cap) return 0;
        for (size_t j = 0; j < chunk; j++) {
            uint8_t b = sysex[i++];
            if (b & 0x80u) return 0;
            if (msbs & (1u << j)) b |= 0x80u;
            raw_out[o++] = b;
        }
    }
    return o;
}
