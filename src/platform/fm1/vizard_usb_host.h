/* SPDX-License-Identifier: MPL-2.0
 * VizardFM Bare-Metal USB Host Audio (UAC1 ISO IN) + USB-MIDI 1.0 Driver for M-VAVE FM-1
 *
 * Included by src/platform/fm1/vizard_fm1.c right after felucca-bsp's chip/usb.c
 * (with FELUCCA_USB_HOST=0 so VizardFM owns the USB0 Host SIE cleanly without
 * modifying upstream felucca-bsp files).
 *
 * Capabilities:
 *   - Enumerates another M-VAVE FM-1 (stock V15 or felucca-bsp) or any class-compliant
 *     UAC1 audio / USB-MIDI 1.0 device, directly or through a powered 1..7-port USB hub.
 *   - Host EP4 (FM1_USB_EP4_RADR): Isochronous IN UAC1 PCM audio capture (16/24-bit,
 *     mono/stereo/multi-ch, 44.1 kHz preferred or 48 kHz) -> lock-free stereo PCM rings
 *     for local Q15 FFT AND drift-locked CS4344 headphone pass-through.
 *   - Host EP1 (FM1_USB_EP_RADR(1)): Bulk/Interrupt IN USB-MIDI 1.0 -> MIDI Clock BPM
 *     & Note On beat pulse.
 *
 * Note: JieLi AC79 USB0 PHY does not drive 5V VBUS; connecting two FM-1s requires
 * each FM-1 to be powered (its own battery/USB power) or a powered USB-C hub/Y-cable.
 */
#ifndef VIZARD_USB_HOST_H
#define VIZARD_USB_HOST_H

#include "../../usb/uac_host_desc.h"

enum {
    VUH_S_DEVCTL     = 15,
    VUH_S_TXTYPE     = 24,
    VUH_S_TXINTERVAL = 25,
    VUH_S_RXTYPE     = 26,
    VUH_S_RXINTERVAL = 27
};

#define VUH_FIRST_ADDR       1u
#define VUH_MAX_MIDI_ERRORS  16u
#define VUH_MAX_UAC_ERRORS   250u
#define VUH_ROOT_TRIES       5u
#define VUH_DRP_IDLE_MS      2000u /* Idle Host dwell before probing for a PC USB host */
#define VUH_DRP_PROBE_MS     450u  /* Initial Device probe window for PC bus reset + enum */
#define VUH_DRP_EXTEND_MS    1200u /* Max total probe window if PC started bus reset/setup */

static uint8_t vuh_midi_rx[64 + 4] __attribute__((aligned(4)));
static uint8_t vuh_uac_rx[384 + 64] __attribute__((aligned(4)));
static uint8_t vuh_cfg[512];

static struct {
    uint8_t  want;
    uint8_t  on;
    volatile uint8_t run;
    volatile uint8_t fault;
    uint8_t  seen, next_addr, dev, tried, answered, line_idle;
    uint8_t  hub_addr, hub_mps, hub_ports, hub_poll_port;

    /* Idle-Host -> PC Device Dual-Role Auto-Probe (DRP) */
    uint8_t  drp_probing;
    uint8_t  drp_pc_found;
    uint32_t drp_next_ms;
    uint32_t drp_start_ms;
    uint32_t drp_end_ms;
    uint32_t drp_resets0;
    uint32_t drp_setups0;

    /* Active MIDI endpoint */
    uint8_t  midi_in_ep;
    volatile uint8_t midi_errors;
    volatile uint32_t midi_pkts;

    /* Active UAC1 AudioStreaming IN endpoint */
    uint8_t  uac_in_ep;
    uint8_t  uac_channels;
    uint8_t  uac_subframe;
    uint16_t uac_mps;
    uint32_t uac_rate;
    volatile uint16_t uac_errors;
    volatile uint32_t uac_pkts;
    volatile uint32_t uac_frames;

    uint32_t t_ms, retry_ms, hub_poll_ms;
    char     status_tag[24];
} vuh;

/* Provided by vizard_fm1.c to ingest decoded stereo PCM frames in ISR context */
static void vizard_usb_host_push_pcm(int16_t l, int16_t r);

static void vuh_wait(uint32_t ms) {
    uint32_t t = fm1_ms;
    while ((uint32_t)(fm1_ms - t) < ms) {
        fm1_wdt_feed();
    }
}

static int vuh_csr0(uint32_t want_set, uint32_t want_clr) {
    uint32_t t = fm1_ms;
    for (;;) {
        uint32_t v = sie_rd(S_CSR0);
        if (v & 0x04u) { /* RxStall */
            sie_wr(S_CSR0, 0);
            return -2;
        }
        if (v & 0x10u) { /* Error: no answer */
            sie_wr(S_CSR0, 0);
            return -1;
        }
        if ((v & want_set) == want_set && !(v & want_clr)) {
            return (int)v;
        }
        if ((uint32_t)(fm1_ms - t) > 500u) {
            return -3;
        }
        fm1_wdt_feed();
    }
}

/* Full EP0 control transfer supporting IN, OUT (e.g. UAC1 SET_CUR), and zero-length transfers. */
static int vuh_ctl(uint8_t addr, uint8_t rt, uint8_t rq, uint16_t val, uint16_t idx,
                   uint16_t len, uint8_t *buf, uint8_t mps) {
    uint32_t done = 0u;
    int r;

    sie_wr(S_FADDR, addr);
    sie_wr(S_INDEX, 0);
    ep0buf[0] = rt;
    ep0buf[1] = rq;
    ep0buf[2] = (uint8_t)val;
    ep0buf[3] = (uint8_t)(val >> 8);
    ep0buf[4] = (uint8_t)idx;
    ep0buf[5] = (uint8_t)(idx >> 8);
    ep0buf[6] = (uint8_t)len;
    ep0buf[7] = (uint8_t)(len >> 8);
    fm1_usb_ep0_send(ep0buf, 8u);
    sie_wr(S_CSR0, 0x0Au); /* SetupPkt | TxPktRdy */
    r = vuh_csr0(0u, 0x02u);
    if (r < 0) return r;

    if (len && (rt & 0x80u)) {
        /* IN data stage */
        while (done < len) {
            sie_wr(S_CSR0, 0x20u); /* ReqPkt */
            r = vuh_csr0(0x01u, 0u);
            if (r < 0) return r;
            uint32_t n = sie_rd(S_COUNT0);
            if (n > 64u) n = 64u;
            fm1_usb_rx_sync();
            for (uint32_t i = 0; i < n && done + i < len; i++) {
                buf[done + i] = ep0buf[i];
            }
            sie_wr(S_CSR0, 0u);
            done += n;
            if (n < mps) break;
        }
        if (done > len) done = len;
        sie_wr(S_CSR0, 0x42u); /* StatusPkt | TxPktRdy (ZLP OUT) */
        r = vuh_csr0(0u, 0x02u);
    } else if (len && !(rt & 0x80u)) {
        /* OUT data stage */
        while (done < len) {
            uint32_t chunk = (uint32_t)len - done;
            if (chunk > mps) chunk = mps;
            if (chunk > 64u) chunk = 64u;
            for (uint32_t i = 0; i < chunk; i++) {
                ep0buf[i] = buf[done + i];
            }
            fm1_usb_ep0_send(ep0buf, chunk);
            sie_wr(S_CSR0, 0x02u); /* TxPktRdy */
            r = vuh_csr0(0u, 0x02u);
            if (r < 0) return r;
            done += chunk;
        }
        sie_wr(S_CSR0, 0x60u); /* StatusPkt | ReqPkt (ZLP IN) */
        r = vuh_csr0(0x01u, 0u);
        if (r >= 0) sie_wr(S_CSR0, 0u);
    } else {
        /* No data stage */
        sie_wr(S_CSR0, 0x60u); /* StatusPkt | ReqPkt (ZLP IN) */
        r = vuh_csr0(0x01u, 0u);
        if (r >= 0) sie_wr(S_CSR0, 0u);
    }

    return (r < 0) ? r : (int)done;
}

static int vuh_hub_probe(uint8_t addr, uint8_t mps, uint8_t cfgval, vuh_dev_t *dev);

static int vuh_probe(uint8_t depth, vuh_dev_t *dev) {
    uint8_t d8[8];
    uint8_t addr = vuh.next_addr++;
    int r = vuh_ctl(0u, 0x80u, 6u, 0x0100u, 0u, 8u, d8, 8u);
    if (r < 8) return 0;
    if (!depth) vuh.answered = 1u;

    uint8_t mps = (d8[7] == 16u || d8[7] == 32u || d8[7] == 64u) ? d8[7] : 8u;
    uint8_t cls = d8[4];

    if (vuh_ctl(0u, 0x00u, 5u, addr, 0u, 0u, NULL, mps) < 0) return 0; /* SET_ADDRESS */
    vuh_wait(10u);

    r = vuh_ctl(addr, 0x80u, 6u, 0x0200u, 0u, 9u, vuh_cfg, mps);
    if (r < 9) return 0;
    uint32_t total = (uint32_t)(vuh_cfg[2] | ((uint32_t)vuh_cfg[3] << 8));
    if (total > sizeof(vuh_cfg)) total = sizeof(vuh_cfg);
    if (total > 9u) {
        r = vuh_ctl(addr, 0x80u, 6u, 0x0200u, 0u, (uint16_t)total, vuh_cfg, mps);
        if (r < 9) return 0;
        total = (uint32_t)r;
    }

    if (cls == 9u) {
        return (depth == 0u) ? vuh_hub_probe(addr, mps, vuh_cfg[5], dev) : 0;
    }

    if (!vuh_parse_config(vuh_cfg, total, dev)) return 0;

    if (vuh_ctl(addr, 0x00u, 9u, dev->cfg, 0u, 0u, NULL, mps) < 0) return 0; /* SET_CONFIGURATION */

    if (dev->midi_found && dev->midi_alt) {
        if (vuh_ctl(addr, 0x01u, 11u, dev->midi_alt, dev->midi_iface, 0u, NULL, mps) < 0) {
            dev->midi_found = 0u;
        }
    }

    if (dev->uac_found) {
        /* Activate UAC1 AudioStreaming IN alternate setting */
        if (vuh_ctl(addr, 0x01u, 11u, dev->uac_alt, dev->uac_iface, 0u, NULL, mps) < 0) {
            dev->uac_found = 0u;
        } else if (dev->uac_sr_ctrl || dev->uac_num_rates > 1u) {
            /* UAC1 Endpoint SET_CUR Sampling Frequency Control (3-byte LE24 Hz) */
            uint8_t sr[3] = {
                (uint8_t)(dev->uac_rate & 0xFFu),
                (uint8_t)((dev->uac_rate >> 8) & 0xFFu),
                (uint8_t)((dev->uac_rate >> 16) & 0xFFu)
            };
            (void)vuh_ctl(addr, 0x22u, 0x01u, 0x0100u, (uint16_t)(0x80u | dev->uac_in_ep), 3u, sr, mps);
        }
    }

    if (!dev->uac_found && !dev->midi_found) return 0;
    vuh.dev = addr;
    return 1;
}

static int vuh_hub_port_probe(uint8_t p, uint32_t st, vuh_dev_t *dev) {
    uint8_t b[4], addr = vuh.hub_addr, mps = vuh.hub_mps;
    if (!(st & 0x0001u) || (st & 0x0200u)) return 0; /* absent or low-speed */
    if (vuh_ctl(addr, 0x23u, 3u, 4u, p, 0u, NULL, mps) < 0) return 0; /* PORT_RESET */
    uint32_t t = fm1_ms;
    for (;;) {
        if (vuh_ctl(addr, 0xA3u, 0u, 0u, p, 4u, b, mps) >= 4 && (b[2] & 0x10u)) break;
        if ((uint32_t)(fm1_ms - t) > 500u) return 0;
        vuh_wait(10u);
    }
    (void)vuh_ctl(addr, 0x23u, 1u, 20u, p, 0u, NULL, mps); /* CLEAR C_PORT_RESET */
    if (vuh_ctl(addr, 0xA3u, 0u, 0u, p, 4u, b, mps) < 4 || !(b[0] & 0x02u)) return 0;
    vuh_wait(20u);
    vuh.next_addr = (uint8_t)(VUH_FIRST_ADDR + p);
    return vuh_probe(1u, dev);
}

static int vuh_hub_status(uint8_t p, uint8_t *b) {
    if (vuh_ctl(vuh.hub_addr, 0xA3u, 0u, 0u, p, 4u, b, vuh.hub_mps) < 4 ||
        ((b[2] & 1u) && vuh_ctl(vuh.hub_addr, 0x23u, 1u, 16u, p, 0u, NULL, vuh.hub_mps) < 0)) {
        vuh.hub_addr = 0u;
        return 0;
    }
    return 1;
}

static int vuh_hub_probe(uint8_t addr, uint8_t mps, uint8_t cfgval, vuh_dev_t *dev) {
    uint8_t b[16];
    if (vuh_ctl(addr, 0x00u, 9u, cfgval, 0u, 0u, NULL, mps) < 0) return 0;
    if (vuh_ctl(addr, 0xA0u, 6u, 0x2900u, 0u, 9u, b, mps) < 7) return 0;
    uint8_t ports = (b[2] > 7u) ? 7u : b[2];
    uint32_t good = (uint32_t)b[5] * 2u;
    for (uint8_t p = 1u; p <= ports; p++) {
        (void)vuh_ctl(addr, 0x23u, 3u, 8u, p, 0u, NULL, mps); /* PORT_POWER */
    }
    vuh_wait(((good < 100u) ? 100u : good) + 100u);
    vuh.hub_addr      = addr;
    vuh.hub_mps       = mps;
    vuh.hub_ports     = ports;
    vuh.hub_poll_port = 1u;
    vuh.hub_poll_ms   = fm1_ms;
    for (uint8_t p = 1u; p <= ports; p++) {
        if (!vuh_hub_status(p, b)) return 0;
        if (vuh_hub_port_probe(p, (uint32_t)(b[0] | ((uint32_t)b[1] << 8)), dev)) return 1;
    }
    return 0;
}

static void vuh_start_ep(const vuh_dev_t *dev) {
    uint32_t ep_mask = 0u;
    sie_wr(S_FADDR, vuh.dev);

    vuh.midi_in_ep   = dev->midi_found ? dev->midi_in_ep : 0u;
    vuh.uac_in_ep    = dev->uac_found ? dev->uac_in_ep : 0u;
    vuh.uac_channels = dev->uac_channels ? dev->uac_channels : 2u;
    vuh.uac_subframe = (dev->uac_subframe == 3u) ? 3u : 2u;
    vuh.uac_mps      = dev->uac_mps;
    vuh.uac_rate     = dev->uac_rate ? dev->uac_rate : 44100u;
    vuh.midi_errors  = 0u;
    vuh.uac_errors   = 0u;
    vuh.midi_pkts    = 0u;
    vuh.uac_pkts     = 0u;
    vuh.uac_frames   = 0u;
    vuh.line_idle    = 0u;

    /* Host EP1: USB-MIDI 1.0 Bulk/Interrupt IN */
    if (vuh.midi_in_ep) {
        sie_wr(S_INDEX, 1u);
        fm1_usb_ep_rxbuf(1u, vuh_midi_rx);
        sie_wr(S_RXMAXP, 0xFFu);
        sie_wr(S_RXCSR1, 0x90u); /* ClrDataTog | FlushFIFO */
        sie_wr(S_RXCSR2, 0u);
        sie_wr(VUH_S_RXTYPE, (uint32_t)((dev->midi_in_type << 4) | vuh.midi_in_ep));
        sie_wr(VUH_S_RXINTERVAL, (dev->midi_in_type == 3u) ? dev->midi_in_interval : 0u);
        sie_wr(S_RXCSR1, 0x20u); /* ReqPkt */
        ep_mask |= (1u << 1);
    }

    /* Host EP4: UAC1 AudioStreaming Isochronous IN (large FIFO + dedicated EP4 DMA slot) */
    if (vuh.uac_in_ep) {
        sie_wr(S_INDEX, 4u);
        fm1_usb_ep4_rxbuf(vuh_uac_rx);
        sie_wr(S_RXMAXP, 0xFFu);
        sie_wr(S_RXCSR1, 0x90u); /* ClrDataTog | FlushFIFO */
        sie_wr(S_RXCSR2, 0u);
        sie_wr(VUH_S_RXTYPE, (uint32_t)((1u << 4) | vuh.uac_in_ep)); /* 1 = Isochronous */
        sie_wr(VUH_S_RXINTERVAL, dev->uac_interval ? dev->uac_interval : 1u);
        sie_wr(S_RXCSR1, 0x20u); /* ReqPkt */
        ep_mask |= (1u << 4);
    }

    fm1_usb_ep_enable(ep_mask);
    vuh.fault = 0u;
    RING_PUBLISH();
    vuh.run = 1u;
}

static void vuh_session_end(void) {
    vuh.run        = 0u;
    vuh.midi_in_ep = 0u;
    vuh.uac_in_ep  = 0u;
    RING_PUBLISH();
}

static void vuh_host_up(void) {
    usb.timeouts = 0u;
    sie_index = 0xFFu;
    fm1_usb_reset();
    vuh_wait(25u);
    fm1_usb_host_attach(ep0buf);
    vuh_wait(25u);
    sie_wr(S_INTRUSBE, 0u);
    sie_wr(S_INTRTX1E, 0u);
    sie_wr(S_INTRTX2E, 0u);
    sie_wr(S_INTRRX1E, 0u);
    sie_wr(S_INTRRX2E, 0u);
    fm1_usb_ep_enable(0x1Fu);
    sie_wr(S_FADDR, 0u);
    sie_wr(VUH_S_DEVCTL, 0x03u); /* session + host request */
    vuh.seen      = 0u;
    vuh.line_idle = 0u;
    vuh.hub_addr  = 0u;
}

static void vuh_connect(void) {
    vuh_dev_t dev;
    int ok = 0;
    if (sie_rd(VUH_S_DEVCTL) & 0x20u) { /* Low-speed device unsupported */
        vuh.tried = 1u;
        return;
    }
    for (uint32_t t = 0u; t < VUH_ROOT_TRIES; t++) {
        sie_wr(S_POWER, 0x08u); /* USB bus reset */
        vuh_wait(50u);
        sie_wr(S_POWER, 0u);
        vuh_wait(100u << t);
        vuh.next_addr = VUH_FIRST_ADDR;
        vuh.answered  = 0u;
        if ((ok = vuh_probe(0u, &dev)) || vuh.answered) break;
    }
    if (ok) {
        vuh_start_ep(&dev);
        vuh.tried = 0u;
    } else {
        vuh.tried = 1u;
    }
}

static void vizard_usb_host_switch(uint32_t on) {
    if (!usb.detached) vuh.want = (on != 0u) ? 1u : 0u;
}

static uint32_t vizard_usb_host_active(void)      { return vuh.on; }
static uint32_t vizard_usb_host_connected(void)   { return vuh.run; }
static uint32_t vizard_usb_host_drp_probing(void) { return vuh.drp_probing; }

static uint32_t vizard_usb_host_take_pc_detected(void) {
    if (!vuh.drp_pc_found) return 0u;
    vuh.drp_pc_found = 0u;
    return 1u;
}

static void vizard_usb_host_detach(void) {
    if (vuh.on) vuh_session_end();
    vuh.want         = 0u;
    vuh.on           = 0u;
    vuh.drp_probing  = 0u;
    vuh.drp_pc_found = 0u;
    RING_PUBLISH();
}

static void vuh_drp_restore_host(void) {
    usb.up        = 0u;
    usb.config    = 0u;
    usb.suspended = 0u;
    RING_PUBLISH();
    fm1_usb_off();
    vuh.drp_probing = 0u;
    vuh.on          = 1u;
    RING_PUBLISH();
    vuh_host_up();
    uint32_t now_after = fm1_ms;
    vuh.t_ms        = now_after - 20u;
    vuh.retry_ms    = now_after;
    vuh.drp_next_ms = now_after + VUH_DRP_IDLE_MS;
}

static void vizard_usb_host_task(uint32_t now) {
    if (usb.detached) return;

    /* Active Idle-Host -> PC Device Dual-Role Auto-Probe window */
    if (vuh.drp_probing) {
        if (!vuh.want) {
            /* App/user explicitly requested USB Device mode during probe: stay in Device! */
            vuh.drp_probing  = 0u;
            vuh.drp_pc_found = 0u;
            vuh.on           = 0u;
            RING_PUBLISH();
            return;
        }
        if (usb.config != 0u) {
            /* PC host enumerated VizardFM! Keep the live USB Device session intact
             * and signal fm1_viz_app to switch USB ROLE -> DEVICE cleanly. */
            vuh.drp_probing  = 0u;
            vuh.want         = 0u;
            vuh.on           = 0u;
            vuh.drp_pc_found = 1u;
            RING_PUBLISH();
            return;
        }
        if (usb.resets != vuh.drp_resets0 || usb.setups != vuh.drp_setups0) {
            /* PC started bus reset or EP0 SETUP — extend window so SET_CONFIGURATION finishes */
            uint32_t max_end  = vuh.drp_start_ms + VUH_DRP_EXTEND_MS;
            uint32_t want_end = now + 500u;
            if ((int32_t)(want_end - max_end) > 0) want_end = max_end;
            if ((int32_t)(want_end - vuh.drp_end_ms) > 0) vuh.drp_end_ms = want_end;
        }
        if (!usb.up || (int32_t)(now - vuh.drp_end_ms) >= 0) {
            /* No PC host answered — return cleanly to USB Host mode */
            vuh_drp_restore_host();
        }
        return;
    }

    if (vuh.want != vuh.on) {
        usb.up = 0u;
        RING_PUBLISH();
        usb.config    = 0u;
        usb.suspended = 0u;
        vuh_session_end();
        vuh.fault        = 0u;
        vuh.tried        = 0u;
        vuh.drp_pc_found = 0u;
        if (vuh.want) {
#if FELUCCA_UAC
            uac_stream(0u);
#endif
#if FELUCCA_UAC_OUT
            uo_stream(0u);
#endif
#if FELUCCA_OTA
            so_r = so_w;
            sx_collect = sx_busy = 0u;
            sx_taken = sx_made;
#endif
            usb.sx_on = 0u;
            fm1_usb_off();
            vuh.on = 1u;
            RING_PUBLISH();
            vuh_host_up();
            uint32_t now_after = fm1_ms;
            vuh.retry_ms    = now_after;
            vuh.drp_next_ms = now_after + VUH_DRP_IDLE_MS;
        } else {
            vuh.on = 0u;
            RING_PUBLISH();
            fm1_usb_off();
            usb_retry_ms = now - 1000u; /* usb_retry re-attaches Device mode immediately */
        }
        return;
    }

    if (!vuh.on) return;

    if (vuh.fault) {
        vuh_session_end();
        vuh.fault = 0u;
        vuh_host_up();
        uint32_t now_after = fm1_ms;
        vuh.retry_ms    = now_after + 500u;
        vuh.drp_next_ms = now_after + VUH_DRP_IDLE_MS;
        return;
    }

    if (vuh.run) return;
    if ((int32_t)(now - vuh.t_ms) < 20 || (int32_t)(now - vuh.retry_ms) < 0) return;
    vuh.t_ms = now;

    if (!fm1_usb_line()) {
        vuh.seen = 0u;
        if (vuh.line_idle < 5u) vuh.line_idle++;
        if (vuh.line_idle >= 5u) {
            vuh.tried    = 0u;
            vuh.hub_addr = 0u;
            if ((int32_t)(now - vuh.drp_next_ms) >= 0) {
                /* Idle Host bus (both D+/D- low: unplugged OR plugged into a PC's 15 kOhm pull-downs).
                 * Briefly present USB Device D+ pull-up so a PC host can enumerate us automatically. */
                usb.up        = 0u;
                usb.config    = 0u;
                usb.suspended = 0u;
                RING_PUBLISH();
                vuh_session_end();
                vuh.on = 0u;
                RING_PUBLISH();
                fm1_usb_off();
                vuh.drp_resets0 = usb.resets;
                vuh.drp_setups0 = usb.setups;
                vuh.drp_probing = 1u;
                RING_PUBLISH();
                usb_start();
                uint32_t now_after = fm1_ms;
                vuh.drp_start_ms = now_after;
                vuh.drp_end_ms   = now_after + VUH_DRP_PROBE_MS;
                if (!usb.up) {
                    vuh_drp_restore_host();
                }
            }
        }
        return;
    }
    vuh.line_idle   = 0u;
    vuh.drp_next_ms = now + VUH_DRP_IDLE_MS;

    if (vuh.tried) {
        if (vuh.hub_addr && vuh.hub_ports && (uint32_t)(now - vuh.hub_poll_ms) >= 100u) {
            uint8_t b[4], p = vuh.hub_poll_port;
            vuh_dev_t dev;
            vuh.hub_poll_ms   = now;
            vuh.hub_poll_port = (p == vuh.hub_ports) ? 1u : (uint8_t)(p + 1u);
            if (vuh_hub_status(p, b) && (b[2] & 1u) && (b[0] & 1u) && !(b[1] & 2u)) {
                vuh_wait(100u);
                if (vuh_hub_status(p, b) && vuh_hub_port_probe(p, (uint32_t)(b[0] | ((uint32_t)b[1] << 8)), &dev)) {
                    vuh_start_ep(&dev);
                    vuh.tried = 0u;
                }
            }
        }
        return;
    }

    if (vuh.seen < 5u) {
        vuh.seen++;
        return;
    }
    vuh.seen = 0u;
    vuh_connect();
}

/* ---- TIMER5 2 kHz ISR Polling ---- */
static void vuh_fail(void) {
    vuh.run   = 0u;
    vuh.fault = 1u;
}

/* Service Host EP4 Isochronous IN (callable both from normal 2 kHz tick and nested in ALNK0 ISR) */
static void vuh_uac_poll(void) {
    if (!vuh.on || !vuh.run || !vuh.uac_in_ep) return;
    sie_wr(S_INDEX, 4u);
    uint32_t csr = sie_rd(S_RXCSR1);
    if (csr & 0x40u) { /* RxStall */
        vuh_fail();
        return;
    }
    if (csr & 0x01u) { /* RxPktRdy: 1 ms isochronous PCM packet ready */
        uint32_t n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
        if (n > 384u) n = 384u;
        fm1_usb_rx_sync();

        uint32_t ch   = vuh.uac_channels;
        uint32_t sub  = vuh.uac_subframe;
        uint32_t step = ch * sub;
        if (step >= 2u && n >= step) {
            uint32_t nframes = n / step;
            const uint8_t *p = vuh_uac_rx;
            for (uint32_t f = 0u; f < nframes; f++, p += step) {
                int16_t l, r;
                if (sub == 3u) {
                    /* 24-bit signed LE -> top 16 bits */
                    l = (int16_t)((uint16_t)p[1] | ((uint16_t)p[2] << 8));
                    r = (ch >= 2u) ? (int16_t)((uint16_t)p[4] | ((uint16_t)p[5] << 8)) : l;
                } else {
                    /* 16-bit signed LE */
                    l = (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
                    r = (ch >= 2u) ? (int16_t)((uint16_t)p[2] | ((uint16_t)p[3] << 8)) : l;
                }
                vizard_usb_host_push_pcm(l, r);
            }
            RING_PUBLISH();
            vuh.uac_frames += nframes;
        }
        vuh.uac_pkts++;
        vuh.uac_errors = 0u;
        sie_wr(S_RXCSR1, 0x10u); /* FlushFIFO / clear RxPktRdy */
        sie_wr(S_RXCSR1, 0x20u); /* ReqPkt for next 1 ms SOF frame */
        return;
    }
    if (csr & 0x0Cu) { /* Error (bit 2) or ISO DataError/CRC (bit 3) */
        if ((csr & 0x04u) && ++vuh.uac_errors >= VUH_MAX_UAC_ERRORS) {
            vuh_fail();
            return;
        }
        sie_wr(S_RXCSR1, 0x20u);
        return;
    }
    if (!(csr & 0x20u)) {
        sie_wr(S_RXCSR1, 0x20u);
    }
}

static void vuh_poll(void) {
    if (!vuh.run) return;
    if (!fm1_usb_line()) {
        if (++vuh.line_idle >= 16u) vuh_fail();
        return;
    }
    vuh.line_idle = 0u;

    /* 1. Service UAC1 Isochronous IN audio on Host EP4 */
    if (vuh.uac_in_ep) {
        vuh_uac_poll();
        if (!vuh.run) return;
    }

    /* 2. Service USB-MIDI 1.0 IN on Host EP1 */
    if (!vuh.midi_in_ep) return;
    sie_wr(S_INDEX, 1u);
    uint32_t csr = sie_rd(S_RXCSR1);
    if (csr & 0x40u) { /* RxStall */
        vuh_fail();
        return;
    }
    if (csr & 0x0Cu) {
        if (++vuh.midi_errors >= VUH_MAX_MIDI_ERRORS) {
            vuh_fail();
            return;
        }
        sie_wr(S_RXCSR1, 0x20u);
        return;
    }
    if (csr & 0x01u) {
        uint32_t n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
        if (n > 64u) n = 64u;
        fm1_usb_rx_sync();
        for (uint32_t i = 0u; i + 3u < n; i += 4u) {
            uint32_t p = vuh_midi_ok((uint32_t)vuh_midi_rx[i] |
                                     ((uint32_t)vuh_midi_rx[i + 1u] << 8) |
                                     ((uint32_t)vuh_midi_rx[i + 2u] << 16) |
                                     ((uint32_t)vuh_midi_rx[i + 3u] << 24));
            if (p) {
                vizard_bsp_midi_rx_pkt(p);
            }
        }
        vuh.midi_pkts++;
        vuh.midi_errors = 0u;
        sie_wr(S_RXCSR1, 0x10u);
        sie_wr(S_RXCSR1, 0x20u);
        return;
    }
    if (!(csr & 0x20u)) {
        sie_wr(S_RXCSR1, 0x20u);
    }
}

static void vizard_usb_host_get_diag(char *buf, size_t cap) {
    if (!buf || cap == 0u) return;
    if (!vuh.on && !vuh.drp_probing) {
        snprintf(buf, cap, "USB HOST: OFF");
    } else if (!vuh.run) {
        snprintf(buf, cap, "USB HOST: %s\nPLUG FM-1 A OR PC",
                 vuh.tried ? "NO AUDIO/MIDI" :
                 ((!vuh.drp_probing && fm1_usb_line()) ? "ENUMERATING..." : "WAITING DEV"));
    } else {
        unsigned khz = (unsigned)(vuh.uac_rate / 1000u);
        snprintf(buf, cap, "UAC:%s%uK%uCH MIDI:%s\nAPKT:%lu MPKT:%lu",
                 vuh.uac_in_ep ? "" : "NO ",
                 vuh.uac_in_ep ? khz : 0u,
                 vuh.uac_in_ep ? (unsigned)vuh.uac_channels : 0u,
                 vuh.midi_in_ep ? "OK" : "NO",
                 (unsigned long)vuh.uac_pkts,
                 (unsigned long)vuh.midi_pkts);
    }
}

#endif /* VIZARD_USB_HOST_H */
