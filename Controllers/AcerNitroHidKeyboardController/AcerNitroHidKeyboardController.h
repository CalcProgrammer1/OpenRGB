/*---------------------------------------------------------*\
| RGBController_AcerNitroHidKeyboard.cpp                    |
|                                                           |
|   Driver for Acer Nitro Keyboard                          |
|                                                           |
|   Marek Pokropiński                           Jul 27 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

enum
{
    ACER_HID_MODE_OFF       = 1,
    ACER_HID_MODE_STATIC    = 2,
    ACER_HID_MODE_BREATHING = 4,
    ACER_HID_MODE_NEON      = 5,
    ACER_HID_MODE_OPMODE    = 6,
    ACER_HID_MODE_WAVE      = 7,
    ACER_HID_MODE_SHIFTING  = 8,
    ACER_HID_MODE_ZOOM      = 9,
    ACER_HID_MODE_METEOR    = 10,
    ACER_HID_MODE_TWINKLING = 11,
    ACER_HID_MODE_DIRECT    = 0xFF,
};

#define ACER_HID_NAME_BUFFER_SIZE 255
#define ACER_HID_NUM_ZONES 4
#define ACER_HID_MAX_ZONES 16
#define ACER_HID_PACKET_SIZE 11

#define ACER_HID_REPORT_ENUM_TARGETS    0xA1
#define ACER_HID_REPORT_SELECT_TARGET   0xA2
#define ACER_HID_REPORT_TARGET_CAPS     0xA3
#define ACER_HID_REPORT_SET_LIGHTING    0xA4

#define ACER_HID_ENUM_TARGETS_SIZE      5
#define ACER_HID_SELECT_TARGET_SIZE     2
#define ACER_HID_TARGET_CAPS_SIZE       9

#define ACER_HID_HAS_MODE(mask, mode)   (((mask) == 0) || (((mask) & (1u << ((mode) - 1))) != 0))

#include <mutex>
#include <string>
#include <vector>
#include <hidapi.h>
#include "RGBControllerInterface.h"

struct AcerHidTargetInfo
{
    unsigned char device_id;
    unsigned char num_zones;
    unsigned char max_speed;
    unsigned int  mode_mask;
};

class AcerNitroHidKeyboardController
{
public:
    AcerNitroHidKeyboardController(hid_device *dev_handle, const char *path);
    ~AcerNitroHidKeyboardController();

    std::string GetDeviceName() const;
    std::string GetSerial() const;
    std::string GetLocation() const;

    std::vector<AcerHidTargetInfo> GetTargets();

    void SetLEDs(const std::vector<RGBColor> &colors, unsigned char brightness, unsigned char device_id);
    void SetAllLEDs(const RGBColor &color, unsigned char brightness, unsigned char speed, unsigned char direction, unsigned char mode, unsigned char device_id, unsigned char num_zones = ACER_HID_NUM_ZONES);

private:
    hid_device *dev;
    std::string device_name;
    std::string location;
    std::mutex device_mutex;
};
