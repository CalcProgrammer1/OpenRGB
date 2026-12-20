/*---------------------------------------------------------*\
| MarsbackM1Controller.h                                    |
|                                                           |
|   Driver for Marsback M1 keyboard                         |
|                                                           |
|   Kasper24                                    08 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <hidapi.h>
#include "RGBController.h"

#define MARSBACK_M1_PACKET_SIZE                     20

/*---------------------------------------------------------*\
| Backlight (MB) effect modes                               |
\*---------------------------------------------------------*/
enum
{
    MARSBACK_M1_BACKLIGHT_MODE_NORMAL               = 0x02,
    MARSBACK_M1_BACKLIGHT_MODE_BREATHING            = 0x03,
    MARSBACK_M1_BACKLIGHT_MODE_GRADIENT             = 0x04,
    MARSBACK_M1_BACKLIGHT_MODE_STREAM               = 0x05,
    MARSBACK_M1_BACKLIGHT_MODE_STAR                 = 0x06,
    MARSBACK_M1_BACKLIGHT_MODE_ROLL                 = 0x07,
    MARSBACK_M1_BACKLIGHT_MODE_RIPPLE               = 0x08,
    MARSBACK_M1_BACKLIGHT_MODE_WIND                 = 0x09,
};

/*---------------------------------------------------------*\
| Underglow (MC) effect modes                               |
\*---------------------------------------------------------*/
enum
{
    MARSBACK_M1_UNDERGLOW_MODE_BREATHING            = 0x03,
    MARSBACK_M1_UNDERGLOW_MODE_GRADIENT             = 0x04,
    MARSBACK_M1_UNDERGLOW_MODE_STREAM               = 0x05,
    MARSBACK_M1_UNDERGLOW_MODE_STAR                 = 0x06,
    MARSBACK_M1_UNDERGLOW_MODE_STATIC               = 0x07,
    MARSBACK_M1_UNDERGLOW_MODE_BLINK                = 0x08,
};

/*---------------------------------------------------------*\
| Lighting layer flags in the device settings packet        |
\*---------------------------------------------------------*/
enum
{
    MARSBACK_M1_LAYER_BACKLIGHT                     = 0x01,
    MARSBACK_M1_LAYER_CUSTOM                        = 0x02,
    MARSBACK_M1_LAYER_UNDERGLOW                     = 0x08,
};

#define MARSBACK_M1_BRIGHTNESS_MIN                  0x00
#define MARSBACK_M1_BRIGHTNESS_MAX                  0xFF
#define MARSBACK_M1_BRIGHTNESS_UNCHANGED            -1

/*---------------------------------------------------------*\
| Backlight effect speeds, smaller is faster                |
\*---------------------------------------------------------*/
#define MARSBACK_M1_BACKLIGHT_SPEED_BREATHING_SLOWEST       14000
#define MARSBACK_M1_BACKLIGHT_SPEED_BREATHING_FASTEST       6000
#define MARSBACK_M1_BACKLIGHT_SPEED_GRADIENT_SLOWEST        50000
#define MARSBACK_M1_BACKLIGHT_SPEED_GRADIENT_FASTEST        10000
#define MARSBACK_M1_BACKLIGHT_SPEED_STREAM_SLOWEST          12000
#define MARSBACK_M1_BACKLIGHT_SPEED_STREAM_FASTEST          4000
#define MARSBACK_M1_BACKLIGHT_SPEED_STAR_SLOWEST            5000
#define MARSBACK_M1_BACKLIGHT_SPEED_STAR_FASTEST            3000
#define MARSBACK_M1_BACKLIGHT_SPEED_ROLL_SLOWEST            12000
#define MARSBACK_M1_BACKLIGHT_SPEED_ROLL_FASTEST            4000
#define MARSBACK_M1_BACKLIGHT_SPEED_RIPPLE_SLOWEST          6000
#define MARSBACK_M1_BACKLIGHT_SPEED_RIPPLE_FASTEST          3000
#define MARSBACK_M1_BACKLIGHT_SPEED_WIND_SLOWEST            8000
#define MARSBACK_M1_BACKLIGHT_SPEED_WIND_FASTEST            4500

/*---------------------------------------------------------*\
| Underglow effect speeds, smaller is faster                |
\*---------------------------------------------------------*/
#define MARSBACK_M1_UNDERGLOW_SPEED_BREATHING_SLOWEST       160
#define MARSBACK_M1_UNDERGLOW_SPEED_BREATHING_FASTEST       40
#define MARSBACK_M1_UNDERGLOW_SPEED_GRADIENT_SLOWEST        500
#define MARSBACK_M1_UNDERGLOW_SPEED_GRADIENT_FASTEST        100
#define MARSBACK_M1_UNDERGLOW_SPEED_STREAM_SLOWEST          130
#define MARSBACK_M1_UNDERGLOW_SPEED_STREAM_FASTEST          30
#define MARSBACK_M1_UNDERGLOW_SPEED_STAR_SLOWEST            60
#define MARSBACK_M1_UNDERGLOW_SPEED_STAR_FASTEST            20
#define MARSBACK_M1_UNDERGLOW_SPEED_BLINK_SLOWEST           10
#define MARSBACK_M1_UNDERGLOW_SPEED_BLINK_FASTEST           3

class MarsbackM1Controller
{
public:
    MarsbackM1Controller(hid_device* dev_handle, const hid_device_info& info, std::string dev_name);
    ~MarsbackM1Controller();

    std::string GetDeviceLocation();
    std::string GetNameString();
    std::string GetSerialString();

    bool SetKeyColor(unsigned char row, unsigned char column, RGBColor color);
    bool SetBacklightMode(unsigned char mode, unsigned short speed, bool custom_color, RGBColor color);
    bool SetUnderglowMode(unsigned char mode, unsigned int speed, bool custom_color, RGBColor color);
    bool SetLightingSettings(unsigned char layer_mask, unsigned char layer_values, int backlight_brightness, int underglow_brightness);
    bool SaveLighting();

private:
    hid_device*     dev;
    std::string     location;
    std::string     name;
    bool            write_failed;

    bool ReadSettings(unsigned char* settings);
    bool ReadReply(unsigned char block, unsigned char chunk, unsigned char* reply);
    bool SendPacket(const unsigned char* packet);
};
