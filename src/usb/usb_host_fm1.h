#ifndef FM1_USB_HOST_H
#define FM1_USB_HOST_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../dsp/audio_fft.h"

/*
 * Mode 1: Direct Standalone USB-C Host (FM-1 A -> FM-1 B)
 * Enumerates FM-1 (A)'s UAC1 Audio IN and USB MIDI IN endpoints directly
 * without 5V VBUS power boost (since FM-1 A runs on its own battery).
 * Runs local Q15 fixed-point FFT into viz_frame_t and optional CS4344 DAC pass-through.
 */

typedef struct {
    bool         running;
    bool         dac_passthrough;
    uint8_t      fft_smoothing;
    audio_fft_t *dsp;
    uint32_t     audio_callbacks;
    uint32_t     midi_messages;
    uint8_t      last_note;
    uint8_t      last_velocity;
    uint32_t     midi_clock_ticks;
    uint32_t     last_clock_ms;
    uint8_t      detected_bpm;
} usb_host_fm1_t;

bool usb_host_fm1_start(usb_host_fm1_t *host, audio_fft_t *dsp, bool enable_dac_passthrough);
void usb_host_fm1_stop(usb_host_fm1_t *host);
void usb_host_fm1_set_smoothing(usb_host_fm1_t *host, uint8_t smoothing);

/* Direct feed helpers (invoked by HAL callbacks & unit tests) */
void usb_host_fm1_on_audio(usb_host_fm1_t *host, const int16_t *pcm_stereo, size_t num_frames);
void usb_host_fm1_on_midi(usb_host_fm1_t *host, const uint8_t *midi_bytes, size_t len);

#endif /* FM1_USB_HOST_H */
