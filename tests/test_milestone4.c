#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../src/dsp/audio_fft.h"
#include "../src/usb/usb_host_fm1.h"
#include "../src/usb/uac_host_desc.h"
#include "../src/usb/midi_uart_parser.h"
#include "../src/net/usb_ncm_net.h"
#define BLE_API static __attribute__((unused))
#include "../src/platform/fm1/ble/ble_midi.c"
#include "../src/app/fm1_viz_app.h"
#include "../src/viz/palettes.h"
#include "../src/viz/gfx.h"
#include "../src/platform/host/hal_host.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void gen_stereo_sine(int16_t *pcm, size_t frames, double freq_hz, double amp) {
    for (size_t i = 0; i < frames; i++) {
        int16_t s = (int16_t)(sin(2.0 * M_PI * freq_hz * (double)i / (double)VIZ_AUDIO_SAMPLE_RATE) * amp);
        pcm[i * 2] = s;
        pcm[i * 2 + 1] = s;
    }
}

static void test_fixed_point_fft_and_sync_delay(void) {
    audio_fft_t dsp;
    audio_fft_init(&dsp);

    int16_t pcm[VIZ_FFT_SIZE * 2];

    /* 1. Feed low-frequency 375 Hz sine (bin 2 @ 48kHz/256) -> energy in low bands */
    gen_stereo_sine(pcm, VIZ_FFT_SIZE, 375.0, 22000.0);
    assert(audio_fft_process_pcm(&dsp, pcm, VIZ_FFT_SIZE, 0));
    viz_frame_t f_lo;
    viz_frame_init(&f_lo);
    audio_fft_fill_frame(&dsp, &f_lo, 0);
    assert(f_lo.rms > 150);
    assert(f_lo.bands[1] > 80);
    assert(f_lo.bands[1] > f_lo.bands[13] * 3);
    assert(f_lo.beat_pulse > 80); /* Silence -> loud low tone triggers onset */

    /* 2. Feed high-frequency 6000 Hz sine (bin 32 @ 48kHz/256) -> energy in upper-mid/high bands */
    gen_stereo_sine(pcm, VIZ_FFT_SIZE, 6000.0, 22000.0);
    assert(audio_fft_process_pcm(&dsp, pcm, VIZ_FFT_SIZE, 0));
    viz_frame_t f_hi;
    viz_frame_init(&f_hi);
    audio_fft_fill_frame(&dsp, &f_hi, 0);
    assert(f_hi.bands[9] > 60 || f_hi.bands[10] > 60);

    /* 3. Sync delay ring buffer: push 10 distinct RMS frames and read back 80ms (~5 frames) ago */
    audio_fft_init(&dsp);
    uint8_t dummy_bands[16] = {0};
    for (uint8_t i = 1; i <= 10; i++) {
        dummy_bands[0] = (uint8_t)(i * 20);
        audio_fft_push_external(&dsp, dummy_bands, (uint8_t)(i * 20), 0);
    }
    viz_frame_t f_now, f_delayed;
    viz_frame_init(&f_now);
    viz_frame_init(&f_delayed);
    audio_fft_fill_frame(&dsp, &f_now, 0);
    audio_fft_fill_frame(&dsp, &f_delayed, 80); /* 80 / 16 = 5 frames back -> i = 5 -> rms 100 */
    assert(f_now.rms == 200);
    assert(f_delayed.rms == 100);
}

static void test_standalone_usb_host_boot_and_mode_switching(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    hs->use_sim_time = true;
    hs->sim_time_ms = 500;

    /* Scenario A: 0V VBUS on boot, no override held -> Mode 1 (USB Host Standalone, Wi-Fi OFF) */
    hs->vbus_present = false;
    static fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, true));
    assert(app.mode == FM1_MODE_USB_HOST_STANDALONE);
    assert(hs->usb_host_active == true);
    assert(hs->wifi_state == HAL_WIFI_OFF);
    assert(hs->dac_active == true);

    /* Inject UAC1 PCM from FM-1 (A) -> local FFT + CS4344 DAC pass-through */
    int16_t pcm[VIZ_FFT_SIZE * 2];
    gen_stereo_sine(pcm, VIZ_FFT_SIZE, 375.0, 20000.0);
    usb_host_fm1_on_audio(&app.usb_host, pcm, VIZ_FFT_SIZE);
    assert(hs->dac_frames_written == VIZ_FFT_SIZE);
    assert(app.dsp.frames_analyzed == 1);

    /* Inject MIDI Note On & 24-PPQN MIDI Clock from FM-1 (A) */
    uint8_t note_on[3] = { 0x90, 60, 120 };
    usb_host_fm1_on_midi(&app.usb_host, note_on, 3);
    assert(app.usb_host.last_note == 60 && app.usb_host.last_velocity == 120);

    uint8_t clk = 0xF8;
    for (int i = 0; i < 48; i++) {
        hs->sim_time_ms += 20; /* 24 ticks * 20ms = 480ms/beat -> 125 BPM */
        usb_host_fm1_on_midi(&app.usb_host, &clk, 1);
    }
    assert(app.usb_host.detected_bpm == 125);

    /* Step main loop -> renders 240x240 TFT, flushes ST7789, updates LEDs */
    fm1_viz_app_step(&app, hs->sim_time_ms);
    assert(app.frame.rms > 100);
    assert(hs->display_flushes == 1);
    assert(hs->led_commits == 1);

    /* Scenario B: Live switch from Mode 1 -> Mode 3 (SoftAP) enforcing mutual exclusion */
    assert(fm1_viz_app_switch_mode(&app, FM1_MODE_WIFI_SOFTAP));
    assert(app.mode == FM1_MODE_WIFI_SOFTAP);
    assert(hs->usb_host_active == false);
    assert(hs->dac_active == false);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);
    assert(hs->usb_device_active == true);
    assert(app.net_srv.running == true);

    /* Open GLO QR sub-view in SoftAP: kind=2 encodes WIFI:T:WPA;S:VizardFM;P:vizardfm;; (V3 = 29x29),
     * kind=1 encodes http://192.168.4.1 (V2 = 25x25), kind=0 encodes http://192.168.7.1 (V2 = 25x25) */
    app.ui.screen = UI_SCREEN_GLO_SYSTEM;
    app.ui.glo_qr_view = true;
    app.ui.glo_qr_kind = 2u;
    fm1_viz_app_step(&app, hs->sim_time_ms + 16);
    assert(app.qr_cache.size == 29);
    app.ui.glo_qr_kind = 1u;
    fm1_viz_app_step(&app, hs->sim_time_ms + 32);
    assert(app.qr_cache.size == 25);
    app.ui.glo_qr_kind = 0u;
    fm1_viz_app_step(&app, hs->sim_time_ms + 48);
    assert(app.qr_cache.size == 25);
    assert(strcmp(app.qr_cached_url, "http://192.168.7.1") == 0);

    /* Scenario C: Save Wi-Fi creds & switch sequentially to Mode 2 (STA) -> numeric IP URL */
    assert(flash_store_save_wifi_creds("StudioNet", "pw123"));
    flash_store_load_config(&app.config);
    hs->sta_should_succeed = true;
    assert(fm1_viz_app_switch_mode(&app, FM1_MODE_WIFI_STA));
    assert(app.mode == FM1_MODE_WIFI_STA);
    assert(hs->wifi_state == HAL_WIFI_STA_CONNECTED);
    assert(strcmp(app.wifi.url_str, "http://192.168.1.42") == 0);

    /* Scenario C2: STA failure stays in STA mode (no SoftAP fallback) and surfaces error */
    hs->sta_should_succeed = false;
    assert(fm1_viz_app_set_wifi_mode(&app, 2u));
    assert(app.wifi_mode == 2u);
    assert(hs->wifi_state == HAL_WIFI_STA_FAILED);
    assert(strstr(app.ui.status_url, "AP NOT FOUND") != NULL);

    /* Scenario C3: Async background STA boot -> connects cleanly while stepping frames */
    hs->sta_async_mode = true;
    assert(fm1_viz_app_set_wifi_mode(&app, 2u));
    assert(app.wifi_mode == 2u);
    assert(hs->wifi_state == HAL_WIFI_STA_CONNECTING);
    app.splash_active = false;
    fm1_viz_app_step(&app, hs->sim_time_ms + 64);
    assert(hs->wifi_state == HAL_WIFI_STA_CONNECTING);
    /* Background STA completes -> numeric IP propagates automatically to UI & toast */
    hs->wifi_state = HAL_WIFI_STA_CONNECTED;
    snprintf(hs->wifi_ip, sizeof(hs->wifi_ip), "192.168.86.149");
    snprintf(hs->wifi_err, sizeof(hs->wifi_err), "OK CH6");
    fm1_viz_app_step(&app, hs->sim_time_ms + 80);
    assert(strcmp(app.wifi.url_str, "http://192.168.86.149") == 0);
    assert(strcmp(app.ui.status_url, "http://192.168.86.149") == 0);
    /* Background STA failure (e.g. bad password) -> surfaces exact error without SoftAP fallback */
    hs->wifi_state = HAL_WIFI_STA_FAILED;
    snprintf(hs->wifi_err, sizeof(hs->wifi_err), "BAD PASSWORD");
    fm1_viz_app_step(&app, hs->sim_time_ms + 96);
    assert(app.wifi_mode == 2u);
    assert(strstr(app.ui.status_url, "BAD PASSWORD") != NULL);
    hs->sta_async_mode = false;
    fm1_viz_app_shutdown(&app);

    /* Scenario D: 0V VBUS on boot WITH GLO wireless override held -> Wireless mode (SoftAP/STA) */
    hal_host_reset();
    hs = hal_host_state();
    hs->vbus_present = false;
    hs->next_input.buttons_state = (1u << BTN_GLO);
    assert(fm1_viz_app_init(&app, 0, true));
    assert(app.mode == FM1_MODE_WIFI_SOFTAP);
    assert(hs->usb_host_active == false);
    fm1_viz_app_shutdown(&app);
}

static void test_auto_bpm_detection(void) {
    audio_fft_t dsp;
    audio_fft_init(&dsp);

    /* Feed 5 seconds of 48 kHz stereo PCM with 125 BPM kick bursts (period = 480 ms = 23040 frames) */
    const uint32_t period = 23040u;
    const uint32_t burst  = 2400u; /* 50 ms bass burst */
    int16_t pcm[256 * 2];
    for (uint32_t pos = 0; pos < 48000u * 5u; pos += 256u) {
        for (uint32_t i = 0; i < 256u; i++) {
            uint32_t s = (pos + i) % period;
            int16_t v = 0;
            if (s < burst) {
                double env = 1.0 - (double)s / (double)burst;
                v = (int16_t)(26000.0 * env * sin(2.0 * 3.1415926535 * 220.0 * (double)s / 48000.0));
            }
            pcm[i * 2u]     = v;
            pcm[i * 2u + 1] = v;
        }
        audio_fft_process_pcm(&dsp, pcm, 256u, 80);
    }

    assert(dsp.bpm_locked == true);
    assert(dsp.detected_bpm >= 122u && dsp.detected_bpm <= 128u);
}

static void test_reconnect_audio_master_sync(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    hs->use_sim_time = true;
    hs->sim_time_ms = 1000;
    hs->vbus_present = true;

    static fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, false));
    assert(app.frame.scene_id == 0u && app.frame.palette_id == 0u);

    /* Case 1: FM-1 just rebooted; BBS is processing audio (even with control_mask = BBS_AUDIO only!) -> BBS is Master */
    viz_frame_t bbs_f;
    viz_frame_init(&bbs_f);
    bbs_f.scene_id   = VIZ_SCENE_ZENITH;
    bbs_f.palette_id = 20u; /* Miami Vice */
    bbs_f.params[0]  = 185u; /* Flying Pig */
    bbs_f.params[3]  = 242u; /* Matrix Text */
    bbs_f.params[7]  = 192u; /* Zoomed in */
    bbs_f.flags      = VIZ_FLAG_FX_TRAILS | VIZ_FLAG_LFO_DRIFT;
    viz_telemetry_pkt_t pkt;
    viz_proto_pack_telemetry(&pkt, 1, &bbs_f, 0, 0, -14, 132, VIZ_CTRL_MASK_BBS_AUDIO);
    pkt.reserved[0] = 180u; /* master_gain */
    pkt.reserved[1] = VIZ_AUTO_COLORS;
    pkt.reserved[2] = 8u;   /* cycle_bars */
    pkt.reserved[3] = 0x07u;
    pkt.crc16 = viz_crc16((const uint8_t *)&pkt, sizeof(pkt) - 2u);

    uint8_t sx[128];
    size_t slen = viz_sysex_encode((const uint8_t *)&pkt, sizeof(pkt), sx, sizeof(sx));
    usb_device_viz_feed_midi(&app.usb_dev, sx, slen);
    assert(app.frame.scene_id == VIZ_SCENE_ZENITH);
    assert(app.frame.palette_id == 20u);
    assert(app.frame.params[0] == 185u && app.frame.params[3] == 242u && app.frame.params[7] == 192u);
    assert(app.config.globals.master_gain == 180u);
    assert(app.ui.auto_rand_mode == VIZ_AUTO_COLORS);
    assert(app.config.globals.auto_cycle_bars == 8u);
    assert(app.ui.bpm == 132u);

    /* Case 2: FM-1 is actively processing local audio while a Silent BBS connects (SYNC_REQ, no BBS_AUDIO) -> FM-1 is Master */
    hs->sim_time_ms += 3000; /* Simulate disconnect gap */
    int16_t pcm[VIZ_FFT_SIZE * 2];
    gen_stereo_sine(pcm, VIZ_FFT_SIZE, 375.0, 20000.0);
    assert(audio_fft_process_pcm(&app.dsp, pcm, VIZ_FFT_SIZE, 0));
    fm1_viz_app_step(&app, hs->sim_time_ms);
    uint32_t tx_before = hs->midi_tx_count;

    viz_frame_t silent_bbs_f;
    viz_frame_init(&silent_bbs_f);
    silent_bbs_f.scene_id = 0u;
    silent_bbs_f.palette_id = 0u;
    viz_proto_pack_telemetry(&pkt, 2, &silent_bbs_f, 0, 0, -96, 120, VIZ_CTRL_MASK_SYNC_REQ);
    slen = viz_sysex_encode((const uint8_t *)&pkt, sizeof(pkt), sx, sizeof(sx));
    usb_device_viz_feed_midi(&app.usb_dev, sx, slen);

    /* FM-1 retains its active state AND pushes full state upstream to BBS! */
    assert(app.frame.scene_id == VIZ_SCENE_ZENITH);
    assert(app.frame.palette_id == 20u);
    assert(hs->midi_tx_count >= tx_before + 10u);

    /* Case 3: While linked to BBS (ext_active), FM-1 must NOT double-fire Auto-Randomize on its own */
    app.frame.flags |= VIZ_FLAG_SEQ_AUTO;
    app.ui.auto_rand_mode = VIZ_AUTO_ALL;
    app.config.globals.auto_cycle_bars = 1u;
    app.ui.bpm = 120u;
    app.ui.beat_count = 0u;
    app.ui.last_beat_ms = hs->sim_time_ms;
    uint8_t locked_sc = app.frame.scene_id;
    uint8_t locked_pal = app.frame.palette_id;
    for (int b = 0; b < 8; b++) {
        hs->sim_time_ms += 500u; /* 1 beat at 120 BPM */
        app.last_ext_telemetry_ms = hs->sim_time_ms; /* Keep BBS link active */
        fm1_viz_app_step(&app, hs->sim_time_ms);
    }
    assert(app.frame.scene_id == locked_sc && app.frame.palette_id == locked_pal);

    /* Once BBS disconnects (>2s), FM-1 standalone auto-randomize fires cleanly on the bar boundary */
    hs->sim_time_ms += 2500u;
    app.ui.beat_count = 3u;
    app.ui.last_beat_ms = hs->sim_time_ms - 500u;
    fm1_viz_app_step(&app, hs->sim_time_ms);
    assert(app.frame.scene_id != locked_sc && app.frame.palette_id != locked_pal);

    /* Case 4: BBS Spin stinger must stay continuous even when telemetry timestamp is 1ms ahead of step now_ms */
    app.frame.flags &= (uint8_t)~VIZ_FLAG_SEQ_AUTO;
    app.ui.stinger_mask = 0u;
    app.ext_stinger_mask = VIZ_STINGER_CAMERA_SPIN;
    uint16_t prev_ang = 0u;
    for (int f = 0; f < 5; f++) {
        hs->sim_time_ms += 16u;
        app.last_ext_telemetry_ms = hs->sim_time_ms + 1u; /* Simulates RX 1ms into net_server_poll */
        fm1_viz_app_step(&app, hs->sim_time_ms);
        assert(app.renderer.spin_angle > prev_ang);
        prev_ang = app.renderer.spin_angle;
    }

    fm1_viz_app_shutdown(&app);
}

static void test_boot_splash(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    hs->vbus_present = true;

    fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, false));
    assert(app.splash_active == true);

    /* Frame at t=0: starts splash clock */
    fm1_viz_app_step(&app, 1000u);
    assert(app.splash_active == true);

    /* At t=+450ms: all 5 bars expanded, VizardFM fading in below brim */
    fm1_viz_app_step(&app, 1450u);
    assert(app.splash_active == true);
    uint16_t bg = viz_renderer_fb(&app.renderer)[0];
    /* Center of top mint bar (x=120, y=50) & bottom violet brim (x=120, y=134) must be lit */
    assert(viz_renderer_fb(&app.renderer)[50 * VIZ_DISP_WIDTH + 120] != bg);
    assert(viz_renderer_fb(&app.renderer)[134 * VIZ_DISP_WIDTH + 120] != bg);

    /* At t=+1000ms: wordmark region (y=154..180, x=42..197) must contain non-bg pixels */
    fm1_viz_app_step(&app, 2000u);
    assert(app.splash_active == true);
    int wm_lit = 0;
    for (int y = 154; y < 181; y++) {
        for (int x = 42; x < 198; x++) {
            if (viz_renderer_fb(&app.renderer)[y * VIZ_DISP_WIDTH + x] != bg) wm_lit++;
        }
    }
    assert(wm_lit > 400);

    /* At t=+2000ms: splash ends cleanly */
    fm1_viz_app_step(&app, 3000u);
    assert(app.splash_active == false);
    fm1_viz_app_shutdown(&app);

    /* Button skip test: pressing PLAY skips splash immediately WITHOUT toggling FREEZE */
    hal_host_reset();
    hs = hal_host_state();
    hs->vbus_present = true;
    assert(fm1_viz_app_init(&app, 0, false));
    fm1_viz_app_step(&app, 100u);
    assert(app.splash_active == true);
    uint8_t flags_before = app.frame.flags;
    hs->next_input.buttons_state = (1u << BTN_PLAY);
    fm1_viz_app_step(&app, 200u);
    assert(app.splash_active == false);
    assert(app.frame.flags == flags_before);
    fm1_viz_app_shutdown(&app);
}

static void test_page_squares_isolated_from_fx(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    hs->vbus_present = true;

    fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, false));
    app.splash_active = false;
    app.frame.scene_id = 1u; /* EYESY Orbit (uses FX_TRAILS feedback) */
    app.frame.flags = VIZ_FLAG_FX_TRAILS | VIZ_FLAG_REC_ACTIVE;
    viz_frame_set_symmetry(&app.frame, VIZ_SYM_4WAY);
    app.ui.knob_page = 0u;
    app.ui.stinger_mask = VIZ_STINGER_INVERT | VIZ_STINGER_CAMERA_SPIN;

    /* Run several frames with trails + 4-way symmetry + Invert + Spin */
    for (uint32_t i = 0; i < 4u; i++) {
        fm1_viz_app_step(&app, 5000u + i * 16u);
    }

    uint16_t expect_on  = rgb565(225, 245, 240);
    uint16_t expect_off = rgb565(46, 62, 66);
    /* 2x Page 1 square (206..213, 7..14) and Page 2 square (222..229, 7..14) must remain untouched by Invert/Spin */
    assert(hs->framebuffer[10 * VIZ_DISP_WIDTH + 209] == expect_on);
    assert(hs->framebuffer[10 * VIZ_DISP_WIDTH + 225] == expect_off);
    /* Underlying visual framebuffer must NEVER contain overlay squares */
    assert(viz_renderer_fb(&app.renderer)[10 * VIZ_DISP_WIDTH + 209] != expect_on);

    /* Switching to Page 2 swaps the lit square */
    app.ui.knob_page = 1u;
    fm1_viz_app_step(&app, 5100u);
    assert(hs->framebuffer[10 * VIZ_DISP_WIDTH + 209] == expect_off);
    assert(hs->framebuffer[10 * VIZ_DISP_WIDTH + 225] == expect_on);

    /* 2x Top-bar colored status icons + battery indicator:
     * USB Device (cyan @ 118,4), SoftAP Wi-Fi (amber @ 138,10), BLE (blue @ 157,4), Battery 87% (green @ 175,10) */
    assert(hs->framebuffer[4  * VIZ_DISP_WIDTH + 118] == rgb565(64, 225, 255));
    assert(hs->framebuffer[10 * VIZ_DISP_WIDTH + 138] == rgb565(255, 184, 77));
    assert(hs->framebuffer[4  * VIZ_DISP_WIDTH + 157] == rgb565(82, 150, 255));
    assert(hs->framebuffer[10 * VIZ_DISP_WIDTH + 175] == rgb565(64, 245, 140));

    /* Switch to USB Host + STA Error + BLE Connected + low battery (15%) -> icons & battery update distinctly */
    hs->sta_should_succeed = false;
    hs->ble_connected = true;
    hs->battery_pct = 15u;
    assert(fm1_viz_app_set_usb_role(&app, true));
    assert(fm1_viz_app_set_wifi_mode(&app, 2u));
    fm1_viz_app_step(&app, 5132u);
    assert(hs->framebuffer[4  * VIZ_DISP_WIDTH + 118] == rgb565(64, 245, 140)); /* USB Host green */
    assert(hs->framebuffer[14 * VIZ_DISP_WIDTH + 138] == rgb565(255, 72, 72));  /* STA Error red dot */
    assert(hs->framebuffer[4  * VIZ_DISP_WIDTH + 157] == rgb565(64, 225, 255)); /* BLE Connected cyan */
    assert(hs->framebuffer[10 * VIZ_DISP_WIDTH + 175] == rgb565(255, 72, 72));  /* Low battery red */

    fm1_viz_app_shutdown(&app);
}

static void test_uac1_host_descriptor_parser(void) {
    /* 1. Realistic composite M-VAVE FM-1 descriptor:
     *    - IF 0: AudioControl
     *    - IF 1: AudioStreaming IN (alt 0 idle, alt 1 = 16-bit 2ch 44.1/48k EP4 IN, alt 2 = 24-bit 2ch 44.1k EP4 IN)
     *    - IF 2: AudioStreaming OUT (alt 1 = 16-bit 2ch 44.1k EP4 OUT -> must be ignored for capture)
     *    - IF 3: MIDIStreaming (EP1 OUT + EP1 IN bulk 64B) */
    static const uint8_t fm1_cfg[] = {
        /* Config (9) */
        9, 2, 0, 0, 4, 1, 0, 0x80, 50,
        /* IF 0: AudioControl */
        9, 4, 0, 0, 0, 1, 1, 0, 0,
        /* IF 1, alt 0: AudioStreaming IN zero-bandwidth */
        9, 4, 1, 0, 0, 1, 2, 0, 0,
        /* IF 1, alt 1: AudioStreaming IN 16-bit stereo 48k & 44.1k on EP4 IN (0x84) */
        9, 4, 1, 1, 1, 1, 2, 0, 0,
        7, 0x24, 1, 1, 1, 0x01, 0x00,                               /* AS_GENERAL: PCM */
        14, 0x24, 2, 1, 2, 2, 16, 2, 0x80, 0xBB, 0x00, 0x44, 0xAC, 0x00, /* FORMAT_TYPE I: 2ch 16-bit, 48000 & 44100 */
        9, 5, 0x84, 0x05, 196, 0, 1, 0, 0,                          /* EP4 IN ISO Async, mps=196, bInterval=1 */
        7, 0x25, 1, 0x01, 0, 0, 0,                                  /* CS_ENDPOINT: Sampling Freq Control */
        /* IF 1, alt 2: AudioStreaming IN 24-bit stereo 44.1k (lower score than 16-bit alt 1) */
        9, 4, 1, 2, 1, 1, 2, 0, 0,
        7, 0x24, 1, 1, 1, 0x01, 0x00,
        11, 0x24, 2, 1, 2, 3, 24, 1, 0x44, 0xAC, 0x00,
        9, 5, 0x84, 0x05, 0x24, 1, 1, 0, 0,                         /* mps=292 */
        7, 0x25, 1, 0x00, 0, 0, 0,
        /* IF 2, alt 1: AudioStreaming OUT (0x04 -> OUT, must NOT overwrite IN) */
        9, 4, 2, 1, 1, 1, 2, 0, 0,
        7, 0x24, 1, 2, 1, 0x01, 0x00,
        11, 0x24, 2, 1, 2, 2, 16, 1, 0x44, 0xAC, 0x00,
        9, 5, 0x04, 0x09, 180, 0, 1, 0, 0,
        /* IF 3, alt 0: MIDIStreaming (EP1 OUT 0x01 + EP1 IN 0x81 bulk 64B) */
        9, 4, 3, 0, 2, 1, 3, 0, 0,
        7, 5, 0x01, 0x02, 64, 0, 0,
        7, 5, 0x81, 0x02, 64, 0, 0,
    };
    vuh_dev_t dev;
    assert(vuh_parse_config(fm1_cfg, (uint32_t)sizeof(fm1_cfg), &dev) == 1);
    assert(dev.cfg == 1u);
    assert(dev.uac_found == 1u);
    assert(dev.uac_iface == 1u && dev.uac_alt == 1u);
    assert(dev.uac_in_ep == 4u && dev.uac_mps == 196u && dev.uac_interval == 1u);
    assert(dev.uac_channels == 2u && dev.uac_subframe == 2u && dev.uac_bit_res == 16u);
    assert(dev.uac_rate == 44100u && dev.uac_sr_ctrl == 1u && dev.uac_num_rates == 2u);
    assert(dev.midi_found == 1u && dev.midi_iface == 3u);
    assert(dev.midi_in_ep == 1u && dev.midi_out_ep == 1u);

    /* 2. Audio-only 48 kHz 24-bit stereo UAC1 synth (no MIDI interface) */
    static const uint8_t uac_only_cfg[] = {
        9, 2, 0, 0, 2, 1, 0, 0x80, 50,
        9, 4, 0, 0, 0, 1, 1, 0, 0,
        9, 4, 1, 1, 1, 1, 2, 0, 0,
        7, 0x24, 1, 1, 1, 0x01, 0x00,
        11, 0x24, 2, 1, 2, 3, 24, 1, 0x80, 0xBB, 0x00,              /* 2ch 24-bit 48000 Hz */
        9, 5, 0x82, 0x05, 0x20, 1, 1, 0, 0,                         /* EP2 IN ISO, mps=288 */
    };
    assert(vuh_parse_config(uac_only_cfg, (uint32_t)sizeof(uac_only_cfg), &dev) == 1);
    assert(dev.uac_found == 1u && dev.midi_found == 0u);
    assert(dev.uac_in_ep == 2u && dev.uac_subframe == 3u && dev.uac_rate == 48000u);

    /* 3. Non-audio / non-MIDI device (HID keyboard) -> rejected cleanly */
    static const uint8_t hid_cfg[] = {
        9, 2, 0, 0, 1, 1, 0, 0x80, 50,
        9, 4, 0, 0, 1, 3, 1, 1, 0,
        7, 5, 0x81, 0x03, 8, 0, 10,
    };
    assert(vuh_parse_config(hid_cfg, (uint32_t)sizeof(hid_cfg), &dev) == 0);

    /* 4. Truncated descriptor -> safe return without OOB read */
    assert(vuh_parse_config(fm1_cfg, 15u, &dev) == 0);
}

typedef struct {
    uint32_t pkts[32];
    size_t   count;
} test_midi_cap_t;

static void capture_midi_pkt(uint32_t pkt, void *ctx) {
    test_midi_cap_t *c = (test_midi_cap_t *)ctx;
    if (c->count < 32u) c->pkts[c->count++] = pkt;
}

static void test_trs_midi_uart_parser_and_routing(void) {
    viz_midi_uart_parser_t p;
    viz_midi_uart_init(&p, 1u); /* cable 1 = 3.5 mm TRS MIDI IN */
    test_midi_cap_t cap = {0};

    /* Stream: Note On + interleaved 0xF8 Clock + Running Status Note On + SysEx (ignored) + 1-byte Program Change + CC */
    static const uint8_t stream[] = {
        0x90, 0x3C, 0xF8, 0x64,             /* Note On C4 vel 100 with Clock inside */
        0x40, 0x7F,                          /* Running status Note On E4 vel 127 */
        0xF0, 0x7E, 0x01, 0x02, 0xF8, 0xF7,  /* SysEx ignored, interleaved Clock still passes! */
        0xC0, 0x04,                          /* 1-byte Program Change -> scene 4 */
        0xB0, 0x01, 0x40,                    /* CC 1 = 64 -> param[0] = 128 */
        0xFA,                                /* MIDI Start */
    };
    viz_midi_uart_feed(&p, stream, sizeof(stream), capture_midi_pkt, &cap);
    assert(cap.count == 7u);
    /* 0: Clock 0xF8 on cable 1 */
    assert(cap.pkts[0] == (0x1Fu | (0xF8u << 8)));
    /* 1: Note On C4 vel 100 on cable 1 */
    assert(cap.pkts[1] == (0x19u | (0x90u << 8) | (0x3Cu << 16) | (0x64u << 24)));
    /* 2: Running-status Note On E4 vel 127 */
    assert(cap.pkts[2] == (0x19u | (0x90u << 8) | (0x40u << 16) | (0x7Fu << 24)));
    /* 3: Interleaved Clock inside SysEx */
    assert(cap.pkts[3] == (0x1Fu | (0xF8u << 8)));
    /* 4: Program Change 4 */
    assert(cap.pkts[4] == (0x1Cu | (0xC0u << 8) | (0x04u << 16)));
    /* 5: CC 1 = 64 */
    assert(cap.pkts[5] == (0x1Bu | (0xB0u << 8) | (0x01u << 16) | (0x40u << 24)));
    /* 6: Start 0xFA */
    assert(cap.pkts[6] == (0x1Fu | (0xFAu << 8)));

    /* Verify unified external musical MIDI routing into fm1_viz_app_t */
    hal_host_reset();
    fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, false));
    app.frame.scene_id = 0u;
    app.frame.params[0] = 0u;
    app.dsp.beat_pulse = 0u;

    const uint8_t pc[2] = { 0xC0, 0x03 };
    fm1_viz_app_on_ext_midi(&app, pc, 2u, 1000u);
    assert(app.frame.scene_id == 3u);

    const uint8_t cc1[3] = { 0xB0, 0x01, 0x7F };
    fm1_viz_app_on_ext_midi(&app, cc1, 3u, 1005u);
    assert(app.frame.params[0] == 255u);

    const uint8_t note[3] = { 0x90, 0x24, 0x78 };
    fm1_viz_app_on_ext_midi(&app, note, 3u, 1010u);
    assert(app.dsp.beat_pulse >= 240u);

    /* 48 MIDI clocks at 500ms per quarter note -> 120 BPM */
    const uint8_t clk[1] = { 0xF8 };
    for (uint32_t i = 0; i < 48u; i++) {
        fm1_viz_app_on_ext_midi(&app, clk, 1u, 2000u + (i * 500u) / 24u);
    }
    assert(app.ui.bpm >= 118u && app.ui.bpm <= 122u);
    fm1_viz_app_shutdown(&app);
}

static viz_worker_fn_t s_mock_fn;
static uint32_t        s_mock_arg;
static bool            s_mock_fail;
static int mock_worker_run(viz_worker_fn_t fn, uint32_t arg) {
    s_mock_fn = fn;
    s_mock_arg = arg;
    return 1;
}
static int mock_worker_wait(void) {
    if (s_mock_fail) return -1;
    if (s_mock_fn) s_mock_fn(s_mock_arg);
    return 0;
}

static void test_dual_core_renderer_and_fallback(void) {
    static viz_renderer_t r_single, r_dual, r_fb;
    viz_renderer_init(&r_single);
    viz_renderer_init(&r_dual);
    viz_renderer_init(&r_fb);

    viz_frame_t frame;
    viz_frame_init(&frame);
    frame.scene_id = 3u;
    frame.palette_id = 4u;
    frame.rms = 180u;
    frame.beat_pulse = 200u;
    viz_frame_set_symmetry(&frame, VIZ_SYM_4WAY);
    uint16_t stingers = VIZ_STINGER_CAMERA_SPIN | VIZ_STINGER_RGB_SPLIT |
                        VIZ_STINGER_SOLARIZE | VIZ_STINGER_MIRROR_X |
                        VIZ_STINGER_PHOSPHOR_FLASH;

    /* 1. Single-core reference */
    viz_renderer_render_frame(&r_single, &frame, stingers, 200u, 1000u);
    viz_renderer_copy_to_display(&r_single);

    /* 2. Dual-core worker path -> bit-exact match */
    s_mock_fail = false;
    viz_renderer_set_worker(&r_dual, mock_worker_run, mock_worker_wait);
    viz_renderer_render_frame(&r_dual, &frame, stingers, 200u, 1000u);
    viz_renderer_copy_to_display(&r_dual);
    assert(r_dual.dual_core_jobs >= 6u);
    assert(memcmp(viz_renderer_fb(&r_single), viz_renderer_fb(&r_dual), VIZ_DISP_FB_BYTES) == 0);

    /* 3. Worker retirement/fallback path -> CPU0 completes bottom band cleanly with bit-exact match */
    s_mock_fail = true;
    viz_renderer_set_worker(&r_fb, mock_worker_run, mock_worker_wait);
    viz_renderer_render_frame(&r_fb, &frame, stingers, 200u, 1000u);
    viz_renderer_copy_to_display(&r_fb);
    assert(r_fb.dual_core_jobs == 0u);
    assert(memcmp(viz_renderer_fb(&r_single), viz_renderer_fb(&r_fb), VIZ_DISP_FB_BYTES) == 0);
}

typedef struct {
    uint8_t  last_frame[USB_NCM_ETH_MAX];
    uint32_t last_len;
    uint32_t count;
} test_ncm_cap_t;

static bool capture_ncm_tx(void *ctx, const uint8_t *eth, uint32_t len) {
    test_ncm_cap_t *c = (test_ncm_cap_t *)ctx;
    if (len > sizeof(c->last_frame)) return false;
    memcpy(c->last_frame, eth, len);
    c->last_len = len;
    c->count++;
    return true;
}

static uint16_t test_ip_csum(const uint8_t *p, uint32_t n) {
    uint32_t s = 0u;
    for (uint32_t i = 0; i + 1u < n; i += 2u) s += ((uint32_t)p[i] << 8) | p[i + 1u];
    while (s >> 16) s = (s & 0xFFFFu) + (s >> 16);
    return (uint16_t)(~s & 0xFFFFu);
}

static void test_usb_ncm_wired_bbs(void) {
    static usb_ncm_net_t ncm;
    test_ncm_cap_t cap = {0};
    const uint8_t dev_mac[6]  = { 0x02, 0x56, 0x49, 0x5A, 0x46, 0x4D };
    const uint8_t host_mac[6] = { 0x02, 0x56, 0x49, 0x5A, 0x46, 0x4E };
    usb_ncm_net_init(&ncm, dev_mac, 80u, NULL, capture_ncm_tx, &cap);

    /* 1. ARP Who-Has 192.168.7.1 -> ARP Reply with dev_mac */
    uint8_t arp[42] = {0};
    memset(arp, 0xFF, 6);
    memcpy(arp + 6, host_mac, 6);
    arp[12] = 0x08; arp[13] = 0x06;
    arp[15] = 1; arp[16] = 0x08; arp[18] = 6; arp[19] = 4; arp[21] = 1;
    memcpy(arp + 22, host_mac, 6);
    arp[28] = 192; arp[29] = 168; arp[30] = 7; arp[31] = 2;
    arp[38] = 192; arp[39] = 168; arp[40] = 7; arp[41] = 1;
    usb_ncm_net_rx_eth(&ncm, arp, sizeof(arp), 100u);
    assert(ncm.arp_replies == 1u);
    assert(cap.last_len == 42u && cap.last_frame[21] == 2u);
    assert(memcmp(cap.last_frame + 22, dev_mac, 6) == 0);

    /* 2. ICMP Echo Request -> Echo Reply */
    uint8_t icmp[14 + 20 + 12] = {0};
    memcpy(icmp, dev_mac, 6); memcpy(icmp + 6, host_mac, 6);
    icmp[12] = 0x08; icmp[13] = 0x00;
    uint8_t *ip = icmp + 14;
    ip[0] = 0x45; ip[3] = 32; ip[8] = 64; ip[9] = 1;
    ip[12] = 192; ip[13] = 168; ip[14] = 7; ip[15] = 2;
    ip[16] = 192; ip[17] = 168; ip[18] = 7; ip[19] = 1;
    uint16_t cs = test_ip_csum(ip, 20u);
    ip[10] = (uint8_t)(cs >> 8); ip[11] = (uint8_t)(cs & 0xFFu);
    ip[20] = 8u; /* Echo Request */
    ip[28] = 'V'; ip[29] = 'I'; ip[30] = 'Z'; ip[31] = '!';
    usb_ncm_net_rx_eth(&ncm, icmp, sizeof(icmp), 110u);
    assert(ncm.icmp_replies == 1u);
    assert(cap.last_frame[34] == 0u); /* Echo Reply */

    /* 3. DHCP DISCOVER -> DHCPOFFER (192.168.7.2, no gateway opt 3) */
    uint8_t dhcp[14 + 20 + 8 + 248] = {0};
    memset(dhcp, 0xFF, 6); memcpy(dhcp + 6, host_mac, 6);
    dhcp[12] = 0x08; dhcp[13] = 0x00;
    ip = dhcp + 14;
    ip[0] = 0x45; ip[2] = (uint8_t)((20 + 8 + 248) >> 8); ip[3] = (uint8_t)((20 + 8 + 248) & 0xFFu);
    ip[8] = 64; ip[9] = 17;
    ip[16] = 255; ip[17] = 255; ip[18] = 255; ip[19] = 255;
    cs = test_ip_csum(ip, 20u);
    ip[10] = (uint8_t)(cs >> 8); ip[11] = (uint8_t)(cs & 0xFFu);
    uint8_t *udp = ip + 20;
    udp[1] = 68; udp[3] = 67;
    udp[4] = (uint8_t)((8 + 248) >> 8); udp[5] = (uint8_t)((8 + 248) & 0xFFu);
    uint8_t *bootp = udp + 8;
    bootp[0] = 1; bootp[1] = 1; bootp[2] = 6;
    bootp[4] = 0x12; bootp[5] = 0x34; bootp[6] = 0x56; bootp[7] = 0x78;
    bootp[10] = 0x80; /* broadcast flag */
    memcpy(bootp + 28, host_mac, 6);
    bootp[236] = 0x63; bootp[237] = 0x82; bootp[238] = 0x53; bootp[239] = 0x63;
    bootp[240] = 53; bootp[241] = 1; bootp[242] = 1; bootp[243] = 255;
    usb_ncm_net_rx_eth(&ncm, dhcp, sizeof(dhcp), 120u);
    assert(ncm.dhcp_replies == 1u);
    /* Verify offered IP = 192.168.7.2 at BOOTP yiaddr (14 + 20 + 8 + 16 = 58) */
    assert(cap.last_frame[58] == 192 && cap.last_frame[59] == 168 &&
           cap.last_frame[60] == 7 && cap.last_frame[61] == 2);

    /* 4. mDNS query for vizard.local -> A record 192.168.7.1 */
    uint8_t mdns[14 + 20 + 8 + 30] = {0};
    memcpy(mdns + 6, host_mac, 6);
    mdns[12] = 0x08; mdns[13] = 0x00;
    ip = mdns + 14;
    ip[0] = 0x45; ip[3] = 20 + 8 + 30; ip[8] = 64; ip[9] = 17;
    ip[12] = 192; ip[13] = 168; ip[14] = 7; ip[15] = 2;
    ip[16] = 224; ip[17] = 0; ip[18] = 0; ip[19] = 251;
    cs = test_ip_csum(ip, 20u);
    ip[10] = (uint8_t)(cs >> 8); ip[11] = (uint8_t)(cs & 0xFFu);
    udp = ip + 20;
    udp[0] = 0x14; udp[1] = 0xE9; udp[2] = 0x14; udp[3] = 0xE9; udp[5] = 8 + 30;
    uint8_t *dns = udp + 8;
    dns[5] = 1; /* QDCOUNT=1 */
    dns[12] = 6; memcpy(dns + 13, "vizard", 6);
    dns[19] = 5; memcpy(dns + 20, "local", 5);
    dns[25] = 0; dns[27] = 1; dns[29] = 1;
    usb_ncm_net_rx_eth(&ncm, mdns, sizeof(mdns), 130u);
    assert(ncm.mdns_replies == 1u);

    /* 5. TCP SYN to port 80 -> SYN-ACK from mini_tcp */
    uint8_t syn[14 + 20 + 20] = {0};
    memcpy(syn, dev_mac, 6); memcpy(syn + 6, host_mac, 6);
    syn[12] = 0x08; syn[13] = 0x00;
    ip = syn + 14;
    ip[0] = 0x45; ip[3] = 40; ip[8] = 64; ip[9] = 6;
    ip[12] = 192; ip[13] = 168; ip[14] = 7; ip[15] = 2;
    ip[16] = 192; ip[17] = 168; ip[18] = 7; ip[19] = 1;
    cs = test_ip_csum(ip, 20u);
    ip[10] = (uint8_t)(cs >> 8); ip[11] = (uint8_t)(cs & 0xFFu);
    uint8_t *tcp = ip + 20;
    tcp[0] = 0xC0; tcp[1] = 0x01; tcp[3] = 80; /* src 49153 -> dst 80 */
    tcp[12] = 0x50; tcp[13] = 0x02; /* SYN */
    tcp[14] = 0x20; tcp[15] = 0x00;
    uint32_t tx_before = cap.count;
    usb_ncm_net_rx_eth(&ncm, syn, sizeof(syn), 140u);
    assert(cap.count == tx_before + 1u);
    assert((cap.last_frame[14 + 20 + 13] & 0x12u) == 0x12u); /* SYN + ACK */
    usb_ncm_net_stop(&ncm);
}

static void ble_sink_capture(void *ctx, uint32_t pkt, uint16_t ts) {
    (void)ts;
    test_midi_cap_t *c = (test_midi_cap_t *)ctx;
    if (c->count < 32u) c->pkts[c->count++] = pkt;
}

static void test_ble_midi_decoder_and_routing(void) {
    struct ble_midi_dec dec;
    ble_midi_dec_reset(&dec);
    test_midi_cap_t cap = {0};

    /* Standard BLE-MIDI 1.0 packet: header 0x80 (ts hi=0), then:
     *   0x81 0x90 0x3C 0x70  (Note On C4 vel 112 @ ts=1)
     *   0x82 0xF8            (Clock @ ts=2)
     *   0x83 0xB0 0x02 0x50  (CC 2 = 80 @ ts=3)
     *   0x84 0xC0 0x05       (Program Change 5 @ ts=4) */
    static const uint8_t ble_pkt[] = {
        0x80,
        0x81, 0x90, 0x3C, 0x70,
        0x82, 0xF8,
        0x83, 0xB0, 0x02, 0x50,
        0x84, 0xC0, 0x05,
    };
    assert(ble_midi_dec(&dec, ble_pkt, (uint16_t)sizeof(ble_pkt), ble_sink_capture, &cap) == 1);
    assert(ble_midi_last_ts(ble_pkt, (uint16_t)sizeof(ble_pkt)) == 4u);
    assert(cap.count == 4u);

    hal_host_reset();
    fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, false));
    app.frame.scene_id = 0u;
    app.frame.params[1] = 0u;
    app.dsp.beat_pulse = 0u;

    for (size_t i = 0; i < cap.count; i++) {
        uint32_t pkt = cap.pkts[i];
        uint8_t cin = (uint8_t)(pkt & 0x0Fu);
        uint8_t bytes[3] = { (uint8_t)(pkt >> 8), (uint8_t)(pkt >> 16), (uint8_t)(pkt >> 24) };
        size_t n = (cin == 0xFu) ? 1u : (cin == 0xCu || cin == 0xDu) ? 2u : 3u;
        fm1_viz_app_on_ext_midi(&app, bytes, n, 1000u + (uint32_t)i);
    }
    assert(app.dsp.beat_pulse >= 220u);
    assert(app.frame.params[1] == 160u);
    assert(app.frame.scene_id == 5u);

    /* Bidirectional BLE-MIDI SysEx in USB Host mode:
     * 1) Downstream BBS -> FM-1 telemetry SysEx updates scene, palette & BPM even in USB Host mode */
    assert(fm1_viz_app_set_usb_role(&app, true));
    viz_frame_t tf = {0};
    tf.scene_id = 3u;
    tf.palette_id = 4u;
    tf.rms = 180u;
    viz_telemetry_pkt_t tpkt;
    viz_proto_pack_telemetry(&tpkt, 7u, &tf, 0u, 0u, -12, 132u,
                             (uint8_t)(VIZ_CTRL_MASK_SCENE_PAL | VIZ_CTRL_MASK_BBS_AUDIO));
    uint8_t sx[128];
    size_t slen = viz_sysex_encode((const uint8_t *)&tpkt, sizeof(tpkt), sx, sizeof(sx));
    assert(slen > 10u);
    for (size_t i = 0; i < slen; i += 3u) {
        size_t chunk = (slen - i >= 3u) ? 3u : (slen - i);
        fm1_viz_app_on_ble_sysex(&app, sx + i, chunk);
    }
    assert(app.frame.scene_id == 3u);
    assert(app.frame.palette_id == 4u);
    assert(app.ui.bpm == 132u);

    /* 2) Upstream FM-1 -> BBS control SysEx over BLE-MIDI when BLE central is connected */
    hal_host_state_t *hs = hal_host_state();
    hs->ble_enabled = true;
    hs->ble_connected = true;
    hs->ble_midi_tx_count = 0u;
    app.splash_active = false;
    memset(&hs->next_input, 0, sizeof(hs->next_input));
    hs->next_input.master_pot = 128;
    hs->next_input.encoder_delta[ENC_PRESETS] = 1;
    fm1_viz_app_step(&app, 1100u);
    assert(hs->ble_midi_tx_count > 0u);
    uint8_t raw_ctrl[32];
    size_t rlen = viz_sysex_decode(hs->last_ble_midi_tx, hs->last_ble_midi_tx_len, raw_ctrl, sizeof(raw_ctrl));
    assert(rlen == sizeof(viz_ctrl_pkt_t));
    assert(raw_ctrl[3] == VIZ_PKT_CONTROL_EVENT);
    assert(raw_ctrl[4] == VIZ_CTRL_SCENE);

    /* 3) Wi-Fi STA provisioning over BLE-MIDI SysEx saves credentials to flash & schedules STA join */
    uint8_t wraw[128];
    size_t wlen = viz_proto_pack_wifi_creds(wraw, sizeof(wraw), "BLE_Net_2G", "blePass#42");
    assert(wlen > 10u);
    uint8_t wsx[160];
    size_t wslen = viz_sysex_encode(wraw, wlen, wsx, sizeof(wsx));
    assert(wslen > 10u && wslen < sizeof(app.ble_sysex_buf));
    app.pending_sta_connect_ms = 0u;
    for (size_t i = 0; i < wslen; i += 3u) {
        size_t chunk = (wslen - i >= 3u) ? 3u : (wslen - i);
        fm1_viz_app_on_ble_sysex(&app, wsx + i, chunk);
    }
    assert(strcmp(app.config.wifi_ssid, "BLE_Net_2G") == 0);
    assert(strcmp(app.config.wifi_pass, "blePass#42") == 0);
    assert(app.pending_sta_connect_ms != 0u);

    /* 4) Wi-Fi STA provisioning over USB-C WebMIDI SysEx also works cleanly */
    assert(fm1_viz_app_set_usb_role(&app, false));
    wlen = viz_proto_pack_wifi_creds(wraw, sizeof(wraw), "USB_Net_2G", "usbPass99");
    wslen = viz_sysex_encode(wraw, wlen, wsx, sizeof(wsx));
    usb_device_viz_feed_midi(&app.usb_dev, wsx, wslen);
    assert(strcmp(app.config.wifi_ssid, "USB_Net_2G") == 0);
    assert(strcmp(app.config.wifi_pass, "usbPass99") == 0);
    fm1_viz_app_shutdown(&app);
}

static void test_wireless_power_and_glo_menu(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    hs->use_sim_time = true;
    hs->sim_time_ms = 500;
    hs->vbus_present = true;
    hs->usb_ncm_ready = true;
    hs->wifi_clients = 0;

    fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, false));
    assert(app.mode == FM1_MODE_WIFI_SOFTAP);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);
    assert(hs->ble_enabled == true);
    assert(hs->ble_fast_adv == true);
    assert(hs->wifi_fast_beacon == true);

    /* Dismiss boot splash */
    app.splash_active = false;
    uint8_t orig_scene = app.frame.scene_id;
    uint8_t orig_p0    = app.frame.params[0];

    /* 1. Short-press GLO opens settings menu immediately */
    memset(&hs->next_input, 0, sizeof(hs->next_input));
    hs->next_input.master_pot = 128;
    hs->next_input.buttons_state = (1u << BTN_GLO);
    fm1_viz_app_step(&app, 1000);
    assert(app.ui.screen == UI_SCREEN_GLO_SYSTEM);
    assert(app.ui.glo_sel == GLO_ITEM_MODE);

    /* 2. Navigate with PRESETS encoder to WIFI (row 1) -> does NOT change scene underneath */
    hs->next_input.buttons_state = 0;
    hs->next_input.encoder_delta[ENC_PRESETS] = 1;
    fm1_viz_app_step(&app, 1050);
    assert(app.ui.glo_sel == GLO_ITEM_WIFI);
    assert(app.frame.scene_id == orig_scene);

    /* Step WIFI from SOFTAP(1) -> OFF(0) via OCT- -> Wi-Fi RF powers off, USB NCM stays active */
    hs->next_input.encoder_delta[ENC_PRESETS] = 0;
    hs->next_input.buttons_state = (1u << BTN_OCT_MINUS);
    fm1_viz_app_step(&app, 1100);
    assert(app.wifi_mode == 0u);
    assert(app.config.globals.wifi_enabled == 0u);
    assert(hs->wifi_state == HAL_WIFI_OFF);
    assert(app.net_srv.running == true);
    assert(strcmp(app.ui.status_url, "http://192.168.7.1") == 0);

    /* Step WIFI from OFF(0) -> SOFTAP(1) via SEL (BTN_TEMPO_AUX) */
    hs->next_input.buttons_state = 0;
    fm1_viz_app_step(&app, 1120);
    hs->next_input.buttons_state = (1u << BTN_TEMPO_AUX);
    fm1_viz_app_step(&app, 1150);
    assert(app.wifi_mode == 1u);
    assert(app.config.globals.wifi_enabled == 1u);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);

    /* 3. Navigate with KNOB 1 to BLE MIDI (row 2) -> does NOT mutate params[0] */
    hs->next_input.buttons_state = 0;
    hs->next_input.encoder_delta[ENC_KNOB1] = 1;
    fm1_viz_app_step(&app, 1200);
    assert(app.ui.glo_sel == GLO_ITEM_BLE);
    assert(app.frame.params[0] == orig_p0);

    /* Toggle BLE MIDI OFF -> hal_ble_is_enabled() becomes false & persists in flash */
    hs->next_input.encoder_delta[ENC_KNOB1] = 0;
    hs->next_input.buttons_state = (1u << BTN_TEMPO_AUX);
    fm1_viz_app_step(&app, 1250);
    assert(app.config.globals.ble_enabled == 0u);
    assert(hs->ble_enabled == false);
    fm1_stored_config_t reloaded;
    flash_store_load_config(&reloaded);
    assert(reloaded.globals.ble_enabled == 0u);

    /* Navigate to AUDIO THRU (row 3): muted by default, toggle ON & verify flash persistence */
    assert(app.config.globals.audio_thru == 0u);
    assert(hs->audio_thru == false);
    hs->next_input.buttons_state = 0;
    hs->next_input.encoder_delta[ENC_PRESETS] = 1;
    fm1_viz_app_step(&app, 1280);
    assert(app.ui.glo_sel == GLO_ITEM_AUDIO_THRU);
    hs->next_input.encoder_delta[ENC_PRESETS] = 0;
    hs->next_input.buttons_state = (1u << BTN_TEMPO_AUX);
    fm1_viz_app_step(&app, 1290);
    assert(app.config.globals.audio_thru == 1u);
    assert(hs->audio_thru == true);
    flash_store_load_config(&reloaded);
    assert(reloaded.globals.audio_thru == 1u);

    /* Navigate to USB ECO (row 4) then QR CODES (row 5) and open QR view */
    hs->next_input.buttons_state = 0;
    hs->next_input.encoder_delta[ENC_PRESETS] = 1;
    fm1_viz_app_step(&app, 1300);
    assert(app.ui.glo_sel == GLO_ITEM_USB_ECO);
    hs->next_input.encoder_delta[ENC_PRESETS] = 1;
    fm1_viz_app_step(&app, 1350);
    assert(app.ui.glo_sel == GLO_ITEM_QR);
    hs->next_input.encoder_delta[ENC_PRESETS] = 0;
    hs->next_input.buttons_state = (1u << BTN_TEMPO_AUX);
    fm1_viz_app_step(&app, 1400);
    assert(app.ui.glo_qr_view == true);
    assert(app.ui.glo_qr_kind == 2u); /* SoftAP active -> defaults to Join SoftAP QR */

    /* Short-press GLO exits menu straight back to Canvas */
    hs->next_input.buttons_state = (1u << BTN_GLO);
    fm1_viz_app_step(&app, 1450);
    assert(app.ui.screen == UI_SCREEN_CANVAS);
    assert(app.ui.glo_qr_view == false);
    hs->next_input.buttons_state = 0;

    /* 4. USB Eco auto-off SoftAP after 30s when USB-C wired & 0 Wi-Fi clients */
    fm1_viz_app_step(&app, 2000);  /* starts 30s timer */
    assert(app.wifi_auto_paused == false);
    fm1_viz_app_step(&app, 32500); /* 30.5s later -> SoftAP pauses */
    assert(app.wifi_auto_paused == true);
    assert(hs->wifi_state == HAL_WIFI_OFF);

    /* Unplugging USB automatically re-wakes SoftAP */
    hs->usb_ncm_ready = false;
    hs->usb_device_active = false;
    fm1_viz_app_step(&app, 33000);
    assert(app.wifi_auto_paused == false);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);

    /* 5. Adaptive idle BLE adv & SoftAP beacons after 60s boot window */
    fm1_viz_app_step(&app, 65000);
    assert(hs->ble_fast_adv == false);
    assert(hs->wifi_fast_beacon == false);
    /* Wi-Fi client joins -> fast beacon resumes */
    hs->wifi_clients = 1;
    fm1_viz_app_step(&app, 65500);
    assert(hs->wifi_fast_beacon == true);
    /* Opening GLO -> fast BLE adv resumes */
    hs->wifi_clients = 0;
    hs->next_input.buttons_state = (1u << BTN_GLO);
    fm1_viz_app_step(&app, 66000);
    assert(app.ui.screen == UI_SCREEN_GLO_SYSTEM);
    assert(hs->ble_fast_adv == true);
    assert(hs->wifi_fast_beacon == true);

    /* 6. Decoupled USB HOST + Wi-Fi SoftAP simultaneously: switching USB ROLE to HOST keeps Wi-Fi & BBS alive! */
    assert(fm1_viz_app_set_usb_role(&app, true));
    assert(app.usb_host_mode == true);
    assert(hs->usb_host_active == true);
    assert(hs->usb_device_active == false);
    assert(app.wifi_mode == 1u);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);
    assert(app.net_srv.running == true);
    /* Close GLO and verify USB Eco does NOT pause Wi-Fi while in USB Host mode */
    hs->next_input.buttons_state = 0;
    fm1_viz_app_step(&app, 66100);
    hs->next_input.buttons_state = (1u << BTN_GLO);
    fm1_viz_app_step(&app, 66200);
    assert(app.ui.screen == UI_SCREEN_CANVAS);
    hs->next_input.buttons_state = 0;
    fm1_viz_app_step(&app, 66500);
    fm1_viz_app_step(&app, 100000);
    assert(app.wifi_auto_paused == false);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);

    /* 7. Idle-Host -> PC Device Dual-Role Auto-Probe (DRP):
     *    a) In USB Host + Wi-Fi SoftAP, PC detection switches to Device while preserving Wi-Fi & BBS */
    hs->usb_drp_pc_detected = true;
    fm1_viz_app_step(&app, 100100);
    assert(hs->usb_drp_pc_detected == false);
    assert(app.usb_host_mode == false);
    assert(hs->usb_host_active == false);
    assert(hs->usb_device_active == true);
    assert(app.wifi_mode == 1u);
    assert(hs->wifi_state == HAL_WIFI_SOFTAP_ACTIVE);
    assert(app.net_srv.running == true);

    /*    b) In Standalone USB Host (Wi-Fi OFF), PC detection switches to Device & starts USB NCM net_srv */
    assert(fm1_viz_app_switch_mode(&app, FM1_MODE_USB_HOST_STANDALONE));
    assert(app.usb_host_mode == true);
    assert(app.wifi_mode == 0u);
    assert(app.net_srv.running == false);

    /*    c) Local FM-1 Auto-BPM still updates while BBS is connected without browser audio */
    app.last_ext_telemetry_ms = 100150u;
    app.last_bbs_audio_ms     = 0u;
    app.dsp.bpm_locked        = true;
    app.dsp.detected_bpm      = 134u;
    app.ui.bpm                = 120u;
    fm1_viz_app_step(&app, 100180);
    assert(app.ui.bpm == 134u);

    hs->usb_drp_pc_detected = true;
    fm1_viz_app_step(&app, 100200);
    assert(app.usb_host_mode == false);
    assert(hs->usb_host_active == false);
    assert(hs->usb_device_active == true);
    assert(app.wifi_mode == 0u);
    assert(app.net_srv.running == true);
    assert(strcmp(app.ui.status_url, "http://192.168.7.1") == 0);

    fm1_viz_app_shutdown(&app);
}

static void test_boot_to_saved_look_and_version_stamp(void) {
    hal_host_reset();
    hal_host_state_t *hs = hal_host_state();
    hs->use_sim_time = true;
    hs->sim_time_ms = 1000;
    hs->vbus_present = true;

    static fm1_viz_app_t app;
    assert(fm1_viz_app_init(&app, 0, false));
    /* Fresh boot -> default Vizard Hat (scene 0) and boot_preset_slot == 0xFF */
    assert(app.frame.scene_id == 0u);
    assert(app.config.globals.boot_preset_slot == 0xFFu);

    /* Customize scene + palette + params, then Hold SAVE + Black Key 4 (C#4 = key idx 8 = slot 3) to save & pin boot look */
    app.splash_active = false;
    app.frame.scene_id = VIZ_SCENE_ZENITH;
    app.frame.palette_id = 20u;
    app.frame.params[0] = 185u;
    app.frame.params[7] = 164u;
    hs->next_input.buttons_state = (1u << BTN_SAVE);
    hs->next_input.keys_state    = (1u << 8);
    fm1_viz_app_step(&app, 1050);
    hs->next_input.buttons_state = 0;
    hs->next_input.keys_state    = 0;
    fm1_viz_app_step(&app, 1100);
    assert(app.config.globals.boot_preset_slot == 3u);

    /* Verify /api/status JSON includes v1.0.0 version stamp */
    char status_json[512] = {0};
    assert(app.net_srv.cb.on_get_status_json != NULL);
    app.net_srv.cb.on_get_status_json(status_json, sizeof(status_json), app.net_srv.cb.ctx);
    assert(strstr(status_json, "\"version\":\"" FM1_VIZ_VERSION_STR "\"") != NULL);

    /* Simulated reboot (preserve flash partitions, re-init app) -> restores slot 3 look automatically! */
    fm1_viz_app_shutdown(&app);
    assert(fm1_viz_app_init(&app, 0, false));
    assert(app.config.globals.boot_preset_slot == 3u);
    assert(app.frame.scene_id == VIZ_SCENE_ZENITH);
    assert(app.frame.palette_id == 20u);
    assert(app.frame.params[0] == 185u && app.frame.params[7] == 164u);
    assert(app.ui.active_preset_slot == 3);
    fm1_viz_app_shutdown(&app);
}

int main(void) {
    test_fixed_point_fft_and_sync_delay();
    test_auto_bpm_detection();
    test_standalone_usb_host_boot_and_mode_switching();
    test_reconnect_audio_master_sync();
    test_boot_splash();
    test_page_squares_isolated_from_fx();
    test_uac1_host_descriptor_parser();
    test_trs_midi_uart_parser_and_routing();
    test_dual_core_renderer_and_fallback();
    test_usb_ncm_wired_bbs();
    test_ble_midi_decoder_and_routing();
    test_wireless_power_and_glo_menu();
    test_boot_to_saved_look_and_version_stamp();
    printf("PASS: Milestone 4 & End-to-End integration test suite (Q15 FFT, Auto-BPM, sync delay, USB Host Mode 1, UAC1+MIDI parser, TRS MIDI UART, CPU1 dual-core renderer, USB CDC-NCM BBS, BLE-MIDI decoder, wireless power saving & GLO settings menu, Mode 2/3 switching, audio-master sync, boot splash, boot-to-saved-look, overlay isolation)\n");
    return 0;
}
