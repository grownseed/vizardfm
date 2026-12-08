#include "fm1_viz_app.h"
#include "../hal/hal.h"
#include "../viz/gfx.h"
#include "../viz/palettes.h"
#include "../viz/splash.h"
#ifdef FM1_TARGET_HOST
#include "../platform/host/hal_host.h"
#endif
#include <stdio.h>
#include <string.h>

static void on_ui_ctrl_event(const viz_ctrl_pkt_t *evt, void *ctx);

/* Safe elapsed-ms helper: returns 0 if ts was stamped slightly after now_ms (avoids uint32 underflow) */
static inline uint32_t elapsed_ms_since(uint32_t now_ms, uint32_t ts_ms) {
    int32_t d = (int32_t)(now_ms - ts_ms);
    return (d > 0) ? (uint32_t)d : 0u;
}

static bool fm1_has_local_audio(fm1_viz_app_t *app, uint32_t now_ms) {
    if (app->dsp.frames_analyzed != app->last_local_fft_frames) {
        app->last_local_fft_frames = app->dsp.frames_analyzed;
        app->last_local_audio_ms = now_ms ? now_ms : 1u;
    }
    return (app->last_local_audio_ms > 0u) && (elapsed_ms_since(now_ms, app->last_local_audio_ms) < 2000u);
}

static void fm1_push_full_state_to_bbs(fm1_viz_app_t *app) {
    viz_ctrl_pkt_t pkt;
    viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_SCENE, 0, app->frame.scene_id, 0);
    on_ui_ctrl_event(&pkt, app);
    viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_PALETTE, 0, app->frame.palette_id, 0);
    on_ui_ctrl_event(&pkt, app);
    for (uint8_t k = 0; k < 8u; k++) {
        viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_KNOB, k, app->frame.params[k], 0);
        on_ui_ctrl_event(&pkt, app);
    }
    viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_FLAGS, 0, app->frame.flags, 0);
    on_ui_ctrl_event(&pkt, app);
    viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_MASTER_GAIN, 0, app->config.globals.master_gain, 0);
    on_ui_ctrl_event(&pkt, app);
    viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_GLOBAL_PARAM, 3,
                        (uint8_t)((uint32_t)app->config.globals.auto_cycle_bars * 255u / 32u), 0);
    on_ui_ctrl_event(&pkt, app);
    viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_GLOBAL_PARAM, 4, app->ui.auto_rand_mode, 0);
    on_ui_ctrl_event(&pkt, app);
    if (app->ui.bpm >= 40u && app->ui.bpm <= 240u) {
        viz_proto_pack_ctrl(&pkt, ++app->ui.ctrl_seq, VIZ_CTRL_TAP_TEMPO, 0, (uint8_t)(app->ui.bpm - 40u), 0);
        on_ui_ctrl_event(&pkt, app);
    }
}

static void apply_bbs_extra_globals(fm1_viz_app_t *app, const viz_telemetry_pkt_t *pkt) {
    uint8_t emask = pkt->reserved[3];
    if (emask & 0x01u) {
        app->config.globals.master_gain = pkt->reserved[0];
        app->ui.prev_master_pot = pkt->reserved[0];
    }
    if (emask & 0x02u) {
        app->ui.auto_rand_mode = pkt->reserved[1] & 7u;
        app->config.globals.auto_rand_mode = app->ui.auto_rand_mode;
    }
    if ((emask & 0x04u) && pkt->reserved[2] >= 1u && pkt->reserved[2] <= 32u) {
        app->config.globals.auto_cycle_bars = pkt->reserved[2];
    }
}

/* ---------- Shared Telemetry / Control Callbacks ---------- */
static void on_incoming_telemetry(const viz_telemetry_pkt_t *pkt, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    uint32_t now_ms = hal_millis();
    bool first_after_boot = (app->last_ext_telemetry_ms == 0u);
    bool link_regained    = first_after_boot || ((now_ms - app->last_ext_telemetry_ms) > 1500u);
    bool sync_req         = (pkt->control_mask & VIZ_CTRL_MASK_SYNC_REQ) != 0u;
    bool bbs_audio        = (pkt->control_mask & VIZ_CTRL_MASK_BBS_AUDIO) != 0u;
    bool fm1_audio        = fm1_has_local_audio(app, now_ms);

    app->last_ext_telemetry_ms = now_ms ? now_ms : 1u;
    if (bbs_audio) app->last_bbs_audio_ms = now_ms ? now_ms : 1u;
    app->ext_stinger_mask = pkt->stingers;

    /* Only overwrite local FFT metrics if BBS is processing audio or FM-1 has no local audio */
    if (bbs_audio || !fm1_audio) {
        audio_fft_push_external(&app->dsp, pkt->frame.bands, pkt->frame.rms, pkt->frame.beat_pulse);
    }

    /* On (re)connect, whichever side is processing audio becomes the state master */
    if (link_regained || sync_req) {
        bool fm1_is_master = false;
        if (fm1_audio && !bbs_audio) {
            fm1_is_master = true;
        } else if (!fm1_audio && !bbs_audio && !first_after_boot && sync_req) {
            /* Neither side has audio yet and FM-1 was already running while a fresh BBS connected */
            fm1_is_master = true;
        }

        if (fm1_is_master) {
            /* Throttle bursts when BBS sends multi-frame sync requests */
            if (app->last_sync_push_ms == 0u || (now_ms - app->last_sync_push_ms) > 400u) {
                app->last_sync_push_ms = now_ms ? now_ms : 1u;
                fm1_push_full_state_to_bbs(app);
                hw_ui_show_toast(&app->ui, "SYNC MASTER", "FM-1 -> BBS", now_ms);
            }
            hw_ui_set_recording_state(&app->ui, &app->frame, pkt->rec_state == 2u);
            return;
        }

        /* BBS is master (e.g. FM-1 restarted while BBS is running/processing audio): pull full state */
        app->frame.scene_id   = (uint8_t)(pkt->frame.scene_id % viz_scenes_count());
        app->frame.palette_id = (uint8_t)(pkt->frame.palette_id % viz_palettes_count());
        memcpy(app->frame.params, pkt->frame.params, sizeof(app->frame.params));
        app->frame.flags = pkt->frame.flags;
        apply_bbs_extra_globals(app, pkt);
        if (pkt->bpm >= 40u && pkt->bpm <= 240u) app->ui.bpm = pkt->bpm;
        hw_ui_set_recording_state(&app->ui, &app->frame, pkt->rec_state == 2u);
        if (link_regained) {
            hw_ui_show_toast(&app->ui, "SYNCED", "BBS -> FM-1", now_ms);
        }
        return;
    }

    if (pkt->control_mask & VIZ_CTRL_MASK_SCENE_PAL) {
        app->frame.scene_id   = (uint8_t)(pkt->frame.scene_id % viz_scenes_count());
        app->frame.palette_id = (uint8_t)(pkt->frame.palette_id % viz_palettes_count());
    }
    if (pkt->control_mask & VIZ_CTRL_MASK_PARAMS) {
        memcpy(app->frame.params, pkt->frame.params, sizeof(app->frame.params));
    }
    if (pkt->control_mask & VIZ_CTRL_MASK_FLAGS) {
        app->frame.flags = pkt->frame.flags;
        apply_bbs_extra_globals(app, pkt);
    }
    if ((bbs_audio || !fm1_audio) && pkt->bpm >= 40u && pkt->bpm <= 240u) {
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
        if (preset->slot_id < 10u) {
            app->ui.preset_occupied_mask |= (uint16_t)(1u << preset->slot_id);
            app->ui.active_preset_slot = (int8_t)preset->slot_id;
        }
        app->config.globals.boot_preset_slot = preset->slot_id;
        flash_store_save_config(&app->config);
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
        /* Schedule STA connect 900 ms after HTTP 200 OK flushes to the browser */
        uint32_t t = hal_millis() + 900u;
        app->pending_sta_connect_ms = t ? t : 1u;
        return true;
    }
    return false;
}

static void on_status_json(char *buf, size_t cap, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    char diag[64] = {0};
    hal_wifi_get_diag(diag, sizeof(diag));
    for (char *p = diag; *p; p++) {
        if (*p == '\n' || *p == '"' || *p == '\\') *p = ' ';
    }
    char safe_ssid[36] = {0};
    size_t si = 0;
    for (const char *p = app->config.wifi_ssid; *p && si + 1u < sizeof(safe_ssid); p++) {
        if (*p != '"' && *p != '\\' && (unsigned char)*p >= 32u) safe_ssid[si++] = *p;
    }
    safe_ssid[si] = '\0';
    snprintf(buf, cap,
             "{\"product\":\"%s\",\"version\":\"%s\",\"mode\":%d,\"usb_host\":%u,\"wifi_mode\":%u,\"wifi_state\":%u,\"ip\":\"%s\",\"url\":\"%s\","
             "\"saved_ssid\":\"%s\",\"diag\":\"%s\",\"battery\":%u,\"scene\":%u,\"palette\":%u,"
             "\"wifi_on\":%u,\"ble_on\":%u,\"usb_eco\":%u,\"wifi_paused\":%u,\"audio_thru\":%u}",
             FM1_VIZ_PRODUCT_STRING, FM1_VIZ_VERSION_STR, (int)app->mode,
             (unsigned)(app->usb_host_mode ? 1u : 0u), (unsigned)app->wifi_mode,
             (unsigned)hal_wifi_get_state(),
             app->wifi.ip_str, app->wifi.url_str,
             safe_ssid, diag, hal_battery_percent(), app->frame.scene_id, app->frame.palette_id,
             (unsigned)(app->wifi_mode != 0u ? 1u : 0u),
             (unsigned)(app->config.globals.ble_enabled != 0u),
             (unsigned)(app->config.globals.wifi_usb_auto_off != 0u),
             (unsigned)(app->wifi_auto_paused ? 1u : 0u),
             (unsigned)(app->config.globals.audio_thru != 0u));
}

static void on_ui_ctrl_event(const viz_ctrl_pkt_t *evt, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    if (app->net_srv.running) {
        net_server_broadcast_ctrl(&app->net_srv, evt);
    }
    if (!app->usb_host_mode) {
        usb_device_viz_send_ctrl(&app->usb_dev, evt);
    }
    if (hal_ble_is_connected()) {
        uint8_t sx[32];
        size_t slen = viz_sysex_encode((const uint8_t *)evt, sizeof(*evt), sx, sizeof(sx));
        if (slen > 0u) hal_ble_midi_send(sx, slen);
    }
}

static void on_ui_save_preset(uint8_t slot, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    char name[24];
    snprintf(name, sizeof(name), "SNAP %u", slot + 1u);
    if (flash_store_snapshot_frame(slot, &app->frame, name)) {
        app->config.globals.boot_preset_slot = slot;
        flash_store_save_config(&app->config);
    }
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

static void on_ui_usb_role_req(bool host_mode, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    fm1_viz_app_set_usb_role(app, host_mode);
}

static void on_ui_wifi_mode_req(uint8_t wifi_mode, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    fm1_viz_app_set_wifi_mode(app, wifi_mode);
    app->config.globals.wifi_enabled = (app->wifi_mode != 0u) ? 1u : 0u;
    app->prev_wifi_enabled = (app->wifi_mode != 0u);
    flash_store_save_config(&app->config);
}

static void on_ui_global_cfg(const viz_global_cfg_t *cfg, void *ctx) {
    fm1_viz_app_t *app = (fm1_viz_app_t *)ctx;
    bool wifi_changed = (app->prev_wifi_enabled != (cfg->wifi_enabled != 0u));
    bool ble_changed  = (app->prev_ble_enabled  != (cfg->ble_enabled != 0u));
    bool eco_changed  = (app->prev_wifi_usb_auto_off != (cfg->wifi_usb_auto_off != 0u));
    bool thru_changed = (app->prev_audio_thru != (cfg->audio_thru != 0u));
    bool wake_paused  = app->wifi_auto_paused && !app->ui.wifi_auto_paused && (cfg->wifi_enabled != 0u);

    app->config.globals = *cfg;
    app->prev_wifi_enabled      = (cfg->wifi_enabled != 0u);
    app->prev_ble_enabled       = (cfg->ble_enabled != 0u);
    app->prev_wifi_usb_auto_off = (cfg->wifi_usb_auto_off != 0u);
    app->prev_audio_thru        = (cfg->audio_thru != 0u);
    usb_host_fm1_set_smoothing(&app->usb_host, cfg->fft_smoothing);

    if (ble_changed) {
        hal_ble_set_enabled(app->prev_ble_enabled);
    }
    if (thru_changed) {
        hal_audio_set_thru(app->prev_audio_thru);
    }
    if (wifi_changed || ble_changed || eco_changed || thru_changed) {
        flash_store_save_config(&app->config);
    }
    if (wifi_changed && !app->prev_wifi_enabled) {
        fm1_viz_app_set_wifi_mode(app, 0u);
    } else if ((wifi_changed && app->prev_wifi_enabled) ||
               wake_paused ||
               (eco_changed && !app->prev_wifi_usb_auto_off && app->wifi_auto_paused)) {
        uint8_t want = (app->wifi_mode != 0u) ? app->wifi_mode : 1u;
        fm1_viz_app_set_wifi_mode(app, want);
    }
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

/* ---------- Decoupled USB Role & Wi-Fi Transport Lifecycle ---------- */
static void fm1_sync_ui_net_status(fm1_viz_app_t *app) {
    app->ui.usb_host_mode    = app->usb_host_mode;
    app->ui.wifi_mode        = app->wifi_mode;
    app->ui.wifi_auto_paused = app->wifi_auto_paused;

    if (app->wifi_mode == 2u) {
        app->mode = FM1_MODE_WIFI_STA;
    } else if (app->wifi_mode == 1u) {
        app->mode = FM1_MODE_WIFI_SOFTAP;
    } else if (app->usb_host_mode) {
        app->mode = FM1_MODE_USB_HOST_STANDALONE;
    } else {
        app->mode = FM1_MODE_WIFI_SOFTAP;
    }

    if (app->wifi_auto_paused) {
        hw_ui_set_network_status(&app->ui, app->mode, "WIFI PAUSED (USB)", "http://192.168.7.1");
    } else if (app->wifi_mode == 0u) {
        if (app->usb_host_mode) {
            hw_ui_set_network_status(&app->ui, app->mode, "USB HOST (FM-1 A)", "DIRECT USB-C");
        } else {
            hw_ui_set_network_status(&app->ui, app->mode, "WIFI OFF (USB NET)", "http://192.168.7.1");
        }
    } else {
        hw_ui_set_network_status(&app->ui, app->mode, app->wifi.net_label, app->wifi.url_str);
    }
}

static void fm1_ensure_net_server(fm1_viz_app_t *app) {
    bool need_srv = (!app->usb_host_mode) || (app->wifi_mode != 0u);
    bool captive  = (app->wifi_mode == 1u && !app->wifi_auto_paused);
    if (need_srv) {
        if (!app->net_srv.running) {
            net_server_cb_t ncb = {
                .on_telemetry       = on_incoming_telemetry,
                .on_preset_push     = on_incoming_preset,
                .on_preview_frame   = on_incoming_preview,
                .on_rec_state       = on_incoming_rec_state,
                .on_wifi_provision  = on_wifi_provision,
                .on_get_status_json = on_status_json,
                .ctx                = app
            };
            net_server_start(&app->net_srv, app->http_port, captive, &ncb);
        } else {
            app->net_srv.captive_portal = captive;
        }
    } else if (app->net_srv.running) {
        net_server_stop(&app->net_srv);
    }
}

static void teardown_all_transports(fm1_viz_app_t *app) {
    net_server_stop(&app->net_srv);
    usb_device_viz_stop(&app->usb_dev);
    wifi_manager_stop(&app->wifi);
    usb_host_fm1_stop(&app->usb_host);
    app->wifi_mode = 0u;
    app->usb_host_mode = false;
    app->wifi_auto_paused = false;
    app->usb_active_since_ms = 0u;
}

bool fm1_viz_app_set_usb_role(fm1_viz_app_t *app, bool host_mode) {
    if (!app) return false;
    usb_device_viz_stop(&app->usb_dev);
    usb_host_fm1_stop(&app->usb_host);
    app->usb_active_since_ms = 0u;

    if (host_mode) {
        if (!usb_host_fm1_start(&app->usb_host, &app->dsp, app->enable_dac_passthrough)) {
            return false;
        }
        usb_host_fm1_set_smoothing(&app->usb_host, app->config.globals.fft_smoothing);
        app->usb_host_mode = true;
        /* If USB Eco had auto-paused SoftAP while in Device mode, wake SoftAP for Host+Wi-Fi */
        if (app->wifi_auto_paused && app->wifi_mode == 1u) {
            app->wifi_auto_paused = false;
            wifi_manager_enter_softap(&app->wifi);
        }
    } else {
        usb_device_viz_cb_t ucb = {
            .on_telemetry      = on_incoming_telemetry,
            .on_preset_push    = on_incoming_preset,
            .on_preview_frame  = on_incoming_preview,
            .on_rec_state      = on_incoming_rec_state,
            .on_wifi_provision = on_wifi_provision,
            .ctx               = app
        };
        usb_device_viz_start(&app->usb_dev, &ucb);
        app->usb_host_mode = false;
    }

    fm1_ensure_net_server(app);
    fm1_sync_ui_net_status(app);
    return true;
}

bool fm1_viz_app_set_wifi_mode(fm1_viz_app_t *app, uint8_t target_wifi_mode) {
    if (!app) return false;
    wifi_manager_stop(&app->wifi);
    app->wifi_auto_paused    = false;
    app->usb_active_since_ms = 0u;

    if (target_wifi_mode == 0u) {
        app->wifi_mode = 0u;
    } else if (target_wifi_mode == 2u) {
        /* Non-blocking background STA connection — never blocks boot and never auto-falls back to SoftAP */
        wifi_manager_enter_sta(&app->wifi, app->config.wifi_ssid, app->config.wifi_pass);
        app->wifi_mode = 2u;
        hal_wifi_state_t wst = hal_wifi_get_state();
        if (!app->splash_active) {
            if (wst == HAL_WIFI_STA_CONNECTED) {
                hw_ui_show_toast(&app->ui, "WIFI CONNECTED", app->wifi.ip_str, hal_millis());
            } else if (wst == HAL_WIFI_STA_FAILED) {
                char err[32] = {0};
                hal_wifi_get_err(err, sizeof(err));
                hw_ui_show_toast(&app->ui, "WIFI STA ERROR", err[0] ? err : "CONNECT FAIL", hal_millis());
            }
        }
    } else {
        wifi_manager_enter_softap(&app->wifi);
        app->wifi_mode = 1u;
    }

    app->last_wifi_state = hal_wifi_get_state();
    fm1_ensure_net_server(app);
    fm1_sync_ui_net_status(app);
    return true;
}

bool fm1_viz_app_switch_mode(fm1_viz_app_t *app, fm1_op_mode_t target_mode) {
    if (!app) return false;
    teardown_all_transports(app);

    if (target_mode == FM1_MODE_USB_HOST_STANDALONE) {
        /* Mode 1 preset: USB Host + Wi-Fi OFF (Wi-Fi can still be enabled anytime in GLO) */
        if (!fm1_viz_app_set_usb_role(app, true)) return false;
        return fm1_viz_app_set_wifi_mode(app, 0u);
    }

    /* Modes 2 & 3 presets: USB Device + Wi-Fi STA/SoftAP (if wifi_enabled) */
    uint8_t want_wifi = 0u;
    if (app->config.globals.wifi_enabled != 0u) {
        want_wifi = (target_mode == FM1_MODE_WIFI_STA) ? 2u : 1u;
    }
    if (!fm1_viz_app_set_wifi_mode(app, want_wifi)) return false;
    return fm1_viz_app_set_usb_role(app, false);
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
    app->boot_ms                = hal_millis();
    app->prev_wifi_enabled      = (app->config.globals.wifi_enabled != 0u);
    app->prev_ble_enabled       = (app->config.globals.ble_enabled != 0u);
    app->prev_wifi_usb_auto_off = (app->config.globals.wifi_usb_auto_off != 0u);
    app->prev_audio_thru        = (app->config.globals.audio_thru != 0u);
    hal_audio_set_thru(app->prev_audio_thru);
    hal_ble_set_enabled(app->prev_ble_enabled);
    hal_ble_set_fast_adv(true);
    hal_wifi_set_fast_beacon(true);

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
        .on_usb_role_req       = on_ui_usb_role_req,
        .on_wifi_mode_req      = on_ui_wifi_mode_req,
        .on_global_cfg_changed = on_ui_global_cfg,
        .on_draw_qr            = on_ui_draw_qr,
        .ctx                   = app
    };
    hw_ui_init(&app->ui, &uicb);

    /* Populate occupied preset mask (slots 0..9) for Bank 2 key LEDs */
    for (uint8_t slot = 0; slot < 10u; slot++) {
        viz_user_preset_t p;
        if (flash_store_load_preset(slot, &p)) {
            app->ui.preset_occupied_mask |= (uint16_t)(1u << slot);
        }
    }

    /* Boot-to-Saved-Look: auto-load the user's last saved preset slot on reboot */
    if (app->config.globals.boot_preset_slot < VIZ_MAX_USER_PRESETS) {
        char boot_name[24] = {0};
        if (on_ui_load_preset(app->config.globals.boot_preset_slot, &app->frame, boot_name, sizeof(boot_name), app)) {
            viz_palettes_tick(app->frame.palette_id, true);
            if (app->config.globals.boot_preset_slot < 10u) {
                app->ui.active_preset_slot = (int8_t)app->config.globals.boot_preset_slot;
            }
        }
    }

    /* Boot-time mode detection:
     * - 0V VBUS on boot + no GLO wireless override held -> Mode 1 (USB Host Standalone)
     * - Saved Wi-Fi credentials -> Mode 2 (non-blocking background STA, no SoftAP fallback)
     * - Otherwise (no saved Wi-Fi yet) -> Mode 3 (SoftAP) */
    hal_input_state_t boot_in;
    hal_input_poll(&boot_in);
    app->splash_active       = true;
    app->splash_started      = false;
    app->splash_start_ms     = 0u;
    app->splash_prev_buttons = boot_in.buttons_state;
    app->splash_prev_keys    = boot_in.keys_state;
    bool wireless_override = (boot_in.buttons_state & (1u << BTN_GLO)) != 0;
    bool vbus = hal_usb_vbus_present();

    fm1_op_mode_t initial_mode;
    if (app->config.globals.preferred_mode == 1u) {
        initial_mode = FM1_MODE_USB_HOST_STANDALONE;
    } else if (app->config.globals.preferred_mode == 3u) {
        initial_mode = FM1_MODE_WIFI_SOFTAP;
    } else if (!vbus && !wireless_override) {
        initial_mode = FM1_MODE_USB_HOST_STANDALONE;
    } else if (app->config.has_wifi && app->config.wifi_ssid[0] != '\0') {
        initial_mode = FM1_MODE_WIFI_STA;
    } else {
        initial_mode = FM1_MODE_WIFI_SOFTAP;
    }

    return fm1_viz_app_switch_mode(app, initial_mode);
}

static void fm1_update_wireless_power(fm1_viz_app_t *app, uint32_t now_ms) {
    bool in_boot_win = elapsed_ms_since(now_ms, app->boot_ms) < 60000u;
    bool glo_open    = (app->ui.screen == UI_SCREEN_GLO_SYSTEM);
    uint8_t wifi_cl  = hal_wifi_client_count();

    /* Adaptive BLE advertising (100 ms first 60s or while GLO open -> 500 ms idle) */
    hal_ble_set_fast_adv(in_boot_win || glo_open);

    /* Adaptive SoftAP beacons (102 ms when clients joined / first 60s / GLO open -> 300 ms idle) */
    hal_wifi_set_fast_beacon(in_boot_win || glo_open || (wifi_cl > 0u));

    /* USB Eco: auto-pause SoftAP Wi-Fi RF after 30s ONLY in USB Device mode when wired USB-C BBS is active
     * & 0 Wi-Fi clients (never pauses Wi-Fi when USB Role = HOST so BBS stays reachable alongside FM-1 A!) */
    if (!app->usb_host_mode &&
        app->wifi_mode == 1u &&
        app->config.globals.wifi_usb_auto_off != 0u) {
        bool usb_wired = hal_usb_ncm_is_ready() || hal_usb_device_is_connected();
        if (!app->wifi_auto_paused) {
            if (usb_wired && wifi_cl == 0u && !glo_open) {
                if (app->usb_active_since_ms == 0u) {
                    app->usb_active_since_ms = now_ms ? now_ms : 1u;
                } else if (elapsed_ms_since(now_ms, app->usb_active_since_ms) >= 30000u) {
                    wifi_manager_stop(&app->wifi);
                    app->wifi_auto_paused    = true;
                    fm1_sync_ui_net_status(app);
                }
            } else {
                app->usb_active_since_ms = 0u;
            }
        } else if (!usb_wired) {
            app->wifi_auto_paused    = false;
            app->usb_active_since_ms = 0u;
            wifi_manager_enter_softap(&app->wifi);
            fm1_sync_ui_net_status(app);
        }
    }
}

void fm1_viz_app_step(fm1_viz_app_t *app, uint32_t now_ms) {
    if (!app) return;

    /* 1. Poll network server whenever active (Wi-Fi STA/SoftAP AND/OR USB CDC-NCM, including USB Host + Wi-Fi) */
    if (app->net_srv.running) {
        net_server_poll(&app->net_srv, 1);
    }
    /* 1b. Idle-Host -> PC Device Dual-Role Auto-Probe handoff:
     * When USB Host is idle and detects a PC host on USB-C, switch to USB Device
     * seamlessly (preserving the live PC enumeration and current Wi-Fi mode). */
    if (app->usb_host_mode && hal_usb_host_pc_detected()) {
        fm1_viz_app_set_usb_role(app, false);
        if (!app->splash_active) {
            hw_ui_show_toast(&app->ui, "USB -> DEVICE", "PC HOST DETECTED", now_ms);
        }
    }
    if (app->pending_sta_connect_ms && (int32_t)(now_ms - app->pending_sta_connect_ms) >= 0) {
        app->pending_sta_connect_ms = 0u;
        fm1_viz_app_set_wifi_mode(app, 2u); /* Keeps current USB Role (Device or Host) untouched! */
    }
    /* Sync non-blocking background STA connection progress / completion / error */
    {
        bool wm_changed = wifi_manager_poll(&app->wifi);
        hal_wifi_state_t wst = hal_wifi_get_state();
        if (wst != app->last_wifi_state) {
            app->last_wifi_state = wst;
            fm1_sync_ui_net_status(app);
            if (!app->splash_active) {
                if (wst == HAL_WIFI_STA_CONNECTED) {
                    hw_ui_show_toast(&app->ui, "WIFI CONNECTED", app->wifi.ip_str, now_ms);
                } else if (wst == HAL_WIFI_STA_FAILED) {
                    char err[32] = {0};
                    hal_wifi_get_err(err, sizeof(err));
                    hw_ui_show_toast(&app->ui, "WIFI STA ERROR", err[0] ? err : "CONNECT FAIL", now_ms);
                }
            }
        } else if (wm_changed) {
            fm1_sync_ui_net_status(app);
        }
    }

    /* 2. Poll hardware encoders, pot, buttons, and 27 silicone keys */
    bool ext_active = (app->last_ext_telemetry_ms > 0u) &&
                      (elapsed_ms_since(now_ms, app->last_ext_telemetry_ms) < 2000u);
    app->ui.ext_clock_master = ext_active;

    hal_input_state_t in;
    hal_input_poll(&in);

#ifdef FM1_TARGET_HOST
    if (hal_host_state()->replay_splash_req) {
        hal_host_state()->replay_splash_req = false;
        app->splash_active       = true;
        app->splash_started      = false;
        app->splash_prev_buttons = in.buttons_state;
        app->splash_prev_keys    = in.keys_state;
    }
#endif

    bool splash_consumed_press = false;
    if (app->splash_active) {
        if (!app->splash_started) {
            app->splash_started  = true;
            app->splash_start_ms = now_ms;
        }
        uint16_t new_btns = (uint16_t)(in.buttons_state & (uint16_t)(~app->splash_prev_buttons));
        uint32_t new_keys = in.keys_state & (~app->splash_prev_keys);
        app->splash_prev_buttons = in.buttons_state;
        app->splash_prev_keys    = in.keys_state;

        if (new_btns != 0u || new_keys != 0u) {
            /* Any button/key press skips the splash cleanly without firing that button's action */
            app->splash_active = false;
            app->ui.prev_buttons = in.buttons_state;
            app->ui.prev_keys    = in.keys_state;
            splash_consumed_press = true;
        } else if (elapsed_ms_since(now_ms, app->splash_start_ms) >= VIZ_SPLASH_DURATION_MS) {
            app->splash_active = false;
        }
    }

    if (!splash_consumed_press) {
        hw_ui_process_input(&app->ui, &in, &app->frame, &app->config.globals, now_ms);
    }
    hw_ui_tick(&app->ui, &app->frame, &app->config.globals, now_ms);
    fm1_update_wireless_power(app, now_ms);

    /* 3. Pull unified audio telemetry (local Q15 FFT or browser WS/WebMIDI) with sync delay */
    bool local_audio = fm1_has_local_audio(app, now_ms);
    bool bbs_audio_active = (app->last_bbs_audio_ms > 0u) &&
                            (elapsed_ms_since(now_ms, app->last_bbs_audio_ms) < 2000u);
    audio_fft_fill_frame(&app->dsp, &app->frame, app->config.globals.sync_delay_ms);

    /* Apply local Auto-BPM (or MIDI clock BPM in USB Host) whenever BBS is NOT driving audio
     * and the user hasn't manually tapped tempo in the last 10 seconds (works even while BBS
     * is connected over Wi-Fi monitoring FM-1 USB Host audio). */
    bool recent_tap = (app->ui.tap_count >= 2u) &&
                      (elapsed_ms_since(now_ms, app->ui.tap_times_ms[app->ui.tap_count - 1u]) < 10000u);
    if (!bbs_audio_active && !recent_tap) {
        if (app->usb_host_mode && app->usb_host.midi_clock_ticks >= 24u &&
            app->usb_host.detected_bpm >= 40u && app->usb_host.detected_bpm <= 240u) {
            app->ui.bpm = app->usb_host.detected_bpm;
        } else if (app->dsp.bpm_locked && app->dsp.detected_bpm >= 40u && app->dsp.detected_bpm <= 240u) {
            app->ui.bpm = app->dsp.detected_bpm;
        }
    }

    /* 3b. Stream local Q15 FFT audio telemetry upstream to connected BBS WebSocket and/or
     * Web Bluetooth BLE-MIDI clients (~20 Hz) whenever FM-1 has local UAC audio (e.g. FM-1 A
     * in USB Host) and BBS has no active audio source. */
    bool has_ws_client  = app->net_srv.running && net_server_ws_client_count(&app->net_srv) > 0u;
    bool has_ble_client = hal_ble_is_connected();
    if (local_audio && !bbs_audio_active && (has_ws_client || has_ble_client) &&
        (app->last_tx_audio_ms == 0u || elapsed_ms_since(now_ms, app->last_tx_audio_ms) >= 50u)) {
        app->last_tx_audio_ms = now_ms ? now_ms : 1u;
        viz_telemetry_pkt_t tpkt;
        viz_proto_pack_telemetry(&tpkt, ++app->tx_telem_seq, &app->frame,
                                 app->ui.stinger_mask, 0u, -24, app->ui.bpm, 0u);
        if (has_ws_client) {
            net_server_broadcast_telemetry(&app->net_srv, &tpkt);
        }
        if (has_ble_client) {
            uint8_t sx[96];
            size_t slen = viz_sysex_encode((const uint8_t *)&tpkt, sizeof(tpkt), sx, sizeof(sx));
            if (slen > 0u) hal_ble_midi_send(sx, slen);
        }
    }

    /* 4. Render 240x240 RGB565 boot splash OR visual engine + stingers + HUD / GLO QR.
     * Composite UI overlays (page squares, HUD card, GLO screen) onto the separate display
     * scratch buffer so feedback trails, symmetry, and VJ stingers NEVER affect UI chrome. */
    uint16_t ext_stingers = (app->last_ext_telemetry_ms > 0u &&
                             elapsed_ms_since(now_ms, app->last_ext_telemetry_ms) < 500u)
                                ? app->ext_stinger_mask
                                : 0u;
    const uint16_t *flush_fb = viz_renderer_fb(&app->renderer);
    if (app->splash_active && app->ui.screen == UI_SCREEN_CANVAS) {
        uint32_t elapsed = elapsed_ms_since(now_ms, app->splash_start_ms);
        if (!viz_splash_render(viz_renderer_fb(&app->renderer), elapsed)) {
            app->splash_active = false;
        }
    }
    if (!app->splash_active || app->ui.screen != UI_SCREEN_CANVAS) {
        uint16_t *disp_fb = viz_renderer_display_fb(&app->renderer);
        if (app->ui.screen == UI_SCREEN_CANVAS) {
            uint16_t eff_stingers = (uint16_t)(app->ui.stinger_mask | ext_stingers);
            viz_renderer_render_frame(&app->renderer, &app->frame, eff_stingers,
                                      app->config.globals.master_gain, now_ms);
            viz_renderer_copy_to_display(&app->renderer);
        }
        hw_ui_render_overlay(&app->ui, disp_fb,
                             &app->frame, &app->config.globals, now_ms);
        flush_fb = disp_fb;
    }

    /* 5. Flush 240x240 framebuffer to ST7789 SPI TFT & update 14 button + 27 key LEDs */
    hal_display_flush(flush_fb, 0, 0, VIZ_DISP_WIDTH, VIZ_DISP_HEIGHT);
    hw_ui_update_leds(&app->ui, &app->frame, now_ms);
    if (ext_stingers) {
        for (uint8_t s = 0; s < FM1_UPPER_KEYS_COUNT; s++) {
            if (ext_stingers & (1u << s)) {
                uint8_t kidx = hw_ui_stinger_key_index(s);
                if (kidx < FM1_NUM_KEYS) hal_led_set_key(kidx, 255u);
            }
        }
        hal_led_commit();
    }
}

void fm1_viz_app_on_ext_midi(fm1_viz_app_t *app, const uint8_t *midi_bytes, size_t len, uint32_t now_ms) {
    if (!app || !midi_bytes || len == 0u) return;
    uint8_t status = midi_bytes[0];
    app->ext_midi_msgs++;

    /* MIDI Clock (24 PPQN) -> sync BPM */
    if (status == 0xF8u) {
        app->ext_midi_clock_ticks++;
        if ((app->ext_midi_clock_ticks % 24u) == 0u) {
            if (app->ext_midi_last_clock_ms > 0u && now_ms > app->ext_midi_last_clock_ms) {
                uint32_t qn_ms = now_ms - app->ext_midi_last_clock_ms;
                if (qn_ms >= 250u && qn_ms <= 1500u) {
                    app->ui.bpm = (uint8_t)(60000u / qn_ms);
                }
            }
            app->ext_midi_last_clock_ms = now_ms ? now_ms : 1u;
            app->ui.last_beat_ms = now_ms;
        }
        return;
    }
    if (status == 0xFAu || status == 0xFBu) {
        /* MIDI Start / Continue -> align clock phase */
        app->ext_midi_clock_ticks = 0u;
        app->ext_midi_last_clock_ms = now_ms ? now_ms : 1u;
        return;
    }

    uint8_t type = (uint8_t)(status & 0xF0u);
    if (type == 0x90u && len >= 3u) {
        /* Note On -> trigger beat pulse & pitch-mapped band energy */
        uint8_t note = midi_bytes[1] & 0x7Fu;
        uint8_t vel  = midi_bytes[2] & 0x7Fu;
        if (vel > 0u) {
            uint8_t pulse = (vel >= 127u) ? 255u : (uint8_t)(vel * 2u);
            if (pulse > app->dsp.beat_pulse) app->dsp.beat_pulse = pulse;
            uint8_t band = (uint8_t)((note * VIZ_NUM_BANDS) / 128u);
            if (band >= VIZ_NUM_BANDS) band = VIZ_NUM_BANDS - 1u;
            if (pulse > app->dsp.smooth_bands[band]) app->dsp.smooth_bands[band] = pulse;
            if ((uint8_t)(pulse / 2u) > app->dsp.smooth_rms) app->dsp.smooth_rms = (uint8_t)(pulse / 2u);
        }
    } else if (type == 0xB0u && len >= 3u) {
        /* CC 1..8 -> scene params[0..7]; CC 9 -> palette */
        uint8_t cc  = midi_bytes[1] & 0x7Fu;
        uint8_t val = midi_bytes[2] & 0x7Fu;
        uint8_t scaled = (val >= 127u) ? 255u : (uint8_t)(val * 2u);
        if (cc >= 1u && cc <= 8u) {
            app->frame.params[cc - 1u] = scaled;
        } else if (cc == 9u) {
            uint8_t np = viz_palettes_count();
            if (np > 0u) app->frame.palette_id = (uint8_t)((val * np) / 128u);
        }
    } else if (type == 0xC0u && len >= 2u) {
        /* Program Change -> select built-in scene */
        uint8_t prog = midi_bytes[1] & 0x7Fu;
        uint8_t ns = viz_scenes_count();
        if (ns > 0u) app->frame.scene_id = (uint8_t)(prog % ns);
    }
}

void fm1_viz_app_on_ble_sysex(fm1_viz_app_t *app, const uint8_t *midi_bytes, size_t len) {
    if (!app || !midi_bytes || len == 0u) return;
    for (size_t i = 0u; i < len; i++) {
        uint8_t b = midi_bytes[i];
        if (b >= 0xF8u) continue;
        if (b == VIZ_SYSEX_START) {
            app->ble_in_sysex  = true;
            app->ble_sysex_len = 0u;
            app->ble_sysex_buf[app->ble_sysex_len++] = b;
            continue;
        }
        if (!app->ble_in_sysex) continue;
        if (app->ble_sysex_len < sizeof(app->ble_sysex_buf)) {
            app->ble_sysex_buf[app->ble_sysex_len++] = b;
        } else {
            app->ble_in_sysex  = false;
            app->ble_sysex_len = 0u;
            continue;
        }
        if (b == VIZ_SYSEX_END) {
            app->ble_in_sysex = false;
            uint8_t raw[200];
            size_t raw_len = viz_sysex_decode(app->ble_sysex_buf, app->ble_sysex_len, raw, sizeof(raw));
            app->ble_sysex_len = 0u;
            if (raw_len < 4u || raw[0] != VIZ_PKT_MAGIC_0 || raw[1] != VIZ_PKT_MAGIC_1 ||
                raw[2] != VIZ_PKT_VERSION) {
                continue;
            }
            if (raw[3] == VIZ_PKT_TELEMETRY) {
                viz_telemetry_pkt_t pkt;
                if (viz_proto_validate_telemetry(raw, raw_len, &pkt)) {
                    on_incoming_telemetry(&pkt, app);
                }
            } else if (raw[3] == VIZ_PKT_PRESET_PUSH) {
                viz_user_preset_t preset;
                if (viz_proto_validate_preset(raw, raw_len, &preset)) {
                    on_incoming_preset(&preset, app);
                }
            } else if (raw[3] == VIZ_PKT_REC_STATE && raw_len >= 6u) {
                on_incoming_rec_state(raw[4], (int8_t)raw[5], app);
            } else if (raw[3] == VIZ_PKT_WIFI_PROVISION) {
                char ssid[33], pass[64];
                if (viz_proto_parse_wifi_creds(raw, raw_len, ssid, sizeof(ssid), pass, sizeof(pass))) {
                    on_wifi_provision(ssid, pass, app);
                }
            }
        }
    }
}

void fm1_viz_app_shutdown(fm1_viz_app_t *app) {
    if (!app) return;
    teardown_all_transports(app);
}
