/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <math.h>
#include <string.h>
#include "hwconfig.h"
#include "core/startup_sound.h"

/*
 * Measured from a recording of a MOTOTRBO radio powering on: four notes,
 * C4, G4, E4 and C5, each a few harmonics of its root at these levels (of
 * full scale), getting louder note by note, and stopping short.
 */
#define MAX_PARTS 4

static const struct note {
    uint16_t ms;
    uint8_t parts;
    struct {
        uint16_t hz;
        float level;
    } part[MAX_PARTS];
} notes[] = {
    { 200, 1, { { 261, 0.0163f } } },
    { 200, 2, { { 392, 0.0368f }, { 784, 0.1063f } } },
    { 200, 3, { { 330, 0.0223f }, { 660, 0.2237f }, { 990, 0.1869f } } },
    { 160,
      4,
      { { 524, 0.1228f },
        { 1048, 0.2218f },
        { 1572, 0.2695f },
        { 2096, 0.3414f } } },
};

#define NNOTES (sizeof(notes) / sizeof(notes[0]))
/* Full scale of the recording, a little below the DAC's for headroom */
#define FULL_SCALE 26000.0f
#define FADE (STARTUP_SOUND_RATE / 333) /* 3 ms at the start and the end */
#define PI_F 3.14159265f

static size_t noteLength(unsigned n)
{
    return (size_t)notes[n].ms * STARTUP_SOUND_RATE / 1000;
}

size_t startupSound_length(void)
{
    size_t total = 0;
    for (unsigned n = 0; n < NNOTES; n++)
        total += noteLength(n);
    return total;
}

size_t startupSound_render(int16_t *out, size_t first, size_t max)
{
    size_t total = startupSound_length();
    size_t count = 0;

    for (size_t i = first; i < total && count < max; i++, count++) {
        unsigned n = 0;
        size_t start = 0;
        while (i >= start + noteLength(n)) {
            start += noteLength(n);
            n++;
        }

        /* One time base for all the notes: no phase jump inside a note */
        float t = (float)i / STARTUP_SOUND_RATE;
        float v = 0;
        for (unsigned p = 0; p < notes[n].parts; p++) {
            float cycles = t * notes[n].part[p].hz;
            cycles -= floorf(cycles);
            v += notes[n].part[p].level * sinf(2.0f * PI_F * cycles);
        }
        v *= FULL_SCALE;
        if (i < FADE)
            v = v * (float)i / FADE;
        if (total - i <= FADE)
            v = v * (float)(total - 1 - i) / FADE;
        out[count] = (int16_t)lrintf(v);
    }

    return count;
}

#ifdef CONFIG_STARTUP_SOUND
#include "core/audio_path.h"
#include "core/audio_stream.h"

void startupSound_play(void)
{
    static stream_sample_t buf[2 * 240]; /* Two halves of 30 ms */
    const size_t half = sizeof(buf) / sizeof(buf[0]) / 2;
    size_t total = startupSound_length();

    pathId path = audioPath_request(SOURCE_MCU, SINK_SPK, PRIO_PROMPT);
    if (audioPath_getStatus(path) != PATH_OPEN) {
        audioPath_release(path);
        return;
    }

    memset(buf, 0, sizeof(buf));
    streamId stream = audioStream_start(path, buf, 2 * half, STARTUP_SOUND_RATE,
                                        STREAM_OUTPUT | BUF_CIRC_DOUBLE);
    if (stream < 0) {
        audioPath_release(path);
        return;
    }

    outputStream_sync(stream, false);
    /* The sound, then two halves of silence so that all of it plays */
    for (size_t pos = 0; pos < total + 2 * half; pos += half) {
        stream_sample_t *out = outputStream_getIdleBuffer(stream);
        if (out == NULL)
            break;
        size_t n = startupSound_render(out, pos, half);
        memset(out + n, 0, (half - n) * sizeof(out[0]));
        outputStream_sync(stream, true);
    }

    audioStream_stop(stream);
    audioPath_release(path);
}
#endif
