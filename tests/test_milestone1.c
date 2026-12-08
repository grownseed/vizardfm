#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../src/core/viz_frame.h"
#include "../src/core/protocol.h"
#include "../src/viz/palettes.h"
#include "../src/viz/gfx.h"
#include "../src/viz/scene.h"
#include "../src/viz/renderer.h"
#include "../src/ui/hw_ui.h"
#include "../src/usb/usb_device_viz.h"
#include "../src/drivers/st7789.h"
#include "../src/platform/host/hal_host.h"

static int g_ctrl_events = 0;
static viz_ctrl_pkt_t g_last_ctrl;
static int g_telemetry_rx = 0;
static viz_telemetry_pkt_t g_last_telemetry;
static int g_preset_rx = 0;
static viz_user_preset_t g_last_preset;
static int g_preview_rx = 0;
static int g_rec_rx = 0;
static uint8_t g_last_rec_state = 0;
static int g_saved_slot = -1;
static int g_loaded_slot = -1;
static int g_mode_req = -1;

static bool on_load(uint8_t slot, viz_frame_t *frame, char *name_out, size_t name_cap, void *ctx) {
    (void)ctx;
    if (slot != 1u && slot != 4u) return false;
    g_loaded_slot = (int)slot;
    frame->scene_id = slot;
    if (name_out && name_cap) snprintf(name_out, name_cap, "SNAP %u", (unsigned)(slot + 1u));
    return true;
}

static void on_ctrl(const viz_ctrl_pkt_t *evt, void *ctx) {
    (void)ctx;
    g_ctrl_events++;
    g_last_ctrl = *evt;
}

static void on_save(uint8_t slot, void *ctx) {
    (void)ctx;
    g_saved_slot = slot;
}

static void on_mode_req(fm1_op_mode_t m, void *ctx) {
    (void)ctx;
    g_mode_req = (int)m;
}

static void on_usb_telemetry(const viz_telemetry_pkt_t *pkt, void *ctx) {
    (void)ctx;
    g_telemetry_rx++;
    g_last_telemetry = *pkt;
}

static void on_usb_preset(const viz_user_preset_t *p, void *ctx) {
    (void)ctx;
    g_preset_rx++;
    g_last_preset = *p;
}

static void on_usb_preview(const uint8_t *raw, size_t len, void *ctx) {
    viz_renderer_t *r = (viz_renderer_t *)ctx;
    assert(viz_proto_parse_preview(raw, len, &r->preview, 1000));
    g_preview_rx++;
}

static void on_usb_rec(uint8_t rec_state, int8_t thr, void *ctx) {
    (void)thr; (void)ctx;
    g_rec_rx++;
    g_last_rec_state = rec_state;
}

static uint32_t g_spi_cmds = 0;
static uint32_t g_spi_dma_pixels = 0;
static void mock_spi_cmd(uint8_t c) { (void)c; g_spi_cmds++; }
static void mock_spi_data(const uint8_t *d, size_t n) { (void)d; (void)n; }
static void mock_spi_dma(const uint16_t *p, size_t n) { (void)p; g_spi_dma_pixels += (uint32_t)n; }

static void test_protocol_and_sysex(void) {
    viz_frame_t f;
    viz_frame_init(&f);
    for (int i = 0; i < 16; i++) f.bands[i] = (uint8_t)(i * 15 + 10);
    f.rms = 192;
    f.beat_pulse = 240;
    f.scene_id = 3;
    f.palette_id = 2;

    viz_telemetry_pkt_t pkt, decoded_pkt;
    viz_proto_pack_telemetry(&pkt, 42, &f, VIZ_STINGER_INVERT | VIZ_STINGER_ZOOM_BURST, 2, -18, 128, 0x07);
    assert(sizeof(pkt) == 48);
    assert(viz_proto_validate_telemetry((const uint8_t *)&pkt, sizeof(pkt), &decoded_pkt));
    assert(decoded_pkt.seq == 42);
    assert(decoded_pkt.frame.rms == 192);
    assert(decoded_pkt.frame.scene_id == 3);
    assert(decoded_pkt.rec_state == 2);
    assert(decoded_pkt.audio_db == -18);

    /* Corrupt a byte -> CRC must reject */
    uint8_t bad[48];
    memcpy(bad, &pkt, 48);
    bad[10] ^= 0xFF;
    assert(!viz_proto_validate_telemetry(bad, 48, &decoded_pkt));

    /* 7-bit SysEx roundtrip */
    uint8_t sysex[128];
    size_t slen = viz_sysex_encode((const uint8_t *)&pkt, sizeof(pkt), sysex, sizeof(sysex));
    assert(slen > 5 && sysex[0] == 0xF0 && sysex[slen - 1] == 0xF7);
    for (size_t i = 1; i + 1 < slen; i++) {
        assert((sysex[i] & 0x80u) == 0); /* Strict 7-bit MIDI safety */
    }
    uint8_t raw_out[64];
    size_t rlen = viz_sysex_decode(sysex, slen, raw_out, sizeof(raw_out));
    assert(rlen == sizeof(pkt));
    assert(memcmp(raw_out, &pkt, sizeof(pkt)) == 0);
}

static void test_renderer_and_all_scenes(void) {
    viz_renderer_t r;
    viz_renderer_init(&r);
    assert(viz_palettes_count() == VIZ_BUILTIN_PALETTES);
    assert(viz_scenes_count() == VIZ_BUILTIN_SCENES + 1);

    viz_frame_t f;
    viz_frame_init(&f);
    for (int i = 0; i < 16; i++) f.bands[i] = (uint8_t)(80 + i * 10);
    f.rms = 180;
    f.beat_pulse = 200;

    /* Render every built-in scene and verify non-empty pixels */
    for (uint8_t s = 0; s < VIZ_BUILTIN_SCENES; s++) {
        f.scene_id = s;
        f.palette_id = s % VIZ_BUILTIN_PALETTES;
        gfx_clear(r.framebuffer, 0);
        viz_renderer_render_frame(&r, &f, 0, 160, 100 + s * 16);
        uint32_t non_zero = 0;
        for (int i = 0; i < VIZ_DISP_PIXELS; i++) {
            if (r.framebuffer[i] != 0) non_zero++;
        }
        assert(non_zero > 200);
    }

    /* Test Vizard Hat (Scene 0) across all 8 motion, color, backdrop, and style modes */
    f.scene_id = VIZ_SCENE_LOGO;
    for (uint8_t opt = 0; opt < 8u; opt++) {
        uint8_t bv = (uint8_t)((opt * 256u + 128u) / 8u);
        f.palette_id = (uint8_t)((opt * 3u) % VIZ_BUILTIN_PALETTES);
        f.params[0] = bv;
        f.params[1] = bv;
        f.params[2] = bv;
        f.params[3] = bv;
        f.params[4] = 160; f.params[5] = 140; f.params[6] = 64; f.params[7] = 128;
        gfx_clear(r.framebuffer, 0);
        viz_renderer_render_frame(&r, &f, 0, 160, 150 + opt * 16);
        uint32_t nz = 0;
        for (int i = 0; i < VIZ_DISP_PIXELS; i++) if (r.framebuffer[i] != 0) nz++;
        assert(nz > 500);
    }

    /* Test Horizon World across all layer choices, merged ALGO palettes (0..27), and K8 Zoom (50%..200%) */
    f.scene_id = VIZ_SCENE_HORIZON;
    for (uint8_t opt = 0; opt < 16u; opt++) {
        f.palette_id = (uint8_t)((opt * 2u) % VIZ_BUILTIN_PALETTES);
        f.params[0] = (uint8_t)(((opt % 10u) * 256u + 128u) / 10u);
        f.params[1] = (uint8_t)(((opt % 10u) * 256u + 128u) / 10u);
        f.params[2] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[3] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[4] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[5] = 128; f.params[6] = 200; f.params[7] = (uint8_t)(opt * 16u);
        gfx_clear(r.framebuffer, 0);
        viz_renderer_render_frame(&r, &f, 0, 160, 200 + opt * 16);
        if ((opt % 9u) > 0u) {
            uint32_t nz = 0;
            for (int i = 0; i < VIZ_DISP_PIXELS; i++) if (r.framebuffer[i] != 0) nz++;
            assert(nz > 500);
        }
    }

    /* Test Zenith World across all layer choices, merged ALGO palettes, and K8 Zoom (50%..200%) */
    f.scene_id = VIZ_SCENE_ZENITH;
    for (uint8_t opt = 0; opt < 16u; opt++) {
        f.palette_id = (uint8_t)((12u + opt) % VIZ_BUILTIN_PALETTES);
        f.params[0] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[1] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[2] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[3] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[4] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[5] = 128; f.params[6] = 200; f.params[7] = (uint8_t)(opt * 16u);
        gfx_clear(r.framebuffer, 0);
        viz_renderer_render_frame(&r, &f, 0, 160, 400 + opt * 16);
        if ((opt % 9u) > 0u) {
            uint32_t nz = 0;
            for (int i = 0; i < VIZ_DISP_PIXELS; i++) if (r.framebuffer[i] != 0) nz++;
            assert(nz > 500);
        }
    }

    /* Test Talking Head across all 9 layer choices, merged ALGO palettes, and K8 Zoom (50%..200%) */
    f.scene_id = VIZ_SCENE_TALKING_HEAD;
    for (uint8_t opt = 0; opt < 16u; opt++) {
        f.palette_id = (uint8_t)((12u + opt) % VIZ_BUILTIN_PALETTES);
        f.params[0] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[1] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[2] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[3] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[4] = (uint8_t)(((opt % 9u) * 256u + 128u) / 9u);
        f.params[5] = 128; f.params[6] = 200; f.params[7] = (uint8_t)(opt * 16u);
        gfx_clear(r.framebuffer, 0);
        viz_renderer_render_frame(&r, &f, 0, 160, 660 + opt * 16);
        if ((opt % 9u) > 0u) {
            uint32_t nz = 0;
            for (int i = 0; i < VIZ_DISP_PIXELS; i++) if (r.framebuffer[i] != 0) nz++;
            assert(nz > 500);
        }
    }

    /* Verify smooth color palette crossfade transitions gradually from old -> new palette */
    viz_palettes_init();
    viz_palettes_tick(1, true); /* Snap to P31 Green Phosphor */
    uint16_t start_c = viz_palette_sample(1, 200);
    uint16_t end_c   = viz_palette_sample(2, 200); /* Amber CRT */
    assert(start_c != end_c);
    viz_palettes_tick(2, false); /* Frame 1 of crossfade */
    for (int step = 0; step < 20; step++) viz_palettes_tick(2, false);
    uint16_t mid_c = viz_palette_sample(2, 200);
    assert(mid_c != start_c && mid_c != end_c); /* Smooth intermediate blend */
    for (int step = 0; step < 30; step++) viz_palettes_tick(2, false);
    assert(viz_palette_sample(2, 200) == end_c); /* Settled exactly on target */

    /* Verify 4-way kaleidoscope symmetry */
    viz_frame_set_symmetry(&f, VIZ_SYM_4WAY);
    f.scene_id = 0;
    viz_renderer_render_frame(&r, &f, 0, 160, 500);
    assert(r.framebuffer[10 * 240 + 20] == r.framebuffer[10 * 240 + (239 - 20)]);
    assert(r.framebuffer[10 * 240 + 20] == r.framebuffer[(239 - 10) * 240 + 20]);

    /* Verify PLAY freeze stops framebuffer modification */
    uint16_t snap = r.framebuffer[120 * 240 + 120];
    f.flags |= VIZ_FLAG_FREEZE;
    viz_renderer_render_frame(&r, &f, VIZ_STINGER_INVERT, 160, 516);
    assert(r.framebuffer[120 * 240 + 120] == snap);

    /* Verify CAMERA_SPIN stinger continuously rotates while held and resets on release */
    f.flags &= (uint8_t)~VIZ_FLAG_FREEZE;
    viz_renderer_render_frame(&r, &f, VIZ_STINGER_CAMERA_SPIN, 160, 532);
    uint16_t a1 = r.spin_angle;
    viz_renderer_render_frame(&r, &f, VIZ_STINGER_CAMERA_SPIN, 160, 548);
    assert(a1 > 0u && r.spin_angle > a1);
    viz_renderer_render_frame(&r, &f, 0, 160, 564);
    assert(r.spin_angle == 0u);

    /* Verify ST7789 SPI flush transfers full 240x240 = 57600 pixels */
    st7789_bus_t bus = {
        .spi_write_cmd = mock_spi_cmd,
        .spi_write_data = mock_spi_data,
        .spi_write_dma = mock_spi_dma
    };
    assert(st7789_init(&bus));
    g_spi_dma_pixels = 0;
    st7789_flush_rgb565(r.framebuffer, 0, 0, VIZ_DISP_WIDTH, VIZ_DISP_HEIGHT);
    assert(g_spi_dma_pixels == VIZ_DISP_PIXELS);
}

static void test_hw_ui_and_usb_device(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    hs->use_sim_time = true;
    hs->sim_time_ms = 1000;

    viz_renderer_t r;
    viz_renderer_init(&r);

    viz_frame_t f;
    viz_frame_init(&f);
    viz_global_cfg_t gcfg = {
        .tft_brightness = 200,
        .sync_delay_ms = 20,
        .fft_smoothing = 120,
        .auto_cycle_bars = 4,
        .master_gain = 128,
        .preferred_mode = 0
    };

    hw_ui_t ui;
    hw_ui_callbacks_t uicb = {
        .on_ctrl_event = on_ctrl,
        .on_save_preset = on_save,
        .on_load_preset = on_load,
        .on_mode_change_req = on_mode_req
    };
    hw_ui_init(&ui, &uicb);

    /* Test PRESETS encoder + KNOB1 + ARP symmetry */
    hal_input_state_t in;
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.encoder_delta[ENC_PRESETS] = 1;
    in.encoder_delta[ENC_KNOB1] = 2;
    in.buttons_state = (1u << BTN_ARP);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1000);
    assert(f.scene_id == 1);
    assert(f.params[0] == 140);
    assert(viz_frame_get_symmetry(&f) == VIZ_SYM_2WAY);
    assert(ui.hud_kind == HUD_KNOB_ARC);
    assert(strcmp(ui.hud_sublabel, "7 SHAPES") == 0); /* Readable setting instead of raw 0..255 number */

    /* Verify Vizard Hat (Scene 0) discrete 8-option K1-K4 stepping & wrap-around */
    f.scene_id = VIZ_SCENE_LOGO;
    f.params[0] = 144; /* Bucket 4: EQ PULSE */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.encoder_delta[ENC_KNOB1] = 1; /* -> Bucket 5: ORBIT FAN */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1002);
    assert(strcmp(ui.hud_sublabel, "ORBIT FAN") == 0);
    f.params[0] = 16; /* Bucket 0: 3D CAROUSEL */
    in.encoder_delta[ENC_KNOB1] = -1; /* Wrap backward -> Bucket 7: CASCADE */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1003);
    assert(strcmp(ui.hud_sublabel, "CASCADE") == 0);

    /* Verify Talking Head discrete knob HUD steps 1 option/click AND wraps around both ends */
    f.scene_id = VIZ_SCENE_TALKING_HEAD;
    f.params[0] = 42; /* Bucket 1: News Anchor */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.encoder_delta[ENC_KNOB1] = 1; /* -> Bucket 2: Charlie */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1005);
    assert(strcmp(ui.hud_sublabel, "CHARLIE") == 0);
    /* Wrap backward past 0 (None) -> last option (Ghost) */
    f.params[0] = 14; /* Bucket 0: None */
    in.encoder_delta[ENC_KNOB1] = -1;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1006);
    assert(strcmp(ui.hud_sublabel, "GHOST") == 0);
    /* Wrap forward past last option (Ghost) -> first option (None) */
    in.encoder_delta[ENC_KNOB1] = 1;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1007);
    assert(strcmp(ui.hud_sublabel, "NONE") == 0);
    /* Continuous knob wraps cleanly past 255 -> 0 and below 0 -> 255 */
    f.scene_id = 1;
    f.params[0] = 252;
    in.encoder_delta[ENC_KNOB1] = 1; /* 252 + 6 = 258 -> wraps to 2 */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1008);
    assert(f.params[0] == 2);
    in.encoder_delta[ENC_KNOB1] = -1; /* 2 - 6 = -4 -> wraps to 252 */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1009);
    assert(f.params[0] == 252);
    f.params[0] = 140;

    /* Test SAVE quick-tap snapshots active scene slot 1 on release and shows toast */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.buttons_state = (1u << BTN_SAVE);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1010);
    in.buttons_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1011);
    assert(g_saved_slot == 1);
    assert(ui.hud_kind == HUD_TOAST);
    assert((ui.preset_occupied_mask & (1u << 1)) != 0);

    /* Test Hold SAVE + Black Key 5 -> saves to Slot 5 without overwriting scene slot on release */
    g_saved_slot = -1;
    in.buttons_state = (1u << BTN_SAVE);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1012);
    in.keys_state = (1u << hw_ui_preset_key_index(4));
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1013);
    assert(g_saved_slot == 4);
    assert((ui.preset_occupied_mask & (1u << 4)) != 0);
    assert(ui.active_preset_slot == 4);
    g_saved_slot = -1;
    in.buttons_state = 0;
    in.keys_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1014);
    assert(g_saved_slot == -1); /* release after picking a slot must NOT double-save */

    /* Test Bank 2 LEDs: active slot bright (255), saved slot dim (48), empty slot off (0) */
    ui.scene_bank = 1;
    hw_ui_update_leds(&ui, &f, 1015);
    assert(hal_host_state()->key_leds[hw_ui_preset_key_index(4)] == 255u);
    assert(hal_host_state()->key_leds[hw_ui_preset_key_index(1)] == 48u);
    assert(hal_host_state()->key_leds[hw_ui_preset_key_index(7)] == 0u);

    /* Test Bank 2 Setlist Sequencer: SEL with SEQ active advances 4 -> 1 -> 4 in order */
    ui.auto_rand_mode = VIZ_AUTO_PRESETS;
    f.flags |= VIZ_FLAG_SEQ_AUTO;
    g_loaded_slot = -1;
    in.buttons_state = (1u << BTN_TEMPO_AUX);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1015);
    assert(g_loaded_slot == 1 && ui.active_preset_slot == 1 && f.scene_id == 1);
    in.buttons_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1015);
    /* Beat-synced setlist tick (1 bar = 4 beats @ 120 BPM = 2000ms) -> advances 1 -> 4 */
    gcfg.auto_cycle_bars = 1;
    ui.beat_count = 0;
    ui.last_beat_ms = 2000;
    for (uint32_t b = 1; b <= 4; b++) hw_ui_tick(&ui, &f, &gcfg, 2000u + b * 500u);
    assert(g_loaded_slot == 4 && ui.active_preset_slot == 4 && f.scene_id == 4);
    ui.auto_rand_mode = VIZ_AUTO_OFF;
    f.flags &= (uint8_t)~VIZ_FLAG_SEQ_AUTO;
    gcfg.auto_cycle_bars = 4;
    ui.scene_bank = 0;

    /* Test Latchable VJ Stingers: EDIT + White Key latches ON across release; EDIT + HOME clears all */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.buttons_state = (1u << BTN_EDIT);
    in.keys_state = (1u << hw_ui_stinger_key_index(3)); /* GLITCH */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1015);
    assert((ui.latched_stingers & (1u << 3)) != 0);
    assert((ui.stinger_mask & (1u << 3)) != 0);
    in.buttons_state = 0;
    in.keys_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1015);
    assert((ui.stinger_mask & (1u << 3)) != 0); /* Still latched after key release! */
    in.buttons_state = (1u << BTN_EDIT) | (1u << BTN_HOME);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1015);
    assert(ui.latched_stingers == 0u && ui.stinger_mask == 0u);
    in.buttons_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1015);

    /* Test low-battery gentle backlight cap (<15% on battery) and USB recovery */
    hal_host_state()->vbus_present = false;
    hal_host_state()->battery_pct  = 12u;
    gcfg.tft_brightness = 220u;
    hw_ui_tick(&ui, &f, &gcfg, 1016);
    assert(ui.low_bat_dimmed == true);
    assert(hal_host_state()->display_brightness == 110u);
    hal_host_state()->vbus_present = true;
    hw_ui_tick(&ui, &f, &gcfg, 1017);
    assert(ui.low_bat_dimmed == false);
    assert(hal_host_state()->display_brightness == 220u);

    /* Test EDIT hold + KNOB2 -> Audio-to-Visual Sync Delay */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.buttons_state = (1u << BTN_EDIT);
    in.encoder_delta[ENC_KNOB2] = 4; /* +20ms -> 40ms */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1020);
    assert(gcfg.sync_delay_ms == 40);

    /* Test black keys 1..10 preset/scene select, white keys 1..15 momentary effects, and ignored keys */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.keys_state = (1u << hw_ui_preset_key_index(2)) | (1u << hw_ui_stinger_key_index(0)); /* Black #3 (A#3) -> Scene 2 + White #1 (F3) -> INVERT */
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1040);
    assert(f.scene_id == 2);
    assert((ui.stinger_mask & VIZ_STINGER_INVERT) != 0);

    /* Release stinger key, verify 11th black key (F#5=25) and 16th white key (G5=26) are ignored */
    in.keys_state = (1u << 25) | (1u << 26);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1060);
    assert(f.scene_id == 2);
    assert(ui.stinger_mask == 0);
    in.keys_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1070);

    /* Test BTN_SEQ cycles Auto-Randomize across all 8 bitmask combinations (0..7) */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    for (uint8_t expect = 1; expect <= 8; expect++) {
        in.buttons_state = (1u << BTN_SEQ);
        hw_ui_process_input(&ui, &in, &f, &gcfg, 1080 + expect * 20);
        assert(ui.auto_rand_mode == (expect % 8u));
        assert(gcfg.auto_rand_mode == (expect % 8u));
        assert(((f.flags & VIZ_FLAG_SEQ_AUTO) != 0) == ((expect % 8u) != 0));
        in.buttons_state = 0;
        hw_ui_process_input(&ui, &in, &f, &gcfg, 1090 + expect * 20);
    }

    /* Test EDIT+SEQ (Rand Options), EDIT+PLAY (Rand Preset), and EDIT+REC (Rand Colors) */
    uint8_t prev_sc = f.scene_id;
    uint8_t prev_pal = f.palette_id;
    in.buttons_state = (1u << BTN_EDIT) | (1u << BTN_SEQ);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1300);
    assert(ui.auto_rand_mode == VIZ_AUTO_OFF); /* Does not alter auto mode */
    assert(strcmp(ui.hud_label, "RAND OPTIONS") == 0);
    assert(f.palette_id == prev_pal); /* Rand Options does not alter color palette */
    in.buttons_state = (1u << BTN_EDIT) | (1u << BTN_PLAY);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1320);
    assert((f.flags & VIZ_FLAG_FREEZE) == 0); /* Does not freeze */
    assert(strcmp(ui.hud_label, "RAND PRESET") == 0);
    assert(f.scene_id != prev_sc || f.scene_id < VIZ_BUILTIN_SCENES);
    in.buttons_state = (1u << BTN_EDIT) | (1u << BTN_REC);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1340);
    assert(strcmp(ui.hud_label, "RAND COLORS") == 0);
    assert(f.palette_id != prev_pal && f.palette_id < VIZ_BUILTIN_PALETTES);
    in.buttons_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1360);

    /* Test SEL button 1-tap Instant Randomize (does NOT change knob page!) */
    uint8_t page_before_sel = ui.knob_page;
    prev_sc = f.scene_id;
    prev_pal = f.palette_id;
    in.buttons_state = (1u << BTN_TEMPO_AUX);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1400);
    assert(ui.knob_page == page_before_sel);
    assert(strcmp(ui.hud_label, "RANDOM ALL") == 0);
    assert(f.scene_id != prev_sc);
    assert(f.palette_id != prev_pal);
    hw_ui_update_leds(&ui, &f, 1450);
    assert(hs->button_leds[BTN_TEMPO_AUX] == LED_ON);
    hw_ui_update_leds(&ui, &f, 1700);
    assert(hs->button_leds[BTN_TEMPO_AUX] == LED_DIM);
    /* EDIT + SEL randomizes Options + Colors while preserving current scene */
    in.buttons_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1720);
    prev_sc = f.scene_id;
    prev_pal = f.palette_id;
    in.buttons_state = (1u << BTN_EDIT) | (1u << BTN_TEMPO_AUX);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1740);
    assert(strcmp(ui.hud_label, "RAND LOOK") == 0);
    assert(f.scene_id == prev_sc);
    assert(f.palette_id != prev_pal);
    in.buttons_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 1760);

    /* Test GLO short-press toggle -> Settings menu -> OCT+ mode switcher -> GLO exit */
    memset(&in, 0, sizeof(in));
    in.master_pot = 128;
    in.buttons_state = (1u << BTN_GLO);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 2000);
    assert(ui.screen == UI_SCREEN_GLO_SYSTEM);
    assert(ui.glo_sel == GLO_ITEM_MODE);
    in.buttons_state = (1u << BTN_OCT_PLUS);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 2050);
    assert(g_mode_req == FM1_MODE_WIFI_STA);
    /* Short-press GLO again immediately exits back to canvas */
    in.buttons_state = (1u << BTN_GLO);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 2100);
    assert(ui.screen == UI_SCREEN_CANVAS);
    /* Re-open via GLO and confirm HOME also exits */
    in.buttons_state = 0;
    hw_ui_process_input(&ui, &in, &f, &gcfg, 2120);
    in.buttons_state = (1u << BTN_GLO);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 2140);
    assert(ui.screen == UI_SCREEN_GLO_SYSTEM);
    in.buttons_state = (1u << BTN_HOME);
    hw_ui_process_input(&ui, &in, &f, &gcfg, 2180);
    assert(ui.screen == UI_SCREEN_CANVAS);

    /* Test REC LED stays OFF when idle (no beat blinking) and solid red when BBS recording */
    hw_ui_set_recording_state(&ui, &f, false);
    ui.last_beat_ms = 2800;
    hw_ui_update_leds(&ui, &f, 2800);
    assert(hs->button_leds[BTN_REC] == LED_OFF);
    assert(hs->key_leds[25] == 0 && hs->key_leds[26] == 0); /* Unused 11th black / 16th white dark */
    hw_ui_set_recording_state(&ui, &f, true);
    hw_ui_update_leds(&ui, &f, 2800);
    assert(hs->button_leds[BTN_REC] == LED_RED);

    /* Test USB Device mode: Product String "Vizard", SysEx telemetry + preset + preview */
    usb_device_viz_t udev;
    usb_device_viz_cb_t ucb = {
        .on_telemetry = on_usb_telemetry,
        .on_preset_push = on_usb_preset,
        .on_preview_frame = on_usb_preview,
        .on_rec_state = on_usb_rec,
        .ctx = &r
    };
    assert(usb_device_viz_start(&udev, &ucb));
    assert(strcmp(hs->usb_product, "VizardFM") == 0);

    /* Feed SysEx telemetry packet */
    viz_telemetry_pkt_t tpkt;
    viz_proto_pack_telemetry(&tpkt, 7, &f, 0, 2, -12, 124, 0x07);
    uint8_t sysex[128];
    size_t slen = viz_sysex_encode((const uint8_t *)&tpkt, sizeof(tpkt), sysex, sizeof(sysex));
    usb_device_viz_feed_midi(&udev, sysex, slen);
    assert(g_telemetry_rx == 1);
    assert(g_last_telemetry.seq == 7);

    /* Feed 60x60 4bpp indexed preview frame (~1840 bytes raw) */
    uint8_t pv_raw[8 + 32 + 1800];
    pv_raw[0] = VIZ_PKT_MAGIC_0; pv_raw[1] = VIZ_PKT_MAGIC_1;
    pv_raw[2] = VIZ_PKT_VERSION; pv_raw[3] = VIZ_PKT_PREVIEW_FRAME;
    pv_raw[4] = 60; pv_raw[5] = 60; pv_raw[6] = 16; pv_raw[7] = 1;
    memset(pv_raw + 8, 0x55, sizeof(pv_raw) - 8);
    uint8_t pv_sysex[4096];
    size_t pv_slen = viz_sysex_encode(pv_raw, sizeof(pv_raw), pv_sysex, sizeof(pv_sysex));
    usb_device_viz_feed_midi(&udev, pv_sysex, pv_slen);
    assert(g_preview_rx == 1);
    assert(r.preview.active == 1 && r.preview.width == 60 && r.preview.height == 60);

    /* Send upstream control event */
    assert(usb_device_viz_send_ctrl(&udev, &g_last_ctrl));
    assert(udev.tx_events == 1);
    assert(hs->midi_tx_count >= 2);
    usb_device_viz_stop(&udev);
}

int main(void) {
    test_protocol_and_sysex();
    test_renderer_and_all_scenes();
    test_hw_ui_and_usb_device();
    printf("PASS: Milestone 1 test suite (protocol, 5 scenes + renderer, ST7789, HW UI/LEDs, USB Device)\n");
    return 0;
}
