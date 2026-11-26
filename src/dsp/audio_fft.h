#ifndef FM1_AUDIO_FFT_H
#define FM1_AUDIO_FFT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../core/viz_frame.h"

/*
 * Q15 Fixed-Point 256-Point FFT, Envelope Follower, Onset Detector,
 * and 0-250ms Audio-to-Visual Sync Delay Buffer (specs.md Sections 4 & 5).
 */

#define SYNC_DELAY_SLOTS 16u  /* 16 frames @ 60Hz ~= 266 ms max sync delay */
#define BPM_FLUX_LEN     256u /* 256 slots @ 62.5Hz (16ms/slot) = 4.096s window */

typedef struct {
    uint8_t bands[16];
    uint8_t rms;
    uint8_t beat_pulse;
} audio_metrics_t;

typedef struct {
    int16_t         sample_buf[VIZ_FFT_SIZE];
    uint16_t        sample_pos;
    uint8_t         smooth_bands[VIZ_NUM_BANDS];
    uint8_t         smooth_rms;
    uint8_t         beat_pulse;
    uint16_t        prev_low_flux;
    uint32_t        frames_analyzed;

    /* Pure-integer onset autocorrelation Auto-BPM tracker (70..175 BPM) */
    uint8_t         bpm_flux[BPM_FLUX_LEN];
    uint16_t        bpm_wr;
    uint16_t        bpm_samples;
    uint16_t        bpm_flux_acc;
    uint8_t         bpm_sub;
    uint8_t         bpm_eval_cd;
    uint8_t         bpm_hist[3];
    uint8_t         bpm_hist_idx;
    uint8_t         detected_bpm;
    bool            bpm_locked;

    /* Audio-to-visual sync delay ring buffer */
    audio_metrics_t delay_ring[SYNC_DELAY_SLOTS];
    uint8_t         delay_wr;
} audio_fft_t;

void audio_fft_init(audio_fft_t *dsp);

/* Feed interleaved 16-bit stereo PCM frames (returns true when a new 256-sample FFT completes) */
bool audio_fft_process_pcm(audio_fft_t *dsp,
                           const int16_t *pcm_stereo,
                           size_t num_frames,
                           uint8_t fft_smoothing);

/* Populate viz_frame_t audio fields with optional 0..250ms sync delay */
void audio_fft_fill_frame(const audio_fft_t *dsp,
                          viz_frame_t *frame,
                          uint8_t sync_delay_ms);

/* Push externally received telemetry metrics through the same sync delay buffer */
void audio_fft_push_external(audio_fft_t *dsp,
                             const uint8_t bands[16],
                             uint8_t rms,
                             uint8_t beat_pulse);

#endif /* FM1_AUDIO_FFT_H */
