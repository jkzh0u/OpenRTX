/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef OPENRTX_DMR_SPEECH_H
#define OPENRTX_DMR_SPEECH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * DMR speech (CONFIG_DMR_VOICE): the AMBE+2 frames of the voice bursts,
 * decoded by mbelib-neo and played on the speaker. One timeslot is played at a
 * time: the first one heard, until it has been quiet for a moment. Without
 * CONFIG_DMR_VOICE these do nothing.
 */

/**
 * Start the playback thread (DMR mode enabled).
 */
void dmrSpeech_start(void);

/**
 * Stop it (DMR mode disabled).
 */
void dmrSpeech_stop(void);

/**
 * A voice burst received.
 *
 * @param slot: timeslot 1 or 2, 0 for a single transmitter.
 * @param bits: the burst, 264 bits, one bit per byte, polarity applied.
 * @param soft: each bit's reliability (struct dmrBurst), for soft-decision
 * decoding; NULL for hard decisions.
 */
void dmrSpeech_burst(uint8_t slot, const uint8_t *bits, const uint8_t *soft);

/**
 * A voice burst received, encrypted with Enhanced Privacy (DmrCrypt.h):
 * decrypted before it is played.
 *
 * @param slot: timeslot 1 or 2, 0 for a single transmitter.
 * @param bits: the burst, 264 bits, one bit per byte, polarity applied.
 * @param soft: each bit's reliability, or NULL (as dmrSpeech_burst()).
 * @param key: the 40-bit key; NULL for a clear burst (as dmrSpeech_burst()).
 * @param mi: the superframe's MI.
 * @param pos: the burst in the superframe, 0 (A) to 5 (F).
 */
void dmrSpeech_burstCrypt(uint8_t slot, const uint8_t *bits,
                          const uint8_t *soft, const uint8_t *key, uint32_t mi,
                          uint8_t pos);

/**
 * Sound the emergency alarm on the speaker: a siren for three seconds, over
 * the speech if any (an emergency call heard).
 */
void dmrSpeech_alert(void);

/**
 * Statistics, for the log.
 *
 * @param frames: AMBE frames queued.
 * @param errors: bit errors corrected in them (mbelib-neo's error count).
 * @param played: frames played.
 * @param busy: bursts of speech dropped, the speaker being taken.
 * @param decodeUs: longest decode of a frame, in microseconds.
 */
void dmrSpeech_stats(uint32_t *frames, uint32_t *errors, uint32_t *played,
                     uint32_t *busy, uint32_t *decodeUs);

#ifdef __cplusplus
}
#endif

#endif /* OPENRTX_DMR_SPEECH_H */
