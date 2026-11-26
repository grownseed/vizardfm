#include "fm1_viz_app.h"
#include "../hal/hal.h"
#include "../viz/palettes.h"
#include <stdio.h>
#include <string.h>

/* ---------- Shared Telemetry / Control Callbacks ---------- */
static void on_incoming_telemetry(const viz_telemetry_pkt_t *pkt, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    app->last_ext_telemetry_ms = hal_millis();
    app->ext_stinger_mask = pkt->stingers;

    audio_fft_push_external(&app->dsp, pkt->frame.bands, pkt->frame.rms, pkt->frame.beat_pulse);

    if (pkt->control_mask & 0x01u) {
        app->frame.scene_id   = pkt->frame.scene_id;
        app->frame.palette_id = pkt->frame.palette_id;
    }
    if (pkt->control_mask & 0x02u) {
        memcpy(app->frame.params, pkt->frame.params, sizeof(app->frame.params));
    }
    if (pkt->control_mask & 0x04u) {
        app->frame.flags = pkt->frame.flags;
    }
    if (pkt->bpm >= 40u && pkt->bpm <= 240u) {
        app->ui.bpm = pkt->bpm;
    }
    hw_ui_set_recording_state(&app->ui, &app->frame, pkt->rec_state == 2u);
}

static void on_incoming_preset(const viz_user_preset_t *preset, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    if (flash_store_save_preset(preset)) {
        if (preset->palette_id == 0x80u) {
            uint8_t user_slot = (uint8_t)(preset->slot_id % (VIZ_MAX_PALETTES - VIZ_BUILTIN_PALETTES));
            viz_palette_set_user(user_slot, preset->name, preset->custom_pal);
            app->frame.palette_id = (uint8_t)(VIZ_BUILTIN_PALETTES + user_slot);
        } else {
            app->frame.palette_id = preset->palette_id;
        }
        app->frame.scene_id = preset->scene_id;
        memcpy(app->frame.params, preset->params, sizeof(app->frame.params));
        app->frame.flags = preset->flags;
        hw_ui_show_toast(&app->ui, "PRESET LOADED", preset->name, hal_millis());
    }
}

static void on_incoming_preview(const uint8_t *raw_pkt, size_t len, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    viz_proto_parse_preview(raw_pkt, len, &app->renderer.preview, hal_millis());
}

static void on_incoming_rec_state(uint8_t rec_state, int8_t threshold_db, void *ctx) {
    (void)threshold_db;
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    hw_ui_set_recording_state(&app->ui, &app->frame, rec_state == 2u);
}

static bool on_wifi_provision(const char *ssid, const char *pass, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    if (flash_store_save_wifi_creds(ssid, pass)) {
        flash_store_load_config(&app->config);
        hw_ui_show_toast(&app->ui, "WIFI SAVED", ssid, hal_millis());
        return true;
    }
    return false;
}

static void on_status_json(char *buf, size_t cap, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    snprintf(buf, cap,
             "{\"product\":\"%s\",\"mode\":%d,\"ip\":\"%s\",\"url\":\"%s\",\"battery\":%u,\"scene\":%u,\"palette\":%u}",
             FM1_VIZ_PRODUCT_STRING, (int)app->mode, app->wifi.ip_str, app->wifi.url_str,
             hal_battery_percent(), app->frame.scene_id, app->frame.palette_id);
}

static void on_ui_ctrl_event(const viz_ctrl_pkt_t *evt, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    if (app->mode != FM1_MODE_USB_HOST_STANDALONE) {
        net_server_broadcast_ctrl(&app->net_srv, evt);
        usb_device_viz_send_ctrl(&app->usb_dev, evt);
    }
}

static void on_ui_save_preset(uint8_t slot, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    char name[24];
    snprintf(name, sizeof(name), "SNAP %u", slot + 1u);
    flash_store_snapshot_frame(slot, &app->frame, name);
}

static bool on_ui_load_preset(uint8_t slot, viz_frame_t *frame, char *name_out, size_t name_cap, void *ctx) {
    (void)ctx;
    viz_user_preset_t p;
    if (!flash_store_load_preset(slot, &p)) return false;
    frame->scene_id = p.scene_id;
    if (p.palette_id == 0x80u) {
        uint8_t user_slot = (uint8_t)(p.slot_id % (VIZ_MAX_PALETTES - VIZ_BUILTIN_PALETTES));
        viz_palette_set_user(user_slot, p.name, p.custom_pal);
        frame->palette_id = (uint8_t)(VIZ_BUILTIN_PALETTES + user_slot);
    } else {
        frame->palette_id = p.palette_id;
    }
    memcpy(frame->params, p.params, sizeof(frame->params));
    frame->flags = p.flags;
    if (name_out && name_cap) snprintf(name_out, name_cap, "%s", p.name);
    return true;
}

static void on_ui_mode_req(fm1_op_mode_t new_mode, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    fm1_viz_app_switch_mode(app, new_mode);
}

static void on_ui_global_cfg(const viz_global_cfg_t *cfg, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    app->config.globals = *cfg;
    usb_host_fm1_set_smoothing(&app->usb_host, cfg->fft_smoothing);
}

static void on_ui_draw_qr(uint16_t *fb, int x, int y, int size, const char *url, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    if (!url || url[0] == '\0') return;
    if (strcmp(app->qr_cached_url, url) != 0) {
        if (qr_encode_text(url, &app->qr_cache)) {
            snprintf(app->qr_cached_url, sizeof(app->qr_cached_url), "%s", url);
        }
    }
    if (app->qr_cache.size > 0) {
        qr_render_fb(&app->qr_cache, fb, x, y, size, rgb565(0, 0, 0), rgb565(255, 255, 255));
    }
}

/* ---------- Mode Switching (Enforces Strict SRAM Mutual Exclusion) ---------- */
static void teardown_all_transports(fm1_viz_app_t *app) {
    net_server_stop(&app->net_srv);
    usb_device_viz_stop(&app->usb_dev);
    wifi_manager_stop(&app->wifi);
    usb_host_fm1_stop(&app->usb_host);
}

bool fm1_viz_app_switch_mode(fm1_viz_app_t *app, fm1_op_mode_t target_mode) {
    if (!app) return false;
    teardown_all_transports(app);

    if (target_mode == FM1_MODE_USB_HOST_STANDALONE) {
        /* Mode 1: Wi-Fi strictly OFF, force USB Host for FM-1 A -> FM-1 B */
        if (!usb_host_fm1_start(&app->usb_host, &app->dsp, app->enable_dac_passthrough)) {
            return false;
        }
        usb_host_fm1_set_smoothing(&app->usb_host, app->config.globals.fft_smoothing);
        app->mode = FM1_MODE_USB_HOST_STANDALONE;
        hw_ui_set_network_status(&app->ui, app->mode, "USB HOST (FM-1 A)", "DIRECT USB-C");
        return true;
    }

    /* Modes 2 & 3: Sequential Wi-Fi STA / SoftAP + USB Device ("Vizard") + HTTP/WS server */
    fm1_op_mode_t actual = FM1_MODE_WIFI_SOFTAP;
    if (target_mode == FM1_MODE_WIFI_STA) {
        actual = wifi_manager_connect_auto(&app->wifi, &app->config);
    } else {
        wifi_manager_enter_softap(&app->wifi);
        actual = FM1_MODE_WIFI_SOFTAP;
    }
    app->mode = actual;

    usb_device_viz_cb_t ucb = {
        .on_telemetry     = on_incoming_telemetry,
        .on_preset_push   = on_incoming_preset,
        .on_preview_frame = on_incoming_preview,
        .on_rec_state     = on_incoming_rec_state,
        .ctx              = app
    };
    usb_device_viz_start(&app->usb_dev, &ucb);

    net_server_cb_t ncb = {
        .on_telemetry       = on_incoming_telemetry,
        .on_preset_push     = on_incoming_preset,
        .on_preview_frame   = on_incoming_preview,
        .on_rec_state       = on_incoming_rec_state,
        .on_wifi_provision  = on_wifi_provision,
        .on_get_status_json = on_status_json,
        .ctx                = app
    };
    bool captive = (actual == FM1_MODE_WIFI_SOFTAP);
    net_server_start(&app->net_srv, app->http_port, captive, &ncb);

    hw_ui_set_network_status(&app->ui, app->mode, app->wifi.net_label, app->wifi.url_str);
    return true;
}

bool fm1_viz_app_init(fm1_viz_app_t *app, uint16_t http_port, bool dac_passthrough) {
    if (!app) return false;
    memset(app, 0, sizeof(*app));
    app->http_port = http_port;
    app->enable_dac_passthrough = dac_passthrough;

    hal_display_init();
    hal_input_init();

    flash_store_load_config(&app->config);
    hal_display_set_brightness(app->config.globals.tft_brightness);

    viz_frame_init(&app->frame);
    viz_renderer_init(&app->renderer);
    audio_fft_init(&app->dsp);
    wifi_manager_init(&app->wifi);

    /* Seed factory Horizon World presets into empty slots (never overwrites user saves) */
    flash_store_seed_factory_presets();

    /* Load saved user presets' custom palettes into palette table */
    for (uint8_t slot = 0; slot < (VIZ_MAX_PALETTES - VIZ_BUILTIN_PALETTES); slot++) {
        viz_user_preset_t p;
        if (flash_store_load_preset(slot, &p) && p.palette_id == 0x80u) {
            viz_palette_set_user(slot, p.name, p.custom_pal);
        }
    }

    hw_ui_callbacks_t uicb = {
        .on_ctrl_event         = on_ui_ctrl_event,
        .on_save_preset        = on_ui_save_preset,
        .on_load_preset        = on_ui_load_preset,
        .on_mode_change_req    = on_ui_mode_req,
        .on_global_cfg_changed = on_ui_global_cfg,
        .on_draw_qr            = on_ui_draw_qr,
        .ctx                   = app
    };
    hw_ui_init(&app->ui, &uicb);

    /* Boot-time mode detection (specs.md Section 4):
     * - 0V VBUS on boot + no GLO wireless override held -> Mode 1 (USB Host Standalone)
     * - Otherwise -> Mode 2 (STA 5s timeout -> auto-fallback to Mode 3 SoftAP) */
    hal_input_state_t boot_in;
    hal_input_poll(&boot_in);
    bool wireless_override = (boot_in.buttons_state & (1u << BTN_GLO)) != 0;
    bool vbus = hal_usb_vbus_present();

    fm1_op_mode_t initial_mode;
    if (app->config.globals.preferred_mode == 1u) {
        initial_mode = FM1_MODE_USB_HOST_STANDALONE;
    } else if (app->config.globals.preferred_mode == 3u) {
        initial_mode = FM1_MODE_WIFI_SOFTAP;
    } else if (!vbus && !wireless_override) {
        initial_mode = FM1_MODE_USB_HOST_STANDALONE;
    } else {
        initial_mode = FM1_MODE_WIFI_STA;
    }

    return fm1_viz_app_switch_mode(app, initial_mode);
}

void fm1_viz_app_step(fm1_viz_app_t *app, uint32_t now_ms) {
    if (!app) return;

    /* 1. Poll network server in Wi-Fi modes (non-blocking) */
    if (app->mode != FM1_MODE_USB_HOST_STANDALONE && app->net_srv.running) {
        net_server_poll(&app->net_srv, 1);
    }

    /* 2. Poll hardware encoders, pot, buttons, and 27 silicone keys */
    hal_input_state_t in;
    hal_input_poll(&in);
    hw_ui_process_input(&app->ui, &in, &app->frame, &app->config.globals, now_ms);
    hw_ui_tick(&app->ui, &app->frame, &app->config.globals, now_ms);

    /* 3. Pull unified audio telemetry (local Q15 FFT or browser WS/WebMIDI) with sync delay */
    audio_fft_fill_frame(&app->dsp, &app->frame, app->config.globals.sync_delay_ms);

    /* Apply local Auto-BPM (or MIDI clock BPM in Mode 1) when not driven by external BBS telemetry
     * and the user hasn't manually tapped tempo in the last 10 seconds */
    bool ext_active = (app->last_ext_telemetry_ms > 0u) && ((now_ms - app->last_ext_telemetry_ms) < 2000u);
    bool recent_tap = (app->ui.tap_count >= 2u) &&
                      ((now_ms - app->ui.tap_times_ms[app->ui.tap_count - 1u]) < 10000u);
    if (!ext_active && !recent_tap) {
        if (app->mode == FM1_MODE_USB_HOST_STANDALONE && app->usb_host.midi_clock_ticks >= 24u &&
            app->usb_host.detected_bpm >= 40u && app->usb_host.detected_bpm <= 240u) {
            app->ui.bpm = app->usb_host.detected_bpm;
        } else if (app->dsp.bpm_locked && app->dsp.detected_bpm >= 40u && app->dsp.detected_bpm <= 240u) {
            app->ui.bpm = app->dsp.detected_bpm;
        }
    }

    /* 4. Render 240x240 RGB565 visual engine + symmetry + VJ stingers (HW OR BBS) + HUD / GLO QR */
    uint16_t ext_stingers = (app->last_ext_telemetry_ms > 0u && (now_ms - app->last_ext_telemetry_ms) < 500u)
                                ? app->ext_stinger_mask
                                : 0u;
    uint16_t eff_stingers = (uint16_t)(app->ui.stinger_mask | ext_stingers);
    viz_renderer_render_frame(&app->renderer, &app->frame, eff_stingers,
                              app->config.globals.master_gain, now_ms);
    hw_ui_render_overlay(&app->ui, viz_renderer_fb(&app->renderer),
                         &app->frame, &app->config.globals, now_ms);

    /* 5. Flush 240x240 framebuffer to ST7789 SPI TFT & update 14 button + 27 key LEDs */
    hal_display_flush(viz_renderer_fb(&app->renderer), 0, 0, VIZ_DISP_WIDTH, VIZ_DISP_HEIGHT);
    hw_ui_update_leds(&app->ui, &app->frame, now_ms);
    if (ext_stingers) {
        for (uint8_t s = 0; s < FM1_UPPER_KEYS_COUNT; s++) {
            if (ext_stingers & (1u << s)) {
                hal_led_set_key((uint8_t)(FM1_LOWER_KEYS_COUNT + s), 255u);
            }
        }
        hal_led_commit();
    }
}

void fm1_viz_app_shutdown(fm1_viz_app_t *app) {
    if (!app) return;
    teardown_all_transports(app);
}
