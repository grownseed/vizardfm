/* SPDX-License-Identifier: MPL-2.0
 * VizardFM Bare-Metal BLE-MIDI Peripheral Driver for M-VAVE FM-1 (AC7911B / WL82)
 *
 * Wraps the MPL-2.0 clean-room BLE-MIDI stack (src/platform/fm1/ble/) over
 * felucca-bsp's chip/fm1_ble.h. Runs in IRQ 45 (event) + IRQ 29 (RX) at priority 2
 * (below audio DMA and TIMER5), advertising as "VizardFM XXXX" with the standard
 * BLE-MIDI 1.0 service UUID so phones, tablets, laptops, and wireless controllers
 * can drive VizardFM BPM clock, beat pulses, knobs (CC 1-9), and scenes (PC)
 * simultaneously alongside USB, TRS MIDI IN, and Wi-Fi.
 */
#ifndef VIZARD_BLE_FM1_H
#define VIZARD_BLE_FM1_H

#define BLE_DEVICE_NAME "VizardFM"
#define BLE_NAME_SEP    " "
#define BLE_NAME_HEX    1
#define BLE_CENTRAL     0
#define BLE_DIAG        0
#define BLE_LL_ENC      1
#define BLE_SMP_LEGACY  1

#include "ble/ble_stack.c"

/* Dedicated lock-free SPSC rings:
 *   RX: BLE RX IRQ (prio 2) writes, main loop drains (256 slots fits multi-packet SysEx)
 *   TX: main loop writes atomically per SysEx/MIDI msg, BLE ATT event IRQ drains */
#define VIZ_BLE_MIDI_RING_N 256u
#define VIZ_BLE_TX_RING_N   128u
static volatile uint32_t g_ble_midi_ring[VIZ_BLE_MIDI_RING_N];
static volatile uint32_t g_ble_midi_w, g_ble_midi_r;
static volatile uint32_t g_ble_midi_drops;
static volatile uint32_t g_ble_tx_pkt[VIZ_BLE_TX_RING_N];
static volatile uint32_t g_ble_tx_ms[VIZ_BLE_TX_RING_N];
static volatile uint32_t g_ble_tx_w, g_ble_tx_r;
static volatile uint8_t  g_ble_ready;
static bool              g_ble_hw_up;
static bool              g_ble_enabled;
static bool              g_ble_fast_adv = true;
static char              g_ble_name_cache[20] = "VizardFM";

BLE_API int ble_app_midi_peek(uint32_t *pkt, uint32_t *t_ms) {
    uint32_t r = g_ble_tx_r;
    if (r == g_ble_tx_w) return 0;
    *pkt  = g_ble_tx_pkt[r & (VIZ_BLE_TX_RING_N - 1u)];
    *t_ms = g_ble_tx_ms[r & (VIZ_BLE_TX_RING_N - 1u)];
    return 1;
}

BLE_API void ble_app_midi_pop(void) {
    g_ble_tx_r++;
}

static bool vizard_ble_midi_send(const uint8_t *midi_bytes, size_t len) {
    if (!g_ble_ready || !midi_bytes || len == 0u) return false;
    uint32_t t = fm1_ms;
    uint32_t w = g_ble_tx_w;
    uint32_t r = g_ble_tx_r;
    if (midi_bytes[0] == 0xF0u) {
        uint32_t need = (uint32_t)((len + 2u) / 3u);
        if ((uint32_t)(VIZ_BLE_TX_RING_N - (w - r)) < need) return false;
        size_t i = 0u;
        while (i < len) {
            size_t rem = len - i;
            uint8_t b0 = midi_bytes[i];
            uint8_t b1 = (rem > 1u) ? midi_bytes[i + 1u] : 0u;
            uint8_t b2 = (rem > 2u) ? midi_bytes[i + 2u] : 0u;
            uint8_t cin;
            if (rem > 3u)       { cin = 0x04u; i += 3u; }
            else if (rem == 3u) { cin = 0x07u; i += 3u; }
            else if (rem == 2u) { cin = 0x06u; i += 2u; }
            else                { cin = 0x05u; i += 1u; }
            uint32_t slot = w & (VIZ_BLE_TX_RING_N - 1u);
            g_ble_tx_pkt[slot] = (uint32_t)cin | ((uint32_t)b0 << 8) |
                                 ((uint32_t)b1 << 16) | ((uint32_t)b2 << 24);
            g_ble_tx_ms[slot]  = t;
            w++;
        }
        RING_PUBLISH();
        g_ble_tx_w = w;
        return true;
    }
    if (len >= 3u) {
        if ((uint32_t)(w - r) >= VIZ_BLE_TX_RING_N) return false;
        uint8_t cin = (uint8_t)(midi_bytes[0] >> 4);
        uint32_t slot = w & (VIZ_BLE_TX_RING_N - 1u);
        g_ble_tx_pkt[slot] = (uint32_t)cin | ((uint32_t)midi_bytes[0] << 8) |
                             ((uint32_t)midi_bytes[1] << 16) | ((uint32_t)midi_bytes[2] << 24);
        g_ble_tx_ms[slot]  = t;
        RING_PUBLISH();
        g_ble_tx_w = w + 1u;
        return true;
    }
    return false;
}

BLE_API void ble_app_midi_in(uint32_t pkt, uint16_t ts, uint16_t last_ts) {
    (void)ts;
    (void)last_ts;
    if ((uint32_t)(g_ble_midi_w - g_ble_midi_r) >= VIZ_BLE_MIDI_RING_N) {
        g_ble_midi_drops++;
        return;
    }
    /* Tag with cable 2 (BLE MIDI) */
    g_ble_midi_ring[g_ble_midi_w & (VIZ_BLE_MIDI_RING_N - 1u)] = (pkt & ~0xF0u) | 0x20u;
    RING_PUBLISH();
    g_ble_midi_w++;
}

BLE_API void ble_app_state(void) {
    g_ble_ready = (uint8_t)(ble_midi_ready() != 0);
}

#if BLE_SMP_LEGACY
BLE_API void ble_app_bond(const uint8_t rand[8], uint16_t ediv, const uint8_t ltk[16]) {
    (void)rand;
    (void)ediv;
    (void)ltk;
}

BLE_API void ble_app_peer_id(const uint8_t irk[16], const uint8_t addr[6], uint8_t addr_rand) {
    (void)irk;
    (void)addr;
    (void)addr_rand;
}
#endif

static void vizard_ble_ensure_radio(const uint8_t mac_seed[6], bool advertise) {
    if (!g_ble_hw_up) {
        /* Standard AC79 board defaults; fm1_rf_cal_on=1 calibrates live on silicon */
        static const struct ble_rf_trims k_trims = {
            { 0x0Bu, 0x0Bu },
            { 1u, 7u, 4u, 7u, 11u, 1u, 7u },
            { 0 },
            { 0 }
        };

        /* Static random BLE address (Core Vol 6 Part B 1.3.2.1: top two bits of addr[5] = 11) */
        uint8_t addr[6];
        if (mac_seed) {
            addr[0] = mac_seed[5];
            addr[1] = mac_seed[4];
            addr[2] = mac_seed[3];
            addr[3] = mac_seed[2];
            addr[4] = mac_seed[1];
            addr[5] = (uint8_t)(mac_seed[0] | 0xC0u);
        } else {
            uint32_t t = fm1_ticks();
            addr[0] = (uint8_t)(t ^ 0x56u);
            addr[1] = (uint8_t)((t >> 8) ^ 0x49u);
            addr[2] = 0x5Au;
            addr[3] = 0x46u;
            addr[4] = 0x4Du;
            addr[5] = 0xC2u;
        }

        ble_init(addr, 1u);
        {
            const uint8_t *np = NULL;
            uint8_t nl = ble_gap_name(&np);
            if (np && nl > 0u) {
                if (nl >= sizeof(g_ble_name_cache)) nl = sizeof(g_ble_name_cache) - 1u;
                memcpy(g_ble_name_cache, np, nl);
                g_ble_name_cache[nl] = '\0';
            }
        }

        uint32_t f = irq_save();
        if (g_top_locked) fm1_guard_unlock_top();
        fm1_ble_irq_attach(BLE_HW_IRQ_PRIO);
        fm1_ble_irqs_hold(1);
        if (g_top_locked) fm1_guard_lock_top();
        irq_restore(f);

        silence_audio_dma();
        fm1_wdt_feed();
        fm1_rf_cal_on = 1u;
        ble_hw_wl82_start(&k_trims);
        fm1_wdt_feed();
        g_ble_hw_up = true;
    }

    fm1_ble_irqs_hold(1);
    ble_ll_set_adv_interval(g_ble_fast_adv ? 160u : 800u); /* 100 ms fast / 500 ms idle */
    ble_enable(advertise ? 1 : 0);
    fm1_ble_irqs_hold(0);
    g_ble_enabled = advertise;
    if (!advertise) g_ble_ready = 0u;
}

static void vizard_ble_ensure_started(const uint8_t mac_seed[6]) {
    vizard_ble_ensure_radio(mac_seed, true);
}

static void vizard_ble_set_fast_adv(bool fast) {
    if (g_ble_fast_adv == fast) return;
    g_ble_fast_adv = fast;
    if (!g_ble_hw_up || !g_ble_enabled) return;
    fm1_ble_irqs_hold(1);
    ble_ll_set_adv_interval(fast ? 160u : 800u);
    fm1_ble_irqs_hold(0);
}

static void vizard_ble_stop(void) {
    if (!g_ble_hw_up) return;
    fm1_ble_irqs_hold(1);
    ble_enable(0);
    fm1_ble_irqs_hold(0);
    g_ble_ready = 0u;
    g_ble_enabled = false;
}

static void drain_ble_midi(fm1_viz_app_t *app) {
    while (g_ble_midi_r != g_ble_midi_w) {
        uint32_t pkt = g_ble_midi_ring[g_ble_midi_r & (VIZ_BLE_MIDI_RING_N - 1u)];
        g_ble_midi_r++;
        uint8_t cin = (uint8_t)(pkt & 0x0Fu);
        uint8_t bytes[3] = { (uint8_t)(pkt >> 8), (uint8_t)(pkt >> 16), (uint8_t)(pkt >> 24) };
        if (cin == 0x4u || cin == 0x5u || cin == 0x6u || cin == 0x7u) {
            size_t n = (cin == 0x4u || cin == 0x7u) ? 3u : (cin == 0x6u) ? 2u : 1u;
            fm1_viz_app_on_ble_sysex(app, bytes, n);
            continue;
        }
        size_t n = 0;
        if (cin == 0x8u || cin == 0x9u || cin == 0xAu || cin == 0xBu || cin == 0xEu) n = 3u;
        else if (cin == 0xCu || cin == 0xDu) n = 2u;
        else if (cin == 0xFu) n = 1u;
        if (n > 0u) {
            fm1_viz_app_on_ext_midi(app, bytes, n, fm1_ms);
        }
    }
}

#endif /* VIZARD_BLE_FM1_H */
