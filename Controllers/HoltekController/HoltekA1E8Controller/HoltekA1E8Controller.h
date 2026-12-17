/*---------------------------------------------------------*\
| HoltekA1E8Controller.h                                    |
|                                                           |
|   Driver for Holtek A1E8 mouse (Motospeed V70 3360)       |
|                                                           |
|   Victor Perin (victorperin)                  14 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <hidapi.h>
#include "RGBController.h"

/*---------------------------------------------------------*\
| Commands (8 byte feature reports, last byte = checksum)   |
\*---------------------------------------------------------*/
#define HOLTEK_A1E8_CMD_SET_PROFILE_DATA            0x0C
#define HOLTEK_A1E8_CMD_GET_CURRENT_PROFILE         0x82
#define HOLTEK_A1E8_CMD_GET_PROFILE_DATA            0x8C

/*---------------------------------------------------------*\
| Profile data block                                        |
|   Profile 0 holds the 8 colour palette, the active        |
|   profile holds the effect, brightness and speed.         |
\*---------------------------------------------------------*/
#define HOLTEK_A1E8_PACKET_SIZE                     8
#define HOLTEK_A1E8_DATA_PACKET_SIZE                64
#define HOLTEK_A1E8_PROFILE_SIZE                    128
#define HOLTEK_A1E8_PALETTE_PROFILE                 0
#define HOLTEK_A1E8_PALETTE_OFFSET                  0x18
#define HOLTEK_A1E8_PALETTE_SIZE                    8
#define HOLTEK_A1E8_EFFECT_OFFSET                   0x47
#define HOLTEK_A1E8_BRIGHTNESS_OFFSET               0x48
#define HOLTEK_A1E8_SPEED_OFFSET                    0x49

enum
{
    HOLTEK_A1E8_MODE_OFF                        = 0x00,
    HOLTEK_A1E8_MODE_STATIC                     = 0x01,
    HOLTEK_A1E8_MODE_BREATHING                  = 0x03,
    HOLTEK_A1E8_MODE_SPECTRUM_CYCLE             = 0x04,
    HOLTEK_A1E8_MODE_WAVE                       = 0x05
};

/*---------------------------------------------------------*\
| The mouse takes 1 (fastest) to 10 (slowest).  OpenRGB     |
| uses 1 (slowest) to 10 (fastest), converted on send.      |
\*---------------------------------------------------------*/
enum
{
    HOLTEK_A1E8_SPEED_SLOWEST                   = 0x01,
    HOLTEK_A1E8_SPEED_NORMAL                    = 0x06,
    HOLTEK_A1E8_SPEED_FASTEST                   = 0x0A
};

enum
{
    HOLTEK_A1E8_BRIGHTNESS_MIN                  = 0x00,
    HOLTEK_A1E8_BRIGHTNESS_MAX                  = 0xFF
};

class HoltekA1E8Controller
{
public:
    HoltekA1E8Controller(hid_device* dev_handle, const char* path, std::string dev_name);
    ~HoltekA1E8Controller();

    std::string GetDeviceLocation();
    std::string GetNameString();
    std::string GetSerialString();

    void        SetLighting(unsigned char effect, unsigned char brightness, unsigned char speed, RGBColor* palette);

private:
    hid_device* dev;
    std::string location;
    std::string name;

    bool        SendCommand(unsigned char command, unsigned char arg1, unsigned char arg2, unsigned char* reply);
    bool        ReadProfile(unsigned char profile, unsigned char* data);
    bool        WriteProfile(unsigned char profile, unsigned char* data);
    unsigned char GetCurrentProfile();
};
