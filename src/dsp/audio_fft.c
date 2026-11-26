#include "audio_fft.h"
#include "../viz/gfx.h"
#include <stdlib.h>
#include <string.h>

/* Integer square root for 32-bit unsigned values */
static uint16_t isqrt32(uint32_t x) {
    uint32_t op = x;
    uint32_t res = 0;
    uint32_t one = 1u << 30;
    while (one > op) one >>= 2;
    while (one != 0) {
        if (op >= res + one) {
            op -= res + one;
            res = (res >> 1) + one;
        } else {
            res >>= 1;
        }
        one >>= 2;
    }
    return (uint16_t)res;
}

static uint8_t bit_reverse8(uint8_t x) {
    x = (uint8_t)(((x & 0xF0u) >> 4) | ((x & 0x0Fu) << 4));
    x = (uint8_t)(((x & 0xCCu) >> 2) | ((x & 0x33u) << 2));
    x = (uint8_t)(((x & 0xAAu) >> 1) | ((x & 0x55u) << 1));
    return x;
}

/* 16 musical logarithmic bin boundaries across bins 1..91 (~187 Hz..17 kHz @ 48 kHz / 256-pt FFT) */
static const uint8_t k_band_edges[17] = {
    1, 2, 3, 4, 5, 7, 9, 12, 16, 21, 28, 36, 45, 55, 66, 78, 92
};

void audio_fft_init(audio_fft_t *dsp) {
    if (!dsp) return;
    memset(dsp, 0, sizeof(*dsp));
}

static void record_delay_slot(audio_fft_t *dsp, const uint8_t bands[16], uint8_t rms, uint8_t beat) {
    audio_metrics_t *slot = &dsp->delay_ring[dsp->delay_wr];
    memcpy(slot->bands, bands, 16);
    slot->rms = rms;
    slot->beat_pulse = beat;
    dsp->delay_wr = (uint8_t)((dsp->delay_wr + 1u) % SYNC_DELAY_SLOTS);
}

static void run_fft_256(audio_fft_t *dsp, uint8_t fft_smoothing) {
    int16_t re[VIZ_FFT_SIZE];
    int16_t im[VIZ_FFT_SIZE];

    /* 1. Compute RMS & apply Hann window + bit-reversal reorder */
    uint64_t sum_sq = 0;
    for (uint16_t i = 0; i < VIZ_FFT_SIZE; i++) {
        int32_t s = dsp->sample_buf[i];
        sum_sq += (uint64_t)(s * s);
        /* Hann window: 0.5 * (1 - cos(2*pi*i/256)) in Q12 (0..4096) */
        int32_t win = (4096 - gfx_cos10((uint16_t)(i << 2))) >> 1;
        int16_t w_s = (int16_t)((s * win) >> 12);
        uint8_t r = bit_reverse8((uint8_t)i);
        re[r] = w_s;
        im[r] = 0;
    }

    uint32_t rms_raw = isqrt32((uint32_t)(sum_sq / VIZ_FFT_SIZE));
    uint32_t rms_scaled = (rms_raw * 255u) / 14000u;
    if (rms_scaled > 255u) rms_scaled = 255u;

    /* 2. In-place radix-2 Cooley-Tukey Q15/Q12 fixed-point FFT */
    for (uint16_t size = 2; size <= VIZ_FFT_SIZE; size <<= 1) {
        uint16_t half = size >> 1;
        uint16_t step_angle = (uint16_t)(1024u / size);
        for (uint16_t start = 0; start < VIZ_FFT_SIZE; start += size) {
            uint16_t ang = 0;
            for (uint16_t k = 0; k < half; k++) {
                int32_t wr = gfx_cos10(ang);
                int32_t wi = -gfx_sin10(ang);
                ang = (uint16_t)(ang + step_angle);

                uint16_t i0 = (uint16_t)(start + k);
                uint16_t i1 = (uint16_t)(i0 + half);

                int32_t tr = (wr * re[i1] - wi * im[i1]) >> 12;
                int32_t ti = (wr * im[i1] + wi * re[i1]) >> 12;

                /* Scale by 1/2 each stage to prevent Q15 overflow */
                re[i1] = (int16_t)((re[i0] - tr) >> 1);
                im[i1] = (int16_t)((im[i0] - ti) >> 1);
                re[i0] = (int16_t)((re[i0] + tr) >> 1);
                im[i0] = (int16_t)((im[i0] + ti) >> 1);
            }
        }
    }

    /* 3. Aggregate 16 log-spaced bands + spectral-flux onset detector */
    uint16_t low_flux = 0;
    uint16_t inv_smooth = (uint16_t)(256u - (fft_smoothing > 245u ? 245u : fft_smoothing));

    for (uint8_t b = 0; b < VIZ_NUM_BANDS; b++) {
        uint8_t lo = k_band_edges[b];
        uint8_t hi = k_band_edges[b + 1];
        /* Parseval RMS band energy: sqrt(sum(re^2 + im^2)) keeps pink-spectrum music balanced across all 16 bands */
        uint32_t sum_sq_band = 0;
        for (uint8_t k = lo; k < hi; k++) {
            int32_t rr = re[k];
            int32_t ii = im[k];
            uint32_t p2 = (uint32_t)(rr * rr + ii * ii);
            if (sum_sq_band <= 0xFFFFFFFFu - p2) sum_sq_band += p2;
            else sum_sq_band = 0xFFFFFFFFu;
        }
        uint32_t band_rms = isqrt32(sum_sq_band);
        /* Normalize Q15 band RMS into 0..255 with gentle perceptual treble tilt */
        uint32_t tilt = 255u + (uint32_t)b * 18u;
        uint32_t energy = (band_rms * tilt) / 1400u;
        if (energy > 255u) energy = 255u;

        if (b < 5 && energy > dsp->smooth_bands[b]) {
            low_flux = (uint16_t)(low_flux + (uint16_t)(energy - dsp->smooth_bands[b]));
        }

        uint32_t sm = ((uint32_t)dsp->smooth_bands[b] * (256u - inv_smooth) + energy * inv_smooth) >> 8;
        dsp->smooth_bands[b] = (uint8_t)(sm > 255u ? 255u : sm);
    }

    uint32_t sm_rms = ((uint32_t)dsp->smooth_rms * (256u - inv_smooth) + rms_scaled * inv_smooth) >> 8;
    dsp->smooth_rms = (uint8_t)(sm_rms > 255u ? 255u : sm_rms);

    /* Onset / beat transient detection */
    if (low_flux > 45u && low_flux > (uint16_t)((dsp->prev_low_flux * 4u) / 3u)) {
        uint32_t bp = (uint32_t)low_flux * 2u;
        dsp->beat_pulse = (uint8_t)(bp > 255u ? 255u : bp);
    } else {
        dsp->beat_pulse = (uint8_t)((dsp->beat_pulse * 210u) >> 8);
    }
    dsp->prev_low_flux = (uint16_t)(((uint32_t)dsp->prev_low_flux * 3u + low_flux) >> 2);
    dsp->frames_analyzed++;

    record_delay_slot(dsp, dsp->smooth_bands, dsp->smooth_rms, dsp->beat_pulse);
}

bool audio_fft_process_pcm(audio_fft_t *dsp,
                           const int16_t *pcm_stereo,
                           size_t num_frames,
                           uint8_t fft_smoothing) {
    if (!dsp || !pcm_stereo || num_frames == 0) return false;
    bool completed = false;
    for (size_t i = 0; i < num_frames; i++) {
        /* Downmix stereo -> mono */
        int32_t l = pcm_stereo[i * 2u];
        int32_t r = pcm_stereo[i * 2u + 1u];
        dsp->sample_buf[dsp->sample_pos++] = (int16_t)((l + r) >> 1);
        if (dsp->sample_pos >= VIZ_FFT_SIZE) {
            run_fft_256(dsp, fft_smoothing);
            dsp->sample_pos = 0;
            completed = true;
        }
    }
    return completed;
}

void audio_fft_push_external(audio_fft_t *dsp,
                             const uint8_t bands[16],
                             uint8_t rms,
                             uint8_t beat_pulse) {
    if (!dsp || !bands) return;
    memcpy(dsp->smooth_bands, bands, 16);
    dsp->smooth_rms = rms;
    dsp->beat_pulse = beat_pulse;
    record_delay_slot(dsp, bands, rms, beat_pulse);
}

void audio_fft_fill_frame(const audio_fft_t *dsp,
                          viz_frame_t *frame,
                          uint8_t sync_delay_ms) {
    if (!dsp || !frame) return;
    uint8_t delay_frames = (uint8_t)(sync_delay_ms / VIZ_FRAME_PERIOD_MS);
    if (delay_frames >= SYNC_DELAY_SLOTS) delay_frames = SYNC_DELAY_SLOTS - 1u;

    /* Latest written slot is (delay_wr - 1); step back by delay_frames */
    uint8_t idx = (uint8_t)((dsp->delay_wr + SYNC_DELAY_SLOTS - 1u - delay_frames) % SYNC_DELAY_SLOTS);
    const audio_metrics_t *m = &dsp->delay_ring[idx];
    memcpy(frame->bands, m->bands, 16);
    frame->rms = m->rms;
    frame->beat_pulse = m->beat_pulse;
}
