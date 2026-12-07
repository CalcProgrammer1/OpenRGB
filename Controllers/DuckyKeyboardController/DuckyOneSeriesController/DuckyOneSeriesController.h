/*---------------------------------------------------------*\
| DuckyOneSeriesController.h                                |
|                                                           |
|   Low-level HID driver for the Ducky One Series RGB       |
|   keyboard (DKON1708ST, VID:PID 04D9:0245).               |
|                                                           |
|   Protocol: 64-byte reports, command byte at offset 0.    |
|   0x41 session-mode handshake, 0x51/0x52 effect config,   |
|   0xC0 live frame painting, 0x50 profile/persist family.  |
|                                                           |
|   stef.dev@free.fr                            13 Oct 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <utility>
#include <vector>
#include <hidapi.h>
#include "RGBController.h"

/*---------------------------------------------------------*\
| Ducky vendor ID, also used by the Ducky One 2 controller  |
| in Controllers/DuckyKeyboardController                    |
\*---------------------------------------------------------*/
#define DUCKY_VID                       0x04D9

/*---------------------------------------------------------*\
| Keyboard product IDs                                      |
\*---------------------------------------------------------*/
#define DUCKY_ONE_SERIES_RGB_PID        0x0245

/*---------------------------------------------------------*\
| Report size                                               |
\*---------------------------------------------------------*/
#define DUCKY_ONE_SERIES_REPORT_SIZE    64

/*---------------------------------------------------------*\
| Report IDs                                                |
\*---------------------------------------------------------*/
#define DUCKY_RPT_DEVICE_QUERY          0x12
#define DUCKY_RPT_EFFECT_QUERY          0x40
#define DUCKY_RPT_MODE_SELECT           0x41
#define DUCKY_RPT_EVENT_SUB             0x42
#define DUCKY_RPT_PROFILE_FAMILY        0x50
#define DUCKY_RPT_COLOR_DATA            0x51
#define DUCKY_RPT_COLOR_WRITE           0x52
#define DUCKY_RPT_LIVE_PAINT            0xC0

/*---------------------------------------------------------*\
| Session mode bytes (report 0x41 payload)                  |
\*---------------------------------------------------------*/
#define DUCKY_MODE_LEAVE_ALL            0x00
#define DUCKY_MODE_CONFIG_SESSION       0x01
#define DUCKY_MODE_PAINT                0x02

/*---------------------------------------------------------*\
| Effect codes                                              |
\*---------------------------------------------------------*/
#define DUCKY_EFFECT_STATIC             0x00
#define DUCKY_EFFECT_FULL_RANDOM        0x01
#define DUCKY_EFFECT_BREATHING          0x02
#define DUCKY_EFFECT_COLOR_CYCLE        0x03
#define DUCKY_EFFECT_REACTIVE           0x04
#define DUCKY_EFFECT_COLOR_WAVE         0x05
#define DUCKY_EFFECT_AURORA             0x06
#define DUCKY_EFFECT_RIPPLE             0x07
#define DUCKY_EFFECT_RAIN               0x08
#define DUCKY_EFFECT_SNAKE              0x09
#define DUCKY_EFFECT_CUSTOM_PER_KEY     0xB0
#define DUCKY_EFFECT_OFF                0xFE

/*---------------------------------------------------------*\
| Live paint (0xC0) limits                                  |
\*---------------------------------------------------------*/
#define DUCKY_PAINT_MAX_KEYS_PER_REPORT  15

/*---------------------------------------------------------*\
| Per-key color buffer: 128 FWIndex slots x 3 bytes RGB     |
\*---------------------------------------------------------*/
#define DUCKY_ONE_SERIES_COLOR_BUF_SIZE 384

/*---------------------------------------------------------*\
| Wired LED count: FWIndex slots 0-119                      |
\*---------------------------------------------------------*/
#define DUCKY_ONE_SERIES_LED_COUNT  120

class DuckyOneSeriesController
{
public:
    DuckyOneSeriesController(hid_device* dev_handle, const char* path, const unsigned short pid, std::string dev_name);
    ~DuckyOneSeriesController();

    std::string     GetLocationString();
    std::string     GetNameString();
    std::string     GetSerialString();
    unsigned short  GetUSBPID();

    /*-----------------------------------------------------*\
    | 0x12 0x20 returns the version string, UTF-16LE        |
    | starting at byte 8 of the response                    |
    \*-----------------------------------------------------*/
    std::string     GetFirmwareVersion();

    /*-----------------------------------------------------*\
    | Effects (live 5-step protocol)                        |
    |                                                       |
    | fg/bg are RGB triples. For Color Cycle (0x03) fg      |
    | carries the brightness encoding instead:              |
    | fg = { 0xFF, brightness G level, 0x00 }.              |
    \*-----------------------------------------------------*/
    void            SetEffect
                        (
                        unsigned char   effect_code,
                        unsigned char   speed,
                        unsigned char   flag,
                        unsigned char   param,
                        RGBColor        fg,
                        RGBColor        bg
                        );
    void            SetModeEffect(const mode& active_mode);

    /*-----------------------------------------------------*\
    | SetOff stops the animation with the 0xFE marker,      |
    | SetStatic stops it and fills the whole frame with the |
    | given color through the paint path                    |
    \*-----------------------------------------------------*/
    void            SetOff();
    void            SetStatic(RGBColor color);

    /*-----------------------------------------------------*\
    | Live paint (0xC0) - Direct mode. EnterPaintMode stops |
    | the animation, selects paint mode and commits with    |
    | auto-refresh enabled, so every following paint op     |
    | updates the matrix immediately                        |
    \*-----------------------------------------------------*/
    void            EnterPaintMode();
    void            PaintFill(RGBColor color);
    void            PaintKeys(const std::vector<std::pair<unsigned char, RGBColor>>& colors);
    void            PaintColors(const std::vector<RGBColor>& colors, const bool* fwindex_wired);

    /*-----------------------------------------------------*\
    | Persistent per-key mode (0xB0 multi-layer upload)     |
    \*-----------------------------------------------------*/
    void            SendPerKeyColors(const std::vector<RGBColor>& colors, const bool* fwindex_wired);
    void            SendPerKeyFill(RGBColor color, const bool* fwindex_wired);

    /*-----------------------------------------------------*\
    | Profiles (report 0x50 family)                         |
    \*-----------------------------------------------------*/
    void            SaveActiveProfile();

    /*-----------------------------------------------------*\
    | Init sequence                                         |
    \*-----------------------------------------------------*/
    void            RunInitSequence();

private:
    hid_device*             dev;
    std::string             location;
    std::string             name;
    unsigned short          usb_pid;
    bool                    paint_mode;

    void            SendReport(const unsigned char* buf);
    bool            ReadResponse(unsigned char* buf, int timeout_ms);
    bool            SendCommand(unsigned char* buf);
    void            SleepMs(int ms);
    void            LeaveAllModes();
    void            EnterConfigSession();
    void            EnsureConfigSession();
    void            SendCommit(unsigned char slot);
    void            SendMultiLayer(unsigned char layer, const unsigned char* data48);
    void            SendPerKeyColors(const unsigned char* color_buf_384);
    void            SendActivate(unsigned char marker, unsigned char effect_code);
    void            SendEffectEntry(unsigned char effect_code, unsigned char speed,
                                    unsigned char flag, unsigned char param,
                                    RGBColor fg, RGBColor bg);
    void            StopAnimation();
};
