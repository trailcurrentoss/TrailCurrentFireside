#pragma once

/*
 * peregrine_voice — push-to-talk client for the Peregrine voice terminal.
 *
 * Captures via the ES7210 mic and plays server-returned audio through
 * the ES8311 speaker path, both via the Waveshare BSP.
 *
 * Flow:
 *
 *   1. TALK button PRESSED    -> peregrine_voice_press()
 *        - audio_mic_capture_start()
 *        - state = LISTENING
 *
 *   2. TALK button RELEASED   -> peregrine_voice_release()
 *        - audio_mic_capture_stop() -> captured PCM
 *        - Spawn worker task that:
 *            a. Wraps the PCM in a WAV header
 *            b. HTTPS POSTs it to `<url>/api/voice` — Peregrine's main
 *               listener, the one Overlook's chat uses — verifying the
 *               server against Peregrine's CA
 *            c. Streams the WAV response body straight into
 *               audio_play_stream_write()
 *
 *   3. Reply finishes / errors -> state = IDLE
 *
 * The URL and CA are not entered on the device. Headwaters publishes them
 * retained on local/config/fireside/<hostname>/services — the same two
 * things it uses to reach Peregrine itself — and main/ hands them to
 * peregrine_voice_configure(). There is no bearer token: that belongs to
 * Peregrine's legacy plain-HTTP voice port, which this client no longer uses.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PRG_VOICE_IDLE = 0,
    PRG_VOICE_LISTENING,        /* button held, mic capturing */
    PRG_VOICE_UPLOADING,        /* HTTP POST in flight */
    PRG_VOICE_PLAYING,          /* reply body streaming to speaker */
    PRG_VOICE_ERROR,            /* transient error — clears on next press */
} peregrine_voice_state_t;

/* Register the module. Idempotent — safe to call multiple times. Requires
 * that audio_init() has already run so the speaker + mic BSP paths are
 * available. */
void peregrine_voice_init(void);

/* Fired from the TALK button's PRESSED handler. Starts mic capture. */
void peregrine_voice_press(void);

/* Fired from the TALK button's RELEASED or PRESS_LOST handler. Stops mic
 * capture and queues the upload+playback job on the worker task. Safe to
 * call from the LVGL task — the HTTP work runs on its own task. */
void peregrine_voice_release(void);

/* Current state — polled by UI code that wants to reflect capture /
 * upload progress. Cheap; a single read of a volatile enum. */
peregrine_voice_state_t peregrine_voice_get_state(void);

/* Set Peregrine's base URL (no trailing slash; "/api/voice" is appended)
 * and its CA certificate, PEM. Either may be NULL or "". Safe to call from
 * any task, at any time — each request snapshots both when it starts, so a
 * republish mid-utterance cannot pull the CA out from under it. */
void peregrine_voice_configure(const char *url, const char *ca_pem);

/* True when a request can actually go out: a URL is set, and an https://
 * URL also has its CA. The TALK button is shown only while this holds. */
bool peregrine_voice_is_configured(void);

#ifdef __cplusplus
}
#endif
