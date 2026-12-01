/*
 * SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
 * 
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef SETTINGS_H
#define SETTINGS_H

#include "hwconfig.h"
#include <stdbool.h>

typedef enum
{
    TIMER_OFF =  0,
    TIMER_5S  =  1,
    TIMER_10S =  2,
    TIMER_15S =  3,
    TIMER_20S =  4,
    TIMER_25S =  5,
    TIMER_30S =  6,
    TIMER_1M  =  7,
    TIMER_2M  =  8,
    TIMER_3M  =  9,
    TIMER_4M  = 10,
    TIMER_5M  = 11,
    TIMER_15M = 12,
    TIMER_30M = 13,
    TIMER_45M = 14,
    TIMER_1H  = 15
}
display_timer_t;

/* Dimmed display: this % of the brightness, unless set (settings.dimLevel) */
#define DIM_LEVEL_DEFAULT 20
#define DIM_LEVEL_MIN 5
#define DIM_LEVEL_MAX 95

typedef struct
{
    uint8_t brightness;           // Display brightness
    uint8_t contrast;             // Display contrast
    uint8_t sqlLevel;             // Squelch level
    uint8_t voxLevel;             // Vox level: FM VOX, 0 off (core/vox.h)
    int8_t  utc_timezone;         // Timezone, in units of half hours
    bool    gps_enabled;          // GPS active
    char    callsign[10];         // Plaintext callsign
    uint8_t display_timer   : 4,  // Standby timer
            m17_can         : 4;  // M17 CAN
    uint8_t vpLevel         : 3,  // Voice prompt level
            vpPhoneticSpell : 1,  // Phonetic spell enabled
            macroMenuLatch  : 1,  // Automatic latch of macro menu
            tetraAfcOff     : 1,  // TETRA frequency correction off
            _reserved       : 2;
    bool    m17_can_rx;           // Check M17 CAN on RX
    char    m17_dest[10];         // M17 destination
    bool    showBatteryIcon;      // Battery display true: icon, false: percentage
    bool    gpsSetTime;           // Use GPS to ajust RTC time
    char    M17_meta_text[53];    // M17 Meta Text to send
    int16_t tetraAfcOffset;       // TETRA frequency correction learned, Hz
#ifdef CONFIG_TETRA
    /*
     * Zero means the default for each: settings stored by a firmware without
     * these fields read back as zeros. After tetraAfcOffset, so that the
     * settings stored by sp5wwp's C62 firmware, which ends there, read the
     * same.
     */
    uint8_t tetraFollowOff   : 1,  // Do not follow calls to other carriers
            tetraRoamOff     : 1,  // Do not move between cells by itself
            tetraAlarmOff    : 1,  // No beep at the start of an alarm call
            tetraFilterReset : 1,  // Start each time with the filter TG All
            tetraJoinOff     : 1,  // Do not join calls late on other carriers
            tetraSaveCalls   : 2,  // Calls saved: 0 none, 1 all, 2 marked,
                                   // 3 in the filter (TetraCallRec.h)
            tetraLastCallOff : 1;  // Line 1 empty, not the last call
    uint8_t tetraFilter;          // Talkgroup filter last picked
#endif
#ifdef CONFIG_ROGER_BEEP
    uint8_t rogerBeep;            // FM roger beep style, 0 off (roger_beep.h)
    uint8_t talkPermit;           // FM talk permit tone style, 0 off
#endif
#ifdef CONFIG_SCAN
    uint8_t scanResume;           // FM scan resume, 0 carrier (ui_default.h)
#endif
#ifdef CONFIG_VOX
    uint8_t voxDelay;             // FM VOX hang time, index (core/vox.h)
#endif
#ifdef CONFIG_BCAST_FM
    uint16_t bcastFreq;           // Broadcast FM station, 100 kHz units
    uint16_t bcastPreset[9];      // Saved stations, 100 kHz units, 0 empty
#endif
#ifdef CONFIG_DTMF
    uint8_t txHash1750;           // # while transmitting: 0 DTMF #, 1 1750 Hz
#endif
#ifdef CONFIG_SETTINGS_NR_GAP
    /* Were the AI noise reduction levels (removed): kept, unused, so that
     * the settings stored after them stay in place */
    uint8_t _nrReserved[2];
#endif
#ifdef CONFIG_DMR_RX
    /* Zero means show all, as for the TETRA fields */
    uint8_t dmrSlotFilter    : 2,  // DMR timeslot shown: 0 both, 1 or 2
            _dmrReserved     : 6;
    uint8_t dmrColourCode;        // DMR colour code shown: 0 any, else CC + 1
#endif
    uint8_t dimTimer;             // Dim the display after, display_timer_t;
                                  // zero (off) in settings stored before it
#ifdef CONFIG_DMR_TX
    /* DMR transmission. Zero means the default, as for the TETRA fields */
    uint8_t  dmrTxCc;             // Colour code sent + 1, 0 for CC1
    uint32_t dmrTxTg;             // Talkgroup called, 0 the built-in one
    uint32_t dmrTxId;             // This radio's ID, 0 the built-in one
    uint8_t  dmrTalkPermit;       // Talk permit tone style, 0 off
    uint8_t  dmrRogerBeep;        // Roger beep style, 0 off
    uint8_t  dmrVoxLevel;         // VOX level, 0 off (core/vox.h)
    uint8_t  dmrVoxDelay;         // VOX hang time, index (core/vox.h)
#endif
    uint8_t dimLevel;             // Dimmed brightness, % of the brightness;
                                  // 0 for the default (DIM_LEVEL_DEFAULT)
}
__attribute__((packed)) settings_t;


static const settings_t default_settings =
{
    100,                          // Brightness
#ifdef CONFIG_SCREEN_CONTRAST
    CONFIG_DEFAULT_CONTRAST,      // Contrast
#else
    255,                          // Contrast
#endif
    4,                            // Squelch level, 4 = S3
    0,                            // Vox level
    0,                            // UTC Timezone
    false,                        // GPS enabled
    "N0CALL",                     // Default callsign
    TIMER_30S,                    // 30 seconds
    0,                            // M17 CAN
    0,                            // Voice prompts off
    0,                            // Phonetic spell off
    1,                            // Automatic latch of macro menu enabled
    0,                            // TETRA frequency correction on
    0,                            // not used
    false,                        // Check M17 CAN on RX
    "",                           // Empty M17 destination
    false,                        // Display battery icon
    false,                        // Update RTC with GPS
    "OpenRTX",                    // Default M17 meta text
    0,                            // No TETRA frequency correction learned
#ifdef CONFIG_TETRA
    0,                            // Follow calls
    0,                            // Cell tracking
    0,                            // Alarm beep
    0,                            // Keep the talkgroup filter
    0,                            // Join calls late
    0,                            // Do not save calls
    0,                            // not used
    0,                            // Talkgroup filter: All
#endif
#ifdef CONFIG_ROGER_BEEP
    0,                            // No roger beep
    0,                            // No talk permit tone
#endif
#ifdef CONFIG_SCAN
    0,                            // Scan resumes when the signal has gone
#endif
#ifdef CONFIG_VOX
    1,                            // VOX hang time 1 s
#endif
#ifdef CONFIG_BCAST_FM
    1000,                         // 100.0 MHz
    { 0 },                        // No stations saved
#endif
#ifdef CONFIG_DTMF
    0,                            // # sends DTMF # while transmitting
#endif
#ifdef CONFIG_SETTINGS_NR_GAP
    { 0 },                        // not used
#endif
#ifdef CONFIG_DMR_RX
    0,                            // Both timeslots
    0,                            // not used
    0,                            // Any colour code
#endif
    TIMER_OFF,                    // Display never dimmed
#ifdef CONFIG_DMR_TX
    0,                            // DMR colour code 1
    0,                            // DMR built-in talkgroup
    0,                            // DMR built-in ID
    0,                            // DMR no talk permit tone
    0,                            // DMR no roger beep
    0,                            // DMR VOX off
    1,                            // DMR VOX hang time 1 s
#endif
    0,                            // Dimmed to the default level
};

#endif /* SETTINGS_H */
