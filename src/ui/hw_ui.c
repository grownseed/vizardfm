#include "hw_ui.h"
#include "../viz/gfx.h"
#include "../viz/palettes.h"
#include "../viz/scene.h"
#include <stdio.h>
#include <string.h>

#define GLO_LONG_PRESS_MS 600u

/* Physical M-VAVE FM-1 27-key layout (F3 = 0 .. G5 = 26):
 *   11 black keys: F#3(1), G#3(3), A#3(5), C#4(8), D#4(10), F#4(13), G#4(15), A#4(17), C#5(20), D#5(22), F#5(25)
 *   16 white keys: F3(0), G3(2), A3(4), B3(6), C4(7), D4(9), E4(11), F4(12), G4(14), A4(16), B4(18), C5(19), D5(21), E5(23), F5(24), G5(26)
 * Presets/scenes map 1-to-1 to black keys 1..10 (11th black key F#5 ignored).
 * Momentary VJ effects map 1-to-1 to white keys 1..15 (16th white key G5 ignored). */
#define FM1_PRESET_KEYS_COUNT 10u
#define FM1_FX_KEYS_COUNT     15u

static const uint8_t k_preset_black_keys[FM1_PRESET_KEYS_COUNT] = {
    1u, 3u, 5u, 8u, 10u, 13u, 15u, 17u, 20u, 22u
};

static const uint8_t k_fx_white_keys[FM1_FX_KEYS_COUNT] = {
    0u, 2u, 4u, 6u, 7u, 9u, 11u, 12u, 14u, 16u, 18u, 19u, 21u, 23u, 24u
};

uint8_t hw_ui_preset_key_index(uint8_t preset_idx) {
    return (preset_idx < FM1_PRESET_KEYS_COUNT) ? k_preset_black_keys[preset_idx] : 0xFFu;
}

uint8_t hw_ui_stinger_key_index(uint8_t stinger_idx) {
    return (stinger_idx < FM1_FX_KEYS_COUNT) ? k_fx_white_keys[stinger_idx] : 0xFFu;
}

static inline int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void emit_ctrl(hw_ui_t *ui, viz_ctrl_subtype_t sub, uint8_t id, uint8_t val, uint8_t aux) {
    if (!ui->cb.on_ctrl_event) return;
    viz_ctrl_pkt_t pkt;
    viz_proto_pack_ctrl(&pkt, ++ui->ctrl_seq, sub, id, val, aux);
    ui->cb.on_ctrl_event(&pkt, ui->cb.ctx);
}

static uint32_t hw_rand32(hw_ui_t *ui) {
    uint32_t x = ui->rng_state ? ui->rng_state : 0x5A17C3D1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    ui->rng_state = x;
    return x;
}

static uint8_t hw_pick_bucket(hw_ui_t *ui, uint8_t count) {
    uint32_t idx = hw_rand32(ui) % (uint32_t)count;
    uint32_t val = ((idx * 2u + 1u) * 128u) / (uint32_t)count;
    return (uint8_t)(val > 255u ? 255u : val);
}

static uint8_t hw_scene_discrete_count(uint8_t scene_id, uint8_t pidx) {
    if (scene_id == VIZ_SCENE_LOGO) return (pidx < 4u) ? 8u : 0u;
    if (pidx >= 5u) return 0u;
    if (scene_id == VIZ_SCENE_HORIZON) return (pidx < 2u) ? 10u : 9u;
    if (scene_id == VIZ_SCENE_ZENITH || scene_id == VIZ_SCENE_TALKING_HEAD) return 9u;
    return 0u;
}

static void hw_format_scene_param(uint8_t scene_id, uint8_t pidx, uint8_t val, char *out, size_t cap) {
    if (scene_id == VIZ_SCENE_LOGO) {
        if (pidx < 4u) {
            static const char *const k_logo[4][8] = {
                { "3D CAROUSEL","SLIDE OUT","UNDULATE","FLIP STACK","EQ PULSE","ORBIT FAN","ACCORDION","CASCADE" },
                { "CYCLE DOWN","CYCLE UP","BEAT SHIFT","PALETTE MAP","LOGO CLASSIC","PAL CYCLE","AUDIO HEAT","NEON SPLIT" },
                { "SYNTH GRID","RADIAL GLOW","STARFIELD","PRISM AURA","SCANLINES","PULSE RINGS","DIAG STRIPES","SPEC WALL" },
                { "DOUBLE DEPTH","NEON OUTLINE","SPLIT SHADE","GHOST ECHO","LED BLOCKS","D3 EXTRUDE","FLOOR MIRROR","FLAT CRISP" },
            };
            snprintf(out, cap, "%s", k_logo[pidx][((uint16_t)val * 8u) >> 8]);
            return;
        }
        if (pidx == 4u) { snprintf(out, cap, "%u%%", (unsigned)(20u + ((uint32_t)val * 180u) / 255u)); return; }
        if (pidx == 5u) { snprintf(out, cap, "%u%%", (unsigned)(25u + ((uint32_t)val * 175u) / 255u)); return; }
        if (pidx == 6u) { snprintf(out, cap, "%u%%", (unsigned)(((uint32_t)val * 100u) / 255u)); return; }
        unsigned z = (val <= 128u) ? (50u + ((uint32_t)val * 50u) / 128u)
                                   : (100u + ((uint32_t)(val - 128u) * 100u) / 127u);
        snprintf(out, cap, "%u%%", z);
        return;
    }
    if (scene_id == VIZ_SCENE_HORIZON || scene_id == VIZ_SCENE_ZENITH || scene_id == VIZ_SCENE_TALKING_HEAD) {
        if (pidx == 5u) {
            unsigned pct = 25u + ((uint32_t)val * 175u) / 255u;
            snprintf(out, cap, "%u%%", pct);
            return;
        }
        if (pidx == 6u) {
            snprintf(out, cap, "%u%%", (unsigned)(((uint32_t)val * 100u) / 255u));
            return;
        }
        if (pidx == 7u) {
            unsigned z = (val <= 128u) ? (50u + ((uint32_t)val * 50u) / 128u)
                                       : (100u + ((uint32_t)(val - 128u) * 100u) / 127u);
            snprintf(out, cap, "%u%%", z);
            return;
        }
        if (scene_id == VIZ_SCENE_HORIZON) {
            static const char *const k_h0[10] = { "NONE","MUSCLE CAR","GROOVER","COWBOY","MOTORBIKE","DIRT BIKE","PENNY-FARTH","CLOUD RIDER","CAPYBARA","ROBOT" };
            static const char *const k_h1[10] = { "NONE","TREES","STREET LIFE","ANIMALS","MORPHING","CHOIR","BIRD FLOCKS","BUNNIES","TRAFFIC","BALL TOSS" };
            static const char *const k_h2[9]  = { "NONE","MOUNTAINS","CITY","BEACH","PSYCHEDELIC","CLOUD SEA","GIANT BOTS","GIANT FACES","MORPH BLOBS" };
            static const char *const k_h3[9]  = { "NONE","SUN+CLOUDS","RAINY NIGHT","DEEP SPACE","FIREWORKS","SNOWY SKY","ALIEN SHIP","TORNADO EYE","BUBBLES" };
            static const char *const k_h4[9]  = { "NONE","SPECTRUM","WAVEFORM","3D MESH","VECTORSCOPE","RADIAL HALO","3D TUNNEL","WATERFALL","LIQUID MESH" };
            if (pidx == 0u) snprintf(out, cap, "%s", k_h0[((uint16_t)val * 10u) >> 8]);
            else if (pidx == 1u) snprintf(out, cap, "%s", k_h1[((uint16_t)val * 10u) >> 8]);
            else if (pidx == 2u) snprintf(out, cap, "%s", k_h2[((uint16_t)val * 9u) >> 8]);
            else if (pidx == 3u) snprintf(out, cap, "%s", k_h3[((uint16_t)val * 9u) >> 8]);
            else snprintf(out, cap, "%s", k_h4[((uint16_t)val * 9u) >> 8]);
            return;
        }
        if (scene_id == VIZ_SCENE_ZENITH) {
            static const char *const k_z[5][9] = {
                { "NONE","PLANE","HELICOPTER","UFO","PHOENIX","BIG BEE","FLYING PIG","3 CIRCLES","GROOVER" },
                { "NONE","MONSTERS","INVADERS","BIRDS","PLANES","SMALL UFOS","WING SHEEP","FLIES","GAME OF LIFE" },
                { "NONE","SPARSE CLD","DENSE CLD","BUBBLES","SPEED LINES","LASERS","EXPLOSIONS","WIND GUSTS","LEAVES" },
                { "NONE","CITYSCAPE","MTNS/RIVERS","TREES","BIG SHIP","ARMY VEH","WAVY OCEAN","ZIG-ZAGS","MATRIX TEXT" },
                { "NONE","SIDE BARS","VERT WAVE","RADAR SWEEP","TOPO RINGS","SONAR","WARP CORR","SPECTROGRAM","ENERGY GRID" },
            };
            snprintf(out, cap, "%s", k_z[pidx][((uint16_t)val * 9u) >> 8]);
            return;
        }
        static const char *const k_th[5][9] = {
            { "NONE","NEWS ANCHOR","CHARLIE","MONSTER","ROBOT","CLOWN","FROG","GIANT BABY","GHOST" },
            { "NONE","NEWS DESK","DJ BOOTH","SYNTH DECK","PODIUM","BAR COUNTER","ARCADE CAB","CTRL PANEL","CAULDRON" },
            { "NONE","BUY NOW!","BREAK NEWS","OBEY","FREE PIZZA","CALL 555","TEST PATT","SODA POP","VOTE YES" },
            { "NONE","CURTAIN","FIRE","CROWD","CITY SKY","SUNBURST","STARFIELD","BRICK WALL","AUDIO WALL" },
            { "NONE","SMOKE","WIND+LEAVES","RAIN","CONFETTI","CRT GLITCH","SPOTLIGHTS","SNOW","CAM FLASH" },
        };
        snprintf(out, cap, "%s", k_th[pidx][((uint16_t)val * 9u) >> 8]);
        return;
    }
    if (scene_id == 1u && pidx == 0u) { snprintf(out, cap, "%u SHAPES", (unsigned)(3u + (val >> 5))); return; }
    if (scene_id == 2u && (pidx == 0u || pidx == 1u)) { snprintf(out, cap, "%uX", (unsigned)(1u + (val >> 5))); return; }
    if (scene_id == 2u && pidx == 7u) { snprintf(out, cap, "%s", val >= 128u ? "ON" : "OFF"); return; }
    if (scene_id == 3u && pidx == 2u) { snprintf(out, cap, "%u RINGS", (unsigned)(3u + (val >> 5))); return; }
    if (scene_id == 4u && pidx == 1u) { snprintf(out, cap, "%u LINES", (unsigned)(8u + (val >> 3))); return; }
    if (scene_id == 4u && pidx == 2u) { snprintf(out, cap, "%u LVL", (unsigned)(2u + (val >> 5))); return; }
    if (scene_id == 5u && pidx == 0u) { snprintf(out, cap, "%u:1", (unsigned)(1u + (val >> 5))); return; }
    snprintf(out, cap, "%u%%", (unsigned)(((uint32_t)val * 100u) / 255u));
}

static void hw_randomize_options(hw_ui_t *ui, viz_frame_t *frame) {
    if (frame->scene_id == VIZ_SCENE_LOGO) {
        uint8_t n = (uint8_t)(2u + (hw_rand32(ui) % 3u));
        for (uint8_t i = 0; i < n; i++) {
            uint8_t k = (uint8_t)(hw_rand32(ui) % 4u);
            frame->params[k] = hw_pick_bucket(ui, 8u);
            emit_ctrl(ui, VIZ_CTRL_KNOB, k, frame->params[k], 0);
        }
    } else if (frame->scene_id == VIZ_SCENE_HORIZON ||
        frame->scene_id == VIZ_SCENE_ZENITH ||
        frame->scene_id == VIZ_SCENE_TALKING_HEAD) {
        static const uint8_t k_hor_counts[5] = { 10, 10, 9, 9, 9 };
        static const uint8_t k_nine_counts[5] = { 9,  9, 9, 9, 9 };
        const uint8_t *k_counts = (frame->scene_id == VIZ_SCENE_HORIZON) ? k_hor_counts : k_nine_counts;
        uint8_t n = (uint8_t)(1u + (hw_rand32(ui) % 4u));
        for (uint8_t i = 0; i < n; i++) {
            uint8_t k = (uint8_t)(hw_rand32(ui) % 5u);
            frame->params[k] = hw_pick_bucket(ui, k_counts[k]);
            emit_ctrl(ui, VIZ_CTRL_KNOB, k, frame->params[k], 0);
        }
    } else {
        uint8_t n = (uint8_t)(3u + (hw_rand32(ui) % 3u));
        for (uint8_t i = 0; i < n; i++) {
            uint8_t k = (uint8_t)(hw_rand32(ui) % 8u);
            frame->params[k] = (uint8_t)(hw_rand32(ui) & 0xFFu);
            emit_ctrl(ui, VIZ_CTRL_KNOB, k, frame->params[k], 0);
        }
    }
}

static void hw_randomize_colors(hw_ui_t *ui, viz_frame_t *frame) {
    uint8_t np = viz_palettes_count();
    if (np <= 1u) return;
    uint8_t next_p = (uint8_t)(hw_rand32(ui) % np);
    if (next_p == frame->palette_id) next_p = (uint8_t)((next_p + 1u) % np);
    frame->palette_id = next_p;
    emit_ctrl(ui, VIZ_CTRL_PALETTE, 0, frame->palette_id, 0);
}

static void hw_randomize_preset(hw_ui_t *ui, viz_frame_t *frame) {
    /* Strictly switch ONLY the active scene/preset (preserving current knobs & palette) */
    uint8_t next_sc = (uint8_t)(hw_rand32(ui) % VIZ_BUILTIN_SCENES);
    if (next_sc == frame->scene_id) next_sc = (uint8_t)((next_sc + 1u) % VIZ_BUILTIN_SCENES);
    frame->scene_id = next_sc;
    emit_ctrl(ui, VIZ_CTRL_SCENE, 0, frame->scene_id, 0);
}

void hw_ui_init(hw_ui_t *ui, const hw_ui_callbacks_t *cb) {
    memset(ui, 0, sizeof(*ui));
    ui->screen = UI_SCREEN_CANVAS;
    ui->bpm = 120;
    ui->prev_master_pot = 128;
    ui->rng_state = 0x5A17C3D1u;
    snprintf(ui->status_url, sizeof(ui->status_url), "http://%s", FM1_VIZ_SOFTAP_IP);
    snprintf(ui->status_net, sizeof(ui->status_net), "AP: %s", FM1_VIZ_SOFTAP_SSID);
    if (cb) ui->cb = *cb;
}

void hw_ui_show_toast(hw_ui_t *ui, const char *title, const char *subtitle, uint32_t now_ms) {
    ui->hud_kind = HUD_TOAST;
    ui->hud_expire_ms = now_ms + VIZ_HUD_TIMEOUT_MS;
    snprintf(ui->hud_label, sizeof(ui->hud_label), "%s", title ? title : "");
    snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%s", subtitle ? subtitle : "");
}

void hw_ui_set_network_status(hw_ui_t *ui, fm1_op_mode_t mode, const char *net_info, const char *url) {
    ui->active_mode = mode;
    if (net_info) snprintf(ui->status_net, sizeof(ui->status_net), "%s", net_info);
    if (url)      snprintf(ui->status_url, sizeof(ui->status_url), "%s", url);
}

void hw_ui_set_recording_state(hw_ui_t *ui, viz_frame_t *frame, bool recording) {
    ui->bbs_recording = recording;
    if (frame) {
        if (recording) frame->flags |= VIZ_FLAG_REC_ACTIVE;
        else           frame->flags &= (uint8_t)~VIZ_FLAG_REC_ACTIVE;
    }
}

static void handle_tap_tempo(hw_ui_t *ui, uint32_t now_ms) {
    if (ui->tap_count > 0 && (now_ms - ui->tap_times_ms[ui->tap_count - 1u]) > 2000u) {
        ui->tap_count = 0;
    }
    if (ui->tap_count < 4u) {
        ui->tap_times_ms[ui->tap_count++] = now_ms;
    } else {
        ui->tap_times_ms[0] = ui->tap_times_ms[1];
        ui->tap_times_ms[1] = ui->tap_times_ms[2];
        ui->tap_times_ms[2] = ui->tap_times_ms[3];
        ui->tap_times_ms[3] = now_ms;
    }
    if (ui->tap_count >= 2u) {
        uint32_t span = ui->tap_times_ms[ui->tap_count - 1u] - ui->tap_times_ms[0];
        uint32_t avg_ms = span / (uint32_t)(ui->tap_count - 1u);
        if (avg_ms >= 250u && avg_ms <= 1500u) {
            ui->bpm = (uint8_t)clamp_int((int)(60000u / avg_ms), 40, 240);
            ui->last_beat_ms = now_ms;
            emit_ctrl(ui, VIZ_CTRL_TAP_TEMPO, 0, (uint8_t)(ui->bpm - 40u), 0);
            char sub[24];
            snprintf(sub, sizeof(sub), "%u BPM", ui->bpm);
            hw_ui_show_toast(ui, "TAP TEMPO", sub, now_ms);
        }
    }
}

void hw_ui_process_input(hw_ui_t *ui,
                         const hal_input_state_t *in,
                         viz_frame_t *frame,
                         viz_global_cfg_t *gcfg,
                         uint32_t now_ms) {
    if (!ui || !in || !frame || !gcfg) return;

    uint16_t pressed  = (uint16_t)(in->buttons_state & ~ui->prev_buttons);
    uint16_t held     = in->buttons_state;
    bool     edit_held = (held & (1u << BTN_EDIT)) != 0;

    /* ---- Long-press GLO detection ---- */
    if (pressed & (1u << BTN_GLO)) {
        ui->glo_press_ms = now_ms;
        ui->glo_long_fired = false;
    }
    if ((held & (1u << BTN_GLO)) && !ui->glo_long_fired) {
        if ((now_ms - ui->glo_press_ms) >= GLO_LONG_PRESS_MS) {
            ui->glo_long_fired = true;
            ui->screen = (ui->screen == UI_SCREEN_GLO_SYSTEM) ? UI_SCREEN_CANVAS : UI_SCREEN_GLO_SYSTEM;
        }
    }

    /* ---- HOME (Short): dismiss overlays / GLO screen to pure canvas & notify BBS ---- */
    if (pressed & (1u << BTN_HOME)) {
        ui->screen = UI_SCREEN_CANVAS;
        ui->hud_kind = HUD_NONE;
        ui->hud_expire_ms = 0;
        emit_ctrl(ui, VIZ_CTRL_GRAPHICS_ONLY, 0, 1, 0);
    }

    /* ---- OCT- / OCT+: Mode switcher in GLO screen, or scene bank shift in Canvas ---- */
    if (pressed & (1u << BTN_OCT_MINUS)) {
        if (ui->screen == UI_SCREEN_GLO_SYSTEM) {
            int m = ((int)ui->active_mode + 2) % 3;
            ui->active_mode = (fm1_op_mode_t)m;
            if (ui->cb.on_mode_change_req) ui->cb.on_mode_change_req(ui->active_mode, ui->cb.ctx);
        } else {
            ui->scene_bank = (ui->scene_bank == 0) ? 0 : (uint8_t)(ui->scene_bank - 1u);
            char sub[24];
            snprintf(sub, sizeof(sub), "BANK %u", ui->scene_bank + 1u);
            hw_ui_show_toast(ui, "SCENE BANK", sub, now_ms);
        }
    }
    if (pressed & (1u << BTN_OCT_PLUS)) {
        if (ui->screen == UI_SCREEN_GLO_SYSTEM) {
            int m = ((int)ui->active_mode + 1) % 3;
            ui->active_mode = (fm1_op_mode_t)m;
            if (ui->cb.on_mode_change_req) ui->cb.on_mode_change_req(ui->active_mode, ui->cb.ctx);
        } else {
            if (ui->scene_bank < 1u) ui->scene_bank++;
            char sub[24];
            snprintf(sub, sizeof(sub), "BANK %u", ui->scene_bank + 1u);
            hw_ui_show_toast(ui, "SCENE BANK", sub, now_ms);
        }
    }

    /* ---- Function Buttons (FX, ENV, LFO, ARP, SEQ, PLAY, REC, SAVE) ---- */
    if (pressed & (1u << BTN_FX)) {
        frame->flags ^= VIZ_FLAG_FX_TRAILS;
        emit_ctrl(ui, VIZ_CTRL_FLAGS, 0, frame->flags, 0);
        hw_ui_show_toast(ui, "FX TRAILS", (frame->flags & VIZ_FLAG_FX_TRAILS) ? "ON" : "OFF", now_ms);
    }
    if (pressed & (1u << BTN_ENV)) {
        frame->flags ^= VIZ_FLAG_BEAT_PUNCH;
        emit_ctrl(ui, VIZ_CTRL_FLAGS, 0, frame->flags, 0);
        hw_ui_show_toast(ui, "ENV RESPONSE", (frame->flags & VIZ_FLAG_BEAT_PUNCH) ? "BEAT PUNCH" : "SMOOTH RMS", now_ms);
    }
    if (pressed & (1u << BTN_LFO)) {
        frame->flags ^= VIZ_FLAG_LFO_DRIFT;
        emit_ctrl(ui, VIZ_CTRL_FLAGS, 0, frame->flags, 0);
        hw_ui_show_toast(ui, "LFO DRIFT", (frame->flags & VIZ_FLAG_LFO_DRIFT) ? "ON" : "OFF", now_ms);
    }
    if (pressed & (1u << BTN_ARP)) {
        viz_symmetry_t sym = viz_frame_get_symmetry(frame);
        sym = (viz_symmetry_t)(((int)sym + 1) % 3);
        viz_frame_set_symmetry(frame, sym);
        emit_ctrl(ui, VIZ_CTRL_FLAGS, 0, frame->flags, 0);
        const char *lbl = (sym == VIZ_SYM_OFF) ? "OFF" : (sym == VIZ_SYM_2WAY ? "2-WAY" : "4-WAY");
        hw_ui_show_toast(ui, "SYMMETRY", lbl, now_ms);
    }
    if (pressed & (1u << BTN_SEQ)) {
        if (edit_held) {
            /* EDIT + SEQ: instant Randomize Options within active scene/preset */
            ui->rng_state ^= now_ms;
            hw_randomize_options(ui, frame);
            hw_ui_show_toast(ui, "RAND OPTIONS", viz_scene_get(frame->scene_id)->name, now_ms);
        } else {
            ui->auto_rand_mode = (uint8_t)((ui->auto_rand_mode + 1u) % 8u);
            gcfg->auto_rand_mode = ui->auto_rand_mode;
            ui->beat_count = 0;
            ui->last_beat_ms = now_ms;
            if (ui->auto_rand_mode == VIZ_AUTO_OFF) {
                frame->flags &= (uint8_t)~VIZ_FLAG_SEQ_AUTO;
            } else {
                frame->flags |= VIZ_FLAG_SEQ_AUTO;
            }
            emit_ctrl(ui, VIZ_CTRL_FLAGS, 0, frame->flags, 0);
            emit_ctrl(ui, VIZ_CTRL_GLOBAL_PARAM, 4, ui->auto_rand_mode, 0);
            static const char *const k_auto_lbl[8] = {
                "OFF", "PRESETS", "OPTIONS", "PRESETS+OPTS",
                "COLORS", "PRESETS+COL", "OPTS+COLORS", "ALL (P+O+C)"
            };
            hw_ui_show_toast(ui, "AUTO RANDOM", k_auto_lbl[ui->auto_rand_mode], now_ms);
        }
    }
    if (pressed & (1u << BTN_PLAY)) {
        if (edit_held) {
            /* EDIT + PLAY: instant Randomize Preset / Scene */
            ui->rng_state ^= now_ms ^ 0x9E3779B9u;
            hw_randomize_preset(ui, frame);
            hw_ui_show_toast(ui, "RAND PRESET", viz_scene_get(frame->scene_id)->name, now_ms);
        } else {
            frame->flags ^= VIZ_FLAG_FREEZE;
            emit_ctrl(ui, VIZ_CTRL_FLAGS, 0, frame->flags, 0);
            hw_ui_show_toast(ui, "FRAME", (frame->flags & VIZ_FLAG_FREEZE) ? "FROZEN" : "LIVE", now_ms);
        }
    }
    if (pressed & (1u << BTN_REC)) {
        if (edit_held) {
            /* EDIT + REC: instant Randomize Color Palette (ALGO) */
            ui->rng_state ^= now_ms ^ 0x7F4A7C15u;
            hw_randomize_colors(ui, frame);
            hw_ui_show_toast(ui, "RAND COLORS", viz_palette_get(frame->palette_id)->name, now_ms);
        } else {
            handle_tap_tempo(ui, now_ms);
        }
    }

    /* ---- Encoders: PRESETS, ALGORITHM, SELECT ---- */
    if (in->encoder_delta[ENC_PRESETS] != 0) {
        uint8_t n = viz_scenes_count();
        int next = ((int)frame->scene_id + in->encoder_delta[ENC_PRESETS]) % (int)n;
        if (next < 0) next += n;
        frame->scene_id = (uint8_t)next;
        emit_ctrl(ui, VIZ_CTRL_SCENE, 0, frame->scene_id, 0);
        ui->hud_kind = HUD_SCENE_BANNER;
        ui->hud_expire_ms = now_ms + VIZ_HUD_TIMEOUT_MS;
        snprintf(ui->hud_label, sizeof(ui->hud_label), "SCENE %u", frame->scene_id + 1u);
        snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%s", viz_scene_get(frame->scene_id)->name);
    }

    if (in->encoder_delta[ENC_ALGORITHM] != 0) {
        uint8_t n = viz_palettes_count();
        int next = ((int)frame->palette_id + in->encoder_delta[ENC_ALGORITHM]) % (int)n;
        if (next < 0) next += n;
        frame->palette_id = (uint8_t)next;
        emit_ctrl(ui, VIZ_CTRL_PALETTE, 0, frame->palette_id, 0);
        ui->hud_kind = HUD_PALETTE_BANNER;
        ui->hud_expire_ms = now_ms + VIZ_HUD_TIMEOUT_MS;
        snprintf(ui->hud_label, sizeof(ui->hud_label), "PALETTE %u", frame->palette_id + 1u);
        snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%s", viz_palette_get(frame->palette_id)->name);
    }

    if (in->encoder_delta[ENC_SELECT] != 0 || (pressed & (1u << BTN_TEMPO_AUX))) {
        if (ui->screen == UI_SCREEN_GLO_SYSTEM && ui->active_mode == FM1_MODE_WIFI_SOFTAP) {
            ui->glo_qr_url_mode = !ui->glo_qr_url_mode;
        } else {
            int delta = in->encoder_delta[ENC_SELECT] ? in->encoder_delta[ENC_SELECT] : 1;
            int next = ((int)ui->knob_page + delta) & 1;
            ui->knob_page = (uint8_t)next;
            char sub[24];
            snprintf(sub, sizeof(sub), "PAGE %u / 2", ui->knob_page + 1u);
            hw_ui_show_toast(ui, "KNOB PAGE", sub, now_ms);
        }
    }

    /* ---- KNOB 1-4 (Normal = Scene params[0..7], Shift EDIT held = Global settings) ---- */
    for (int k = 0; k < 4; k++) {
        int8_t d = in->encoder_delta[ENC_KNOB1 + k];
        if (d == 0) continue;

        if (edit_held) {
            bool cfg_changed = true;
            if (k == 0) {
                gcfg->tft_brightness = (uint8_t)clamp_int((int)gcfg->tft_brightness + d * 8, 10, 255);
                hal_display_set_brightness(gcfg->tft_brightness);
                ui->hud_val = gcfg->tft_brightness;
                snprintf(ui->hud_label, sizeof(ui->hud_label), "BRIGHTNESS");
                snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%u%%", (unsigned)(gcfg->tft_brightness * 100u / 255u));
            } else if (k == 1) {
                gcfg->sync_delay_ms = (uint8_t)clamp_int((int)gcfg->sync_delay_ms + d * 5, 0, VIZ_SYNC_DELAY_MAX_MS);
                ui->hud_val = (uint8_t)((uint32_t)gcfg->sync_delay_ms * 255u / VIZ_SYNC_DELAY_MAX_MS);
                snprintf(ui->hud_label, sizeof(ui->hud_label), "SYNC DELAY");
                snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%u MS", gcfg->sync_delay_ms);
            } else if (k == 2) {
                gcfg->fft_smoothing = (uint8_t)clamp_int((int)gcfg->fft_smoothing + d * 8, 0, 245);
                ui->hud_val = gcfg->fft_smoothing;
                snprintf(ui->hud_label, sizeof(ui->hud_label), "FFT SMOOTH");
                snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%u%%", (unsigned)(gcfg->fft_smoothing * 100u / 245u));
            } else {
                gcfg->auto_cycle_bars = (uint8_t)clamp_int((int)gcfg->auto_cycle_bars + d, 1, 32);
                ui->hud_val = (uint8_t)((uint32_t)gcfg->auto_cycle_bars * 255u / 32u);
                snprintf(ui->hud_label, sizeof(ui->hud_label), "CYCLE BARS");
                snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%u BARS", gcfg->auto_cycle_bars);
            }
            ui->hud_kind = HUD_GLOBAL_PARAM;
            ui->hud_knob_idx = (uint8_t)k;
            ui->hud_expire_ms = now_ms + VIZ_HUD_TIMEOUT_MS;
            emit_ctrl(ui, VIZ_CTRL_GLOBAL_PARAM, (uint8_t)k, ui->hud_val, 0);
            if (cfg_changed && ui->cb.on_global_cfg_changed) {
                ui->cb.on_global_cfg_changed(gcfg, ui->cb.ctx);
            }
        } else {
            uint8_t pidx = (uint8_t)(ui->knob_page * 4u + (uint8_t)k);
            uint8_t disc = hw_scene_discrete_count(frame->scene_id, pidx);
            if (disc > 0u) {
                /* Discrete option knob: 1 click = 1 option, wrapping cleanly around both ends */
                int cur = ((int)frame->params[pidx] * (int)disc) >> 8;
                int next = (cur + (int)d) % (int)disc;
                if (next < 0) next += (int)disc;
                uint32_t center = ((uint32_t)next * 256u + 128u) / (uint32_t)disc;
                frame->params[pidx] = (uint8_t)(center > 255u ? 255u : center);
            } else {
                /* Continuous knob: wraps cleanly past 255 -> 0 and below 0 -> 255 */
                int nv = ((int)frame->params[pidx] + (int)d * 6) & 0xFF;
                frame->params[pidx] = (uint8_t)nv;
            }
            emit_ctrl(ui, VIZ_CTRL_KNOB, pidx, frame->params[pidx], 0);
            ui->hud_kind = HUD_KNOB_ARC;
            ui->hud_knob_idx = pidx;
            ui->hud_val = frame->params[pidx];
            ui->hud_expire_ms = now_ms + VIZ_HUD_TIMEOUT_MS;
            const viz_scene_t *sc = viz_scene_get(frame->scene_id);
            snprintf(ui->hud_label, sizeof(ui->hud_label), "K%u %s", (unsigned)(pidx + 1u), sc->param_labels[pidx]);
            hw_format_scene_param(frame->scene_id, pidx, frame->params[pidx], ui->hud_sublabel, sizeof(ui->hud_sublabel));
        }
    }

    /* ---- MASTER analog pot (0% ambient drift to 200% high gain) ---- */
    int pot_diff = (int)in->master_pot - (int)ui->prev_master_pot;
    if (pot_diff < -2 || pot_diff > 2) {
        ui->prev_master_pot = in->master_pot;
        gcfg->master_gain = in->master_pot;
        emit_ctrl(ui, VIZ_CTRL_MASTER_GAIN, 0, gcfg->master_gain, 0);
        ui->hud_kind = HUD_KNOB_ARC;
        ui->hud_val = gcfg->master_gain;
        ui->hud_expire_ms = now_ms + VIZ_HUD_TIMEOUT_MS;
        snprintf(ui->hud_label, sizeof(ui->hud_label), "MASTER GAIN");
        snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%u%%", (unsigned)((uint32_t)gcfg->master_gain * 200u / 255u));
    }

    /* ---- 27 Backlit Silicone Keys (F3..G5) ---- */
    uint32_t key_pressed  = in->keys_state & ~ui->prev_keys;
    uint32_t key_released = ~in->keys_state & ui->prev_keys;

    /* Black keys 1..10 (F#3..D#5): direct preset/scene selection (11th black key F#5 ignored, no repeats) */
    for (uint8_t b = 0; b < FM1_PRESET_KEYS_COUNT; b++) {
        uint32_t bit = 1u << k_preset_black_keys[b];
        if (key_pressed & bit) {
            if (ui->scene_bank > 0u && ui->cb.on_load_preset) {
                char pname[24] = {0};
                if (ui->cb.on_load_preset(b, frame, pname, sizeof(pname), ui->cb.ctx)) {
                    emit_ctrl(ui, VIZ_CTRL_SCENE, 0, frame->scene_id, 0);
                    emit_ctrl(ui, VIZ_CTRL_PALETTE, 0, frame->palette_id, 0);
                    emit_ctrl(ui, VIZ_CTRL_FLAGS, 0, frame->flags, 0);
                    for (uint8_t p = 0; p < 8u; p++) {
                        emit_ctrl(ui, VIZ_CTRL_KNOB, p, frame->params[p], 0);
                    }
                    hw_ui_show_toast(ui, "PRESET LOAD", pname[0] ? pname : "SLOT", now_ms);
                } else {
                    char sub[24];
                    snprintf(sub, sizeof(sub), "SLOT %u", (unsigned)(b + 1u));
                    hw_ui_show_toast(ui, "EMPTY PRESET", sub, now_ms);
                }
                continue;
            }
            if (b < viz_scenes_count()) {
                frame->scene_id = b;
                emit_ctrl(ui, VIZ_CTRL_SCENE, 0, frame->scene_id, 0);
                ui->hud_kind = HUD_SCENE_BANNER;
                ui->hud_expire_ms = now_ms + VIZ_HUD_TIMEOUT_MS;
                snprintf(ui->hud_label, sizeof(ui->hud_label), "SCENE %u", (unsigned)(b + 1u));
                snprintf(ui->hud_sublabel, sizeof(ui->hud_sublabel), "%s", viz_scene_get(frame->scene_id)->name);
            }
        }
    }

    /* White keys 1..15 (F3..F5): momentary VJ effects/stingers (16th white key G5 ignored, no repeats) */
    for (uint8_t s = 0; s < FM1_FX_KEYS_COUNT; s++) {
        uint32_t bit = 1u << k_fx_white_keys[s];
        if (key_pressed & bit) {
            ui->stinger_mask |= (uint16_t)(1u << s);
            emit_ctrl(ui, VIZ_CTRL_STINGER, s, 1, 0);
        } else if (key_released & bit) {
            ui->stinger_mask &= (uint16_t)~(1u << s);
            emit_ctrl(ui, VIZ_CTRL_STINGER, s, 0, 0);
        }
    }

    /* ---- SAVE button (snapshot current scene + parameters after encoder updates) ---- */
    if (pressed & (1u << BTN_SAVE)) {
        uint8_t slot = (uint8_t)(frame->scene_id % VIZ_MAX_USER_PRESETS);
        if (ui->cb.on_save_preset) ui->cb.on_save_preset(slot, ui->cb.ctx);
        char sub[24];
        snprintf(sub, sizeof(sub), "SLOT %u", slot + 1u);
        hw_ui_show_toast(ui, "SAVED PRESET", sub, now_ms);
    }

    ui->prev_buttons = in->buttons_state;
    ui->prev_keys    = in->keys_state;
}

void hw_ui_tick(hw_ui_t *ui,
                viz_frame_t *frame,
                const viz_global_cfg_t *gcfg,
                uint32_t now_ms) {
    if (!ui || !frame || !gcfg) return;

    /* Expire transient 1.5s HUD */
    if (ui->hud_kind != HUD_NONE && now_ms >= ui->hud_expire_ms) {
        ui->hud_kind = HUD_NONE;
    }

    /* Beat clock for REC LED pulse & standalone SEQ auto-randomize cycling
     * (When linked to BBS, BBS owns the single Auto-Randomize timer to prevent double-firing!) */
    if (ui->last_beat_ms == 0u) {
        ui->last_beat_ms = now_ms;
        return;
    }
    uint32_t beat_ms = (ui->bpm > 0) ? (60000u / ui->bpm) : 500u;
    if ((now_ms - ui->last_beat_ms) >= beat_ms) {
        ui->last_beat_ms = now_ms;
        ui->beat_count++;
        if (!ui->ext_clock_master && (frame->flags & VIZ_FLAG_SEQ_AUTO) &&
            !(frame->flags & VIZ_FLAG_FREEZE) && ui->auto_rand_mode != VIZ_AUTO_OFF) {
            uint32_t beats_per_cycle = (uint32_t)(gcfg->auto_cycle_bars ? gcfg->auto_cycle_bars : 4u) * 4u;
            if (ui->beat_count % beats_per_cycle == 0) {
                ui->rng_state ^= now_ms ^ (ui->beat_count * 2654435761u);
                if (ui->auto_rand_mode & VIZ_AUTO_PRESETS) hw_randomize_preset(ui, frame);
                if (ui->auto_rand_mode & VIZ_AUTO_OPTIONS) hw_randomize_options(ui, frame);
                if (ui->auto_rand_mode & VIZ_AUTO_COLORS)  hw_randomize_colors(ui, frame);
            }
        }
    }
}

void hw_ui_update_leds(const hw_ui_t *ui, const viz_frame_t *frame, uint32_t now_ms) {
    if (!ui || !frame) return;

    hal_led_set_button(BTN_FX,   (frame->flags & VIZ_FLAG_FX_TRAILS)  ? LED_ON : LED_DIM);
    hal_led_set_button(BTN_ENV,  (frame->flags & VIZ_FLAG_BEAT_PUNCH) ? LED_ON : LED_DIM);
    hal_led_set_button(BTN_LFO,  (frame->flags & VIZ_FLAG_LFO_DRIFT)  ? LED_ON : LED_DIM);

    viz_symmetry_t sym = viz_frame_get_symmetry(frame);
    hal_led_set_button(BTN_ARP, sym == VIZ_SYM_OFF ? LED_DIM : (sym == VIZ_SYM_2WAY ? LED_AMBER : LED_GREEN));
    fm1_led_color_t seq_led = LED_DIM;
    if (frame->flags & VIZ_FLAG_SEQ_AUTO) {
        seq_led = (ui->auto_rand_mode == VIZ_AUTO_PRESETS) ? LED_GREEN :
                  (ui->auto_rand_mode == VIZ_AUTO_OPTIONS || ui->auto_rand_mode == VIZ_AUTO_COLORS) ? LED_AMBER : LED_ON;
    }
    hal_led_set_button(BTN_SEQ, seq_led);
    hal_led_set_button(BTN_PLAY, (frame->flags & VIZ_FLAG_FREEZE)   ? LED_AMBER : LED_ON);

    /* REC LED: solid red only when BBS is recording MP4 (off when idle) */
    (void)now_ms;
    hal_led_set_button(BTN_REC,
                       (ui->bbs_recording || (frame->flags & VIZ_FLAG_REC_ACTIVE)) ? LED_RED : LED_OFF);

    hal_led_set_button(BTN_GLO,  ui->screen == UI_SCREEN_GLO_SYSTEM ? LED_GREEN : LED_DIM);
    hal_led_set_button(BTN_HOME, ui->screen == UI_SCREEN_CANVAS ? LED_DIM : LED_ON);
    hal_led_set_button(BTN_OCT_MINUS, ui->scene_bank == 0 ? LED_ON : LED_DIM);
    hal_led_set_button(BTN_OCT_PLUS,  ui->scene_bank > 0  ? LED_ON : LED_DIM);

    /* Clear all 27 key LEDs first so unused keys (11th black F#5, 16th white G5) stay dark */
    for (uint8_t k = 0; k < FM1_NUM_KEYS; k++) {
        hal_led_set_key(k, 0u);
    }
    /* Black keys 1..10: active preset/scene LED lit bright */
    for (uint8_t b = 0; b < FM1_PRESET_KEYS_COUNT; b++) {
        bool active = (ui->scene_bank == 0u) && (b == frame->scene_id);
        hal_led_set_key(k_preset_black_keys[b], active ? 255u : 20u);
    }
    /* White keys 1..15: momentary VJ effect highlight */
    for (uint8_t s = 0; s < FM1_FX_KEYS_COUNT; s++) {
        bool held = (ui->stinger_mask & (1u << s)) != 0;
        hal_led_set_key(k_fx_white_keys[s], held ? 255u : 12u);
    }

    hal_led_commit();
}

static void render_glo_screen(const hw_ui_t *ui, uint16_t *fb, const viz_global_cfg_t *gcfg) {
    uint16_t bg = rgb565(8, 12, 16);
    uint16_t fg = rgb565(230, 245, 240);
    uint16_t acc = rgb565(40, 220, 175);
    uint16_t dim = rgb565(120, 140, 150);

    gfx_clear(fb, bg);
    gfx_draw_rect(fb, 2, 2, 236, 236, acc);
    gfx_fill_rect(fb, 2, 2, 236, 22, rgb565(18, 48, 44));
    gfx_draw_text(fb, 10, 9, "VIZARD", fg, 1);
    gfx_draw_text(fb, 46, 9, "FM", rgb565(255, 184, 77), 1);
    gfx_draw_text(fb, 64, 9, "SYSTEM", acc, 1);

    char bat[16];
    snprintf(bat, sizeof(bat), "BAT %u%%", hal_battery_percent());
    gfx_draw_text(fb, 178, 9, bat, acc, 1);

    const char *mode_str =
        (ui->active_mode == FM1_MODE_USB_HOST_STANDALONE) ? "MODE 1: USB HOST" :
        (ui->active_mode == FM1_MODE_WIFI_STA)            ? "MODE 2: WIFI STA" :
                                                            "MODE 3: SOFTAP";
    gfx_draw_text(fb, 10, 30, mode_str, acc, 1);

    char qr_payload[64];
    if (ui->active_mode == FM1_MODE_WIFI_SOFTAP) {
        char ap_line[36];
        snprintf(ap_line, sizeof(ap_line), "AP:%s PW:%s", FM1_VIZ_SOFTAP_SSID, FM1_VIZ_SOFTAP_PASS);
        gfx_draw_text(fb, 10, 42, ap_line, fg, 1);
        if (!ui->glo_qr_url_mode) {
            gfx_draw_text(fb, 10, 54, "QR: JOIN WIFI (SEL:URL)", dim, 1);
            snprintf(qr_payload, sizeof(qr_payload), "WIFI:T:WPA;S:%s;P:%s;;",
                     FM1_VIZ_SOFTAP_SSID, FM1_VIZ_SOFTAP_PASS);
        } else {
            gfx_draw_text(fb, 10, 54, ui->status_url, dim, 1);
            snprintf(qr_payload, sizeof(qr_payload), "%s", ui->status_url);
        }
    } else {
        gfx_draw_text(fb, 10, 42, ui->status_net, fg, 1);
        gfx_draw_text(fb, 10, 54, ui->status_url, dim, 1);
        snprintf(qr_payload, sizeof(qr_payload), "%s", ui->status_url);
    }

    /* QR Code area (centered 116x116 white card for Wi-Fi join or LAN/AP URL) */
    if (ui->active_mode != FM1_MODE_USB_HOST_STANDALONE && ui->cb.on_draw_qr) {
        gfx_fill_rect(fb, 60, 68, 120, 120, rgb565(255, 255, 255));
        ui->cb.on_draw_qr(fb, 64, 72, 112, qr_payload, ui->cb.ctx);
    } else {
        gfx_draw_rect(fb, 28, 76, 184, 100, dim);
        gfx_draw_text(fb, 46, 104, "DIRECT FM-1 A LINK", fg, 1);
        gfx_draw_text(fb, 54, 122, "WIFI OFF (LOW PWR)", dim, 1);
        gfx_draw_text(fb, 44, 144, "LOCAL FIXED-PT FFT", acc, 1);
    }

    char footer[64];
    if (ui->active_mode != FM1_MODE_USB_HOST_STANDALONE) {
        hal_wifi_get_diag(footer, sizeof(footer));
    } else {
        snprintf(footer, sizeof(footer), "SYNC:%uMS  BR:%u%%", gcfg->sync_delay_ms,
                 (unsigned)(gcfg->tft_brightness * 100u / 255u));
    }
    char *nl = strchr(footer, '\n');
    if (nl) {
        *nl = '\0';
        gfx_draw_text(fb, 10, 192, footer, fg, 1);
        gfx_draw_text(fb, 10, 202, nl + 1, dim, 1);
    } else {
        gfx_draw_text(fb, 10, 198, footer, dim, 1);
    }
    gfx_draw_text(fb, 10, 215,
                  (ui->active_mode == FM1_MODE_WIFI_SOFTAP) ? "OCT:MODE SEL:QR HOME:EX" : "OCT-/+:MODE  HOME:EXIT",
                  acc, 1);
}

void hw_ui_render_overlay(const hw_ui_t *ui,
                          uint16_t *fb,
                          const viz_frame_t *frame,
                          const viz_global_cfg_t *gcfg,
                          uint32_t now_ms) {
    if (!ui || !fb || !frame || !gcfg) return;

    if (ui->screen == UI_SCREEN_GLO_SYSTEM) {
        render_glo_screen(ui, fb, gcfg);
        return;
    }

    /* Subtle 2-square corner knob page indicator (top-right: Page 1 / Page 2) */
    uint16_t dot_on  = rgb565(225, 245, 240);
    uint16_t dot_off = rgb565(46, 62, 66);
    for (int i = 0; i < 2; i++) {
        bool lit = (i == (int)ui->knob_page);
        gfx_fill_rect(fb, 222 + i * 8, 6, 4, 4, lit ? dot_on : dot_off);
    }

    /* Transient 1.5s HUD arc/banner overlay */
    if (ui->hud_kind == HUD_NONE || now_ms >= ui->hud_expire_ms) {
        return;
    }

    uint16_t panel_bg  = rgb565(10, 14, 18);
    uint16_t panel_fg  = rgb565(245, 250, 250);
    uint16_t panel_acc = viz_palette_sample(frame->palette_id, 224);

    if (ui->hud_kind == HUD_KNOB_ARC || ui->hud_kind == HUD_GLOBAL_PARAM) {
        /* Clean readable bottom setting card (shows actual selected setting + slim bar, never obscures center) */
        gfx_fill_rect(fb, 12, 170, 216, 58, panel_bg);
        gfx_draw_rect(fb, 12, 170, 216, 58, panel_acc);
        gfx_draw_text(fb, 22, 178, ui->hud_label, panel_acc, 1);

        size_t slen = strlen(ui->hud_sublabel);
        uint8_t scale = (slen <= 15u) ? 2u : 1u;
        int ty = (scale == 2u) ? 192 : 196;
        gfx_draw_text(fb, 22, ty, ui->hud_sublabel, panel_fg, scale);

        /* Slim progress bar along bottom of card */
        gfx_fill_rect(fb, 22, 216, 196, 5, rgb565(36, 46, 54));
        int fill_w = ((int)ui->hud_val * 196) / 255;
        if (fill_w > 0) gfx_fill_rect(fb, 22, 216, fill_w, 5, panel_acc);
    } else {
        /* Compact bottom toast banner */
        gfx_fill_rect(fb, 16, 186, 208, 40, panel_bg);
        gfx_draw_rect(fb, 16, 186, 208, 40, panel_acc);
        gfx_draw_text(fb, 26, 194, ui->hud_label, panel_acc, 1);
        gfx_draw_text(fb, 26, 208, ui->hud_sublabel, panel_fg, 1);
    }
}
