/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "protocols/DMR/DmrSpeech.h"

#ifdef CONFIG_DMR_VOICE

#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <mbelib-neo/mbelib.h>
#include "core/audio_path.h"
#include "core/audio_stream.h"
#include "core/replay.h"
#include "interfaces/delays.h"
#include "interfaces/platform.h"
#include "protocols/DMR/DmrCrypt.h"
#include "protocols/DMR/DmrVoice.h"
#ifdef __ZEPHYR__
#include <zephyr/kernel.h>
#endif

/* lib/mbelib-neo/README.OpenRTX: its large cache, in memory not cleared at
 * boot, marked empty */
void mbe_openrtxReset(void);

#define FRAME_SAMPLES 160  /* 20 ms at 8 kHz */
#define QUEUE_FRAMES 24    /* 480 ms: four voice bursts */
#define PREBUFFER_FRAMES 6 /* 120 ms: a burst comes every 60 ms */
#define SILENCE_FRAMES 50  /* One second */
/*
 * mbelib-neo keeps up to about 25 kB on the stack (gcc -fstack-usage,
 * Cortex-M33: synthesis 8.7 kB under the mute or tone path's 7.9 kB, and
 * more); 6 kB overflowed on the first frame. In PSRAM, not from the heap
 */
#define THREAD_STACK (48 * 1024)
#define FOLLOW_HOLD_MS 1000 /* Keep to a timeslot this long after it */
/*
 * mbelib-neo's float output is int16 / 7, at the levels of DVSI's decoders:
 * scaled by 7 to int16, then a gentle gain brings quiet talkers up
 */
#define NEO_SCALE 7.0f
#define GAIN_START 1.0f
#define GAIN_MAX 4.0f
#define GAIN_PEAK 24000.0f /* Gain set to bring the peaks to this */
#define GAIN_PEAKS 25      /* Over the peaks of the last 25 frames */

/* Large state in PSRAM where the platform has it: the RAM heap is small */
#ifdef CONFIG_DMR_SECTION
#define LARGE __attribute__((section(CONFIG_DMR_SECTION)))
#else
#define LARGE
#endif

/* Queue from the rtx thread to the playback thread */
static pthread_mutex_t queueMutex = PTHREAD_MUTEX_INITIALIZER;
/* A frame, and how to decrypt it (Enhanced Privacy) if it is encrypted */
struct frame {
    dmrAmbeFrame f;
    bool enc;
    uint8_t idx; /* In the superframe, 0 to 17 */
    uint32_t mi;
};
static struct frame queue[QUEUE_FRAMES] LARGE;
static uint8_t key[DMR_CRYPT_KEY_BYTES]; /* Of the encrypted frames queued */
static unsigned queueHead;
static unsigned queueCount;

static uint8_t followSlot; /* rtx thread only, 0xff none */
static long long followLast;

/* Playback thread only */
static mbe_parms curMp LARGE, prevMp LARGE, prevMpEnhanced LARGE;
static float aout[FRAME_SAMPLES] LARGE;
static float peaks[GAIN_PEAKS];
static unsigned peakPos;
static float gain;
static stream_sample_t pcm[2 * FRAME_SAMPLES];

static volatile uint32_t statFrames;
static volatile uint32_t statErrors;
static volatile uint32_t statPlayed;
static volatile uint32_t statBusy;
static volatile uint32_t statDecodeUs;

#ifdef __ZEPHYR__
static uint8_t threadStack[THREAD_STACK] LARGE __attribute__((aligned(8)));
#endif
static pthread_t thread;
static pthread_attr_t attr;
static volatile bool running;
static volatile bool stopRequest;

static unsigned queued(void)
{
    pthread_mutex_lock(&queueMutex);
    unsigned n = queueCount;
    pthread_mutex_unlock(&queueMutex);
    return n;
}

static bool pop(struct frame *f)
{
    bool ok = false;
    pthread_mutex_lock(&queueMutex);
    if (queueCount > 0) {
        *f = queue[queueHead];
        queueHead = (queueHead + 1) % QUEUE_FRAMES;
        queueCount--;
        ok = true;
    }
    pthread_mutex_unlock(&queueMutex);
    return ok;
}

static void flush(void)
{
    pthread_mutex_lock(&queueMutex);
    queueHead = queueCount = 0;
    pthread_mutex_unlock(&queueMutex);
}

/**
 * The gain for a frame, as DSD: down at once to keep the loudest of the
 * last half second at GAIN_PEAK, up by 5% a frame at most, to GAIN_MAX.
 */
static float frameGain(const float *in)
{
    float max = 0;
    for (unsigned i = 0; i < FRAME_SAMPLES; i++) {
        float a = fabsf(in[i]);
        if (a > max)
            max = a;
    }
    peaks[peakPos] = max;
    peakPos = (peakPos + 1) % GAIN_PEAKS;
    for (unsigned i = 0; i < GAIN_PEAKS; i++)
        if (peaks[i] > max)
            max = peaks[i];

    float want = (max > 0) ? GAIN_PEAK / max : GAIN_MAX;
    if (want > GAIN_MAX)
        want = GAIN_MAX;
    if (want < gain)
        gain = want;
    else if (want > 1.05f * gain)
        gain *= 1.05f;
    else
        gain = want;
    return gain;
}

/** Decode one frame into 160 samples */
static void decode(struct frame *fr, stream_sample_t *out)
{
    mbe_process_result result;
    char ambeD[49];

#ifdef __ZEPHYR__
    uint32_t start = k_cycle_get_32();
#endif
    int errs;
    if (fr->enc) {
        /* The FEC first, then the 49 bits decrypted, then the speech */
        memset(&result, 0, sizeof(result));
        mbe_decodeAmbe3600x2450Frame(fr->f, ambeD, &result);
        dmrCrypt_frame(key, fr->mi, fr->idx, ambeD);
        errs = mbe_processAmbe2450Dataf(aout, &result, ambeD, &curMp, &prevMp,
                                        &prevMpEnhanced);
    } else {
        errs = mbe_processAmbe3600x2450Framef(aout, &result, fr->f, ambeD,
                                              &curMp, &prevMp, &prevMpEnhanced);
    }
#ifdef __ZEPHYR__
    uint32_t us = k_cyc_to_us_floor32(k_cycle_get_32() - start);
    if (us > statDecodeUs)
        statDecodeUs = us;
#endif
    if (errs > 0)
        statErrors += (uint32_t)errs;

    for (unsigned i = 0; i < FRAME_SAMPLES; i++)
        aout[i] *= NEO_SCALE;
    float g = frameGain(aout);
    for (unsigned i = 0; i < FRAME_SAMPLES; i++) {
        float v = aout[i] * g;
        out[i] = (v > 32767.0f)  ? 32767 :
                 (v < -32768.0f) ? -32768 :
                                   (stream_sample_t)v;
    }
}

/**
 * Play queued speech until a second of silence, then release the speaker.
 */
static void playBurst(void)
{
    pathId path = audioPath_request(SOURCE_MCU, SINK_SPK, PRIO_RX);
    if (audioPath_getStatus(path) != PATH_OPEN) {
        /* The speaker is taken (a replay playing): the speech is let go */
        statBusy++;
        audioPath_release(path);
        flush();
        sleepFor(0, 100);
        return;
    }

    memset(pcm, 0, sizeof(pcm));
    streamId stream = audioStream_start(path, pcm, 2 * FRAME_SAMPLES, 8000,
                                        STREAM_OUTPUT | BUF_CIRC_DOUBLE);
    if (stream < 0) {
        audioPath_release(path);
        sleepFor(0, 100);
        return;
    }

    mbe_initMbeParms(&curMp, &prevMp, &prevMpEnhanced);
    memset(peaks, 0, sizeof(peaks));
    gain = GAIN_START;
    outputStream_sync(stream, false);
    platform_ledOn(GREEN);

    unsigned silence = 0;
    while (!stopRequest && silence < SILENCE_FRAMES
           && audioPath_getStatus(path) == PATH_OPEN) {
        stream_sample_t *out = outputStream_getIdleBuffer(stream);
        if (out == NULL)
            break;

        struct frame f;
        if (pop(&f)) {
            decode(&f, out);
#ifdef CONFIG_REPLAY
            replay_record(out, FRAME_SAMPLES);
#endif
            statPlayed++;
            silence = 0;
        } else {
            memset(out, 0, FRAME_SAMPLES * sizeof(*out));
            silence++;
        }
        outputStream_sync(stream, true);
    }

    audioStream_stop(stream);
    audioPath_release(path);
    platform_ledOff(GREEN);
}

static void *playback(void *arg)
{
    (void)arg;
    while (!stopRequest) {
        if (queued() >= PREBUFFER_FRAMES)
            playBurst();
        else
            sleepFor(0, 10);
    }
    return NULL;
}

void dmrSpeech_start(void)
{
    if (running)
        return;

    flush();
    followSlot = 0xff;
    stopRequest = false;
    mbe_openrtxReset();

    pthread_attr_init(&attr);
#ifdef __ZEPHYR__
    pthread_attr_setstack(&attr, threadStack, THREAD_STACK);
#else
    pthread_attr_setstacksize(&attr, THREAD_STACK);
#endif
    running = pthread_create(&thread, &attr, playback, NULL) == 0;
}

void dmrSpeech_stop(void)
{
    if (!running)
        return;

    stopRequest = true;
    pthread_join(thread, NULL);
    running = false;
}

void dmrSpeech_burst(uint8_t slot, const uint8_t *bits)
{
    dmrSpeech_burstCrypt(slot, bits, NULL, 0, 0);
}

void dmrSpeech_burstCrypt(uint8_t slot, const uint8_t *bits,
                          const uint8_t *cryptKey, uint32_t mi, uint8_t pos)
{
    if (!running)
        return;

    /*
     * One decoder plays one stream: keep to the timeslot first heard until
     * it has been quiet a moment, or two calls would be interleaved
     */
    long long now = getTick();
    if (followSlot != 0xff && slot != followSlot
        && now - followLast < FOLLOW_HOLD_MS)
        return;
    if (slot != followSlot)
        flush();
    followSlot = slot;
    followLast = now;

    dmrAmbeFrame frames[DMR_VOICE_FRAMES];
    dmrVoice_frames(bits, frames);

    pthread_mutex_lock(&queueMutex);
    if (cryptKey != NULL)
        memcpy(key, cryptKey, sizeof(key));
    for (int i = 0; i < DMR_VOICE_FRAMES; i++) {
        /* On overflow drop the oldest frame */
        if (queueCount == QUEUE_FRAMES) {
            queueHead = (queueHead + 1) % QUEUE_FRAMES;
            queueCount--;
        }
        struct frame *q = &queue[(queueHead + queueCount) % QUEUE_FRAMES];
        memcpy(q->f, frames[i], sizeof(dmrAmbeFrame));
        q->enc = (cryptKey != NULL);
        q->idx = (uint8_t)(pos * DMR_VOICE_FRAMES + i);
        q->mi = mi;
        queueCount++;
        statFrames++;
    }
    pthread_mutex_unlock(&queueMutex);
}

void dmrSpeech_stats(uint32_t *frames, uint32_t *errors, uint32_t *played,
                     uint32_t *busy, uint32_t *decodeUs)
{
    *frames = statFrames;
    *errors = statErrors;
    *played = statPlayed;
    *busy = statBusy;
    *decodeUs = statDecodeUs;
}

#else  /* CONFIG_DMR_VOICE */

void dmrSpeech_start(void)
{
}

void dmrSpeech_stop(void)
{
}

void dmrSpeech_burst(uint8_t slot, const uint8_t *bits)
{
    (void)slot;
    (void)bits;
}

void dmrSpeech_burstCrypt(uint8_t slot, const uint8_t *bits,
                          const uint8_t *cryptKey, uint32_t mi, uint8_t pos)
{
    (void)slot;
    (void)bits;
    (void)cryptKey;
    (void)mi;
    (void)pos;
}

void dmrSpeech_stats(uint32_t *frames, uint32_t *errors, uint32_t *played,
                     uint32_t *busy, uint32_t *decodeUs)
{
    *frames = *errors = *played = *busy = *decodeUs = 0;
}

#endif /* CONFIG_DMR_VOICE */
