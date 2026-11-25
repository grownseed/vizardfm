#include "usb_host_fm1.h"
#include "../hal/hal.h"
#include <string.h>

static void hal_audio_rx_trampoline(const int16_t *pcm_stereo, size_t num_frames, void *ctx) {
    usb_host_fm1_on_audio((usb_host_fm1_t *)ctx, pcm_stereo, num_frames);
}

static void hal_midi_rx_trampoline(const uint8_t *midi_bytes, size_t len, void *ctx) {
    usb_host_fm1_on_midi((usb_host_fm1_t *)ctx, midi_bytes, len);
}

bool usb_host_fm1_start(usb_host_fm1_t *host, audio_fft_t *dsp, bool enable_dac_passthrough) {
    if (!host || !dsp) return false;
    memset(host, 0, sizeof(*host));
    host->dsp = dsp;
    host->fft_smoothing = 128;
    host->detected_bpm = 120;
    host->dac_passthrough = enable_dac_passthrough;

    /* Enforce SRAM constraint: Wi-Fi must be powered off before starting USB Host */
    hal_wifi_power_off();
    hal_usb_device_stop();

    if (!hal_usb_host_start(hal_audio_rx_trampoline, hal_midi_rx_trampoline, host)) {
        return false;
    }
    if (enable_dac_passthrough) {
        hal_audio_dac_init(VIZ_AUDIO_SAMPLE_RATE);
    }
    host->running = true;
    return true;
}

void usb_host_fm1_stop(usb_host_fm1_t *host) {
    if (!host || !host->running) return;
    hal_usb_host_stop();
    if (host->dac_passthrough) {
        hal_audio_dac_deinit();
    }
    host->running = false;
}

void usb_host_fm1_set_smoothing(usb_host_fm1_t *host, uint8_t smoothing) {
    if (host) host->fft_smoothing = smoothing;
}

void usb_host_fm1_on_audio(usb_host_fm1_t *host, const int16_t *pcm_stereo, size_t num_frames) {
    if (!host || !host->running || !pcm_stereo || num_frames == 0) return;
    host->audio_callbacks++;

    /* Optional audio pass-through to FM-1 B's CS4344 DAC / headphone out */
    if (host->dac_passthrough) {
        hal_audio_dac_write(pcm_stereo, num_frames);
    }

    if (host->dsp) {
        audio_fft_process_pcm(host->dsp, pcm_stereo, num_frames, host->fft_smoothing);
    }
}

void usb_host_fm1_on_midi(usb_host_fm1_t *host, const uint8_t *midi_bytes, size_t len) {
    if (!host || !host->running || !midi_bytes || len == 0) return;
    host->midi_messages++;

    for (size_t i = 0; i < len; i++) {
        uint8_t b = midi_bytes[i];
        /* MIDI Clock (24 PPQN) -> track FM-1 (A) tempo */
        if (b == 0xF8u) {
            host->midi_clock_ticks++;
            if ((host->midi_clock_ticks % 24u) == 0u) {
                uint32_t now = hal_millis();
                if (host->last_clock_ms > 0 && now > host->last_clock_ms) {
                    uint32_t qn_ms = now - host->last_clock_ms;
                    if (qn_ms >= 250u && qn_ms <= 1500u) {
                        host->detected_bpm = (uint8_t)(60000u / qn_ms);
                    }
                }
                host->last_clock_ms = now;
            }
            continue;
        }
        /* Note On from FM-1 (A) -> trigger transient beat_pulse boost */
        if ((b & 0xF0u) == 0x90u && (i + 2u) < len) {
            uint8_t note = midi_bytes[i + 1u] & 0x7Fu;
            uint8_t vel  = midi_bytes[i + 2u] & 0x7Fu;
            if (vel > 0) {
                host->last_note = note;
                host->last_velocity = vel;
                if (host->dsp && (uint8_t)(vel * 2u) > host->dsp->beat_pulse) {
                    host->dsp->beat_pulse = (uint8_t)(vel * 2u);
                }
            }
            i += 2u;
        }
    }
}
