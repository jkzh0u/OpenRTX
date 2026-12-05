/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef OPENRTX_NXDN_STATUS_H
#define OPENRTX_NXDN_STATUS_H

#include <stdbool.h>
#include <stdint.h>
#include "protocols/NXDN/NxdnLink.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * What the NXDN receive mode hears, for the UI: the signal, the call on,
 * and the recent calls. Written by the rtx thread, read with
 * nxdn_getStatus().
 */

#define NXDN_STATUS_RECENT 8
/** A call is shown this long after it ended, ms */
#define NXDN_STATUS_HANG_MS 3000

struct nxdnStatusCall {
    struct nxdnCall call;
    long long start; /**< Tick the call started */
    long long last;  /**< Tick it was last heard, or ended */
    bool active;
};

struct nxdnStatus {
    bool locked;
    bool ranKnown;
    uint8_t ran;
    struct nxdnStatusCall current;
    struct nxdnStatusCall recent[NXDN_STATUS_RECENT]; /**< Newest first */
    uint8_t nRecent;
    bool recentStopped;   /**< The newest recent call was stopped on the
                             keypad: not shown once more after it */
    uint16_t symbolError; /**< Symbol error, % of the outer level */
    bool inverted;
    uint32_t goodFrames;
    uint32_t badFrames;
    uint32_t tunedHz;
    /* Trunking (NxdnTrunk.h) */
    bool control;      /**< On a trunked control channel */
    uint32_t followHz; /**< Following a call on this traffic channel */
    uint32_t location; /**< The site's location ID, 0 if not heard */
};

/**
 * Copy the current NXDN status.
 */
void nxdn_getStatus(struct nxdnStatus *out);

/**
 * @return the call to show: the one on, else the last one ended within
 * NXDN_STATUS_HANG_MS; NULL if none. Points into status.
 */
const struct nxdnStatusCall *nxdn_shownCall(const struct nxdnStatus *status,
                                            long long now);

/* For the NXDN mode */

/**
 * Clear the status (new frequency, mode change); the recent calls stay.
 */
void nxdnStatus_reset(uint32_t freq);

/**
 * Handle a receiver event.
 *
 * @return false for the speech of a call stopped on the keypad: not played.
 */
bool nxdnStatus_onEvent(const struct nxdnEvent *ev, long long now);

/**
 * Stop the call on (red pressed during it): it is neither shown nor played
 * until it ends, and goes to the recent calls. Called by the UI.
 *
 * @param now: current tick, ms.
 * A call that ended but is still shown is hidden.
 *
 * @return false if no call was on or shown.
 */
bool nxdnStatus_stopCall(long long now);

/**
 * @return how many calls were stopped on the keypad so far (the NXDN mode
 * leaves a followed call when it changes).
 */
uint32_t nxdnStatus_stops(void);

/**
 * Set the trunking figures.
 *
 * @param control: on a trunked control channel.
 * @param tunedHz: the frequency received.
 * @param followHz: the traffic channel of a call followed, else 0.
 * @param location: the site's location ID, 0 if not heard.
 */
void nxdnStatus_setTrunk(bool control, uint32_t tunedHz, uint32_t followHz,
                         uint32_t location);

/**
 * What is shown (the NXDN settings).
 *
 * @param ran: the RAN shown, + 1; 0 for any.
 * @param hideEncrypted: encrypted calls not shown, played or saved.
 * @param follow: trunked calls followed to their traffic channel.
 */
void nxdnStatus_setFilter(uint8_t ran, bool hideEncrypted, bool follow);

/**
 * @return whether a call is shown, by the settings.
 */
bool nxdnStatus_wanted(const struct nxdnCall *c);

/**
 * @return the RAN shown + 1, 0 for any.
 */
uint8_t nxdnStatus_ranFilter(void);

/**
 * @return whether trunked calls are followed.
 */
bool nxdnStatus_follow(void);

/**
 * Update the receiver figures.
 */
void nxdnStatus_setLink(const struct nxdnLink *l);

#ifdef __cplusplus
}
#endif

#endif /* OPENRTX_NXDN_STATUS_H */
