#ifndef FM1_VIZ_PROTOCOL_H
#define FM1_VIZ_PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "viz_frame.h"

/*
 * Unified Telemetry & Control Wire Protocol
 * - Over Wi-Fi WebSocket: raw binary packet (48 bytes for telemetry frame)
 * - Over USB-C WebMIDI:   7-bit packed SysEx (F0 7D 46 31 <packed_payload> F7)
 *   plus standard MIDI CC / Note messages for lightweight upstream hardware events.
 */

#define VIZ_PKT_MAGIC_0         0x46u /* 'F' */
#define VIZ_PKT_MAGIC_1         0x56u /* 'V' */
#define VIZ_PKT_VERSION         0x01u

/* Packet types */
typedef enum {
    VIZ_PKT_TELEMETRY       = 0x01, /* Browser -> FM-1 B: ~48B telemetry frame */
    VIZ_PKT_CONTROL_EVENT   = 0x02, /* FM-1 B -> Browser: knob/button/key/scene sync */
    VIZ_PKT_PRESET_PUSH     = 0x03, /* Browser -> FM-1 B: 128B user preset payload */
    VIZ_PKT_PREVIEW_FRAME   = 0x04, /* Browser -> FM-1 B: 60x60/80x80 indexed preview */
    VIZ_PKT_REC_STATE       = 0x05, /* Browser -> FM-1 B: MP4 recording state / threshold */
    VIZ_PKT_STATE_SNAPSHOT  = 0x06, /* FM-1 B -> Browser: full viz_frame_t + globals */
    VIZ_PKT_PING            = 0x07,
    VIZ_PKT_PONG            = 0x08,
    VIZ_PKT_WIFI_PROVISION  = 0x09  /* Browser -> FM-1: Wi-Fi STA SSID + password over BLE/USB MIDI */
} viz_pkt_type_t;

/* Control event subtypes (FM-1 B -> Browser) */
typedef enum {
    VIZ_CTRL_KNOB           = 0x01, /* id: param index 0..7, val: 0..255 */
    VIZ_CTRL_SCENE          = 0x02, /* id: 0, val: scene_id */
    VIZ_CTRL_PALETTE        = 0x03, /* id: 0, val: palette_id */
    VIZ_CTRL_FLAGS          = 0x04, /* id: 0, val: flags bitmask */
    VIZ_CTRL_STINGER        = 0x05, /* id: stinger idx 0..14, val: 1=on/0=off */
    VIZ_CTRL_MASTER_GAIN    = 0x06, /* id: 0, val: 0..255 */
    VIZ_CTRL_GRAPHICS_ONLY  = 0x07, /* HOME button toggles BBS Graphics-Only mode */
    VIZ_CTRL_TAP_TEMPO      = 0x08, /* REC tap tempo BPM (val: BPM - 40) */
    VIZ_CTRL_GLOBAL_PARAM   = 0x09  /* EDIT + KNOB 1..4 */
} viz_ctrl_subtype_t;

/* Telemetry control_mask bit definitions */
#define VIZ_CTRL_MASK_SCENE_PAL 0x01u /* Apply scene_id & palette_id */
#define VIZ_CTRL_MASK_PARAMS    0x02u /* Apply params[0..7] */
#define VIZ_CTRL_MASK_FLAGS     0x04u /* Apply flags (+ reserved[0..3] globals if valid) */
#define VIZ_CTRL_MASK_BBS_AUDIO 0x08u /* BBS is actively processing audio (Audio Master) */
#define VIZ_CTRL_MASK_SYNC_REQ  0x10u /* BBS just (re)connected — negotiate master state sync */

/* Downstream Telemetry Packet: exactly 48 bytes */
typedef struct {
    uint8_t     magic[2];       /* 'F', 'V' */
    uint8_t     version;        /* VIZ_PKT_VERSION */
    uint8_t     type;           /* VIZ_PKT_TELEMETRY */
    uint16_t    seq;            /* Rolling sequence counter (LE) */
    uint16_t    stingers;       /* Active momentary VJ stinger bitmask (LE) */
    viz_frame_t frame;          /* 29 bytes exact spec viz_frame_t */
    uint8_t     rec_state;      /* 0=IDLE, 1=ARMED, 2=RECORDING */
    int8_t      audio_db;       /* Current audio RMS in dBFS (-96..0) */
    uint8_t     bpm;            /* Current detected/tap BPM */
    uint8_t     control_mask;   /* VIZ_CTRL_MASK_* bitmask */
    uint8_t     reserved[5];    /* [0]=master_gain, [1]=auto_rand_mode, [2]=cycle_bars, [3]=extra_mask, [4]=0 */
    uint16_t    crc16;          /* CRC-16/CCITT over bytes 0..45 (LE) */
} viz_telemetry_pkt_t;

typedef char viz_assert_telemetry_pkt_size[(sizeof(viz_telemetry_pkt_t) == 48) ? 1 : -1];

/* Upstream Control Event Packet: 12 bytes */
typedef struct {
    uint8_t  magic[2];
    uint8_t  version;
    uint8_t  type;      /* VIZ_PKT_CONTROL_EVENT */
    uint8_t  subtype;   /* viz_ctrl_subtype_t */
    uint8_t  id;
    uint8_t  val;
    uint8_t  aux;
    uint16_t seq;
    uint16_t crc16;
} viz_ctrl_pkt_t;

/* MIDI CC / SysEx constants for USB-C WebMIDI */
#define VIZ_SYSEX_START         0xF0u
#define VIZ_SYSEX_END           0xF7u
#define VIZ_SYSEX_MFR_ID        0x7Du /* Educational/Development non-commercial SysEx */
#define VIZ_SYSEX_DEV_ID_0      0x46u /* 'F' */
#define VIZ_SYSEX_DEV_ID_1      0x31u /* '1' */

/* Standard MIDI CC mapping for upstream control sync */
#define VIZ_MIDI_CH             0u    /* Channel 1 (0-indexed) */
#define VIZ_MIDI_CC_KNOB_BASE   16u   /* CC 16..23 -> params[0..7] */
#define VIZ_MIDI_CC_SCENE       24u
#define VIZ_MIDI_CC_PALETTE     25u
#define VIZ_MIDI_CC_FLAGS       26u
#define VIZ_MIDI_CC_MASTER      27u
#define VIZ_MIDI_CC_GRAPHICS    28u
#define VIZ_MIDI_CC_TAP_TEMPO   29u

/* CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) */
uint16_t viz_crc16(const uint8_t *data, size_t len);

/* Build & validate telemetry packet */
void     viz_proto_pack_telemetry(viz_telemetry_pkt_t *pkt,
                                  uint16_t seq,
                                  const viz_frame_t *frame,
                                  uint16_t stingers,
                                  uint8_t rec_state,
                                  int8_t audio_db,
                                  uint8_t bpm,
                                  uint8_t control_mask);
bool     viz_proto_validate_telemetry(const uint8_t *buf, size_t len, viz_telemetry_pkt_t *out);

/* Build & validate control event packet */
void     viz_proto_pack_ctrl(viz_ctrl_pkt_t *pkt,
                             uint16_t seq,
                             viz_ctrl_subtype_t subtype,
                             uint8_t id,
                             uint8_t val,
                             uint8_t aux);
bool     viz_proto_validate_ctrl(const uint8_t *buf, size_t len, viz_ctrl_pkt_t *out);

/* Validate user preset packet (4-byte header + 128B viz_user_preset_t) */
bool     viz_proto_validate_preset(const uint8_t *buf, size_t len, viz_user_preset_t *out);

/* Parse custom shader indexed-color preview packet into viz_preview_buf_t */
bool     viz_proto_parse_preview(const uint8_t *buf, size_t len, viz_preview_buf_t *dst, uint32_t now_ms);

/* Pack & parse Wi-Fi STA provisioning packet (6B hdr + ssid + pass + 2B CRC16) */
size_t   viz_proto_pack_wifi_creds(uint8_t *out, size_t out_cap, const char *ssid, const char *pass);
bool     viz_proto_parse_wifi_creds(const uint8_t *buf, size_t len,
                                    char *ssid_out, size_t ssid_cap,
                                    char *pass_out, size_t pass_cap);

/* 7-bit SysEx packing/unpacking (7 bytes raw -> 8 bytes 7-bit MIDI safe) */
size_t   viz_sysex_encode(const uint8_t *raw, size_t raw_len, uint8_t *sysex_out, size_t out_cap);
size_t   viz_sysex_decode(const uint8_t *sysex, size_t sysex_len, uint8_t *raw_out, size_t out_cap);

#endif /* FM1_VIZ_PROTOCOL_H */
