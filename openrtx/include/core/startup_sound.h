/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef STARTUP_SOUND_H
#define STARTUP_SOUND_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Startup sound: the four rising notes of a MOTOTRBO radio, played in the
 * radio's own speaker at power on.
 */

/** Sample rate of startupSound_render(), Hz */
#define STARTUP_SOUND_RATE 8000

/**
 * @return the length of the startup sound, samples.
 */
size_t startupSound_length(void);

/**
 * Render part of the startup sound as audio samples, STARTUP_SOUND_RATE per
 * second. Parts can be rendered in any order.
 *
 * @param out: destination.
 * @param first: index of the first sample to render.
 * @param max: room in out, samples.
 * @return the number of samples written, 0 past the end.
 */
size_t startupSound_render(int16_t *out, size_t first, size_t max);

/**
 * Play the startup sound in the speaker, blocking until it ends (about 0.8
 * s).
 */
void startupSound_play(void);

#ifdef __cplusplus
}
#endif

#endif /* STARTUP_SOUND_H */
