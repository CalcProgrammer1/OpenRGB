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

#include "AcerNitroHidKeyboardController.h"
#include "LogManager.h"

AcerNitroHidKeyboardController::AcerNitroHidKeyboardController(hid_device *dev_handle, const char *path)
{
    this->location  = path;
    this->dev       = dev_handle;

    device_name     = "Acer Nitro HID Keyboard";
}

AcerNitroHidKeyboardController::~AcerNitroHidKeyboardController()
{
    if(dev)
    {
        hid_close(dev);
    }
}

std::string AcerNitroHidKeyboardController::GetLocation() const
{
    return("HID: " + location);
}

std::string AcerNitroHidKeyboardController::GetDeviceName() const
{
    return(device_name);
}

std::vector<AcerHidTargetInfo> AcerNitroHidKeyboardController::GetTargets()
{
    std::lock_guard<std::mutex>     guard(device_mutex);
    std::vector<AcerHidTargetInfo>  targets;

    unsigned char enum_buf[ACER_HID_ENUM_TARGETS_SIZE] = { ACER_HID_REPORT_ENUM_TARGETS, 0, 0, 0, 0 };
    int ret = hid_get_feature_report(dev, enum_buf, sizeof(enum_buf));
    if(ret < ACER_HID_ENUM_TARGETS_SIZE)
    {
        LOG_DEBUG("[Acer HID] Failed to enumerate targets via 0xA1 (ret=%d)", ret);
        return(targets);
    }

    unsigned char count = enum_buf[1];
    if(count > 3)
    {
        count = 3;
    }

    for(unsigned char idx = 0; idx < count; idx++)
    {
        unsigned char target_id                                 = enum_buf[2 + idx];
        unsigned char sel_buf[ACER_HID_SELECT_TARGET_SIZE]      = { ACER_HID_REPORT_SELECT_TARGET, target_id };
        unsigned char caps_buf[ACER_HID_TARGET_CAPS_SIZE]       = { ACER_HID_REPORT_TARGET_CAPS, 0, 0, 0, 0, 0, 0, 0, 0 };

        if(target_id == 0)
        {
            continue;
        }

        if(hid_send_feature_report(dev, sel_buf, sizeof(sel_buf)) < 0)
        {
            continue;
        }

        if(hid_get_feature_report(dev, caps_buf, sizeof(caps_buf)) < ACER_HID_TARGET_CAPS_SIZE)
        {
            continue;
        }

        if(caps_buf[1] != target_id)
        {
            LOG_DEBUG("[Acer HID] Mismatched 0xA3 target ID: expected 0x%02X, got 0x%02X", target_id, caps_buf[1]);
            continue;
        }

        AcerHidTargetInfo info;
        info.device_id  = caps_buf[1];
        info.max_speed  = caps_buf[3];
        info.num_zones  = caps_buf[4];
        info.mode_mask  = ((unsigned int)caps_buf[5])
                        | ((unsigned int)caps_buf[6] << 8)
                        | ((unsigned int)caps_buf[7] << 16)
                        | ((unsigned int)caps_buf[8] << 24);

        if(info.num_zones == 0 || info.num_zones > ACER_HID_MAX_ZONES)
        {
            continue;
        }

        LOG_DEBUG("[Acer HID] Target 0x%02X: zones=%u max_speed=%u mode_mask=0x%08X",
                  info.device_id, info.num_zones, info.max_speed, info.mode_mask);
        targets.push_back(info);
    }

    return(targets);
}

void AcerNitroHidKeyboardController::SetLEDs(const std::vector<RGBColor>& colors, unsigned char brightness, unsigned char device_id)
{
    std::lock_guard<std::mutex> guard(device_mutex);

    for(unsigned int led_idx = 0; (led_idx < colors.size()) && (led_idx < ACER_HID_MAX_ZONES); led_idx++)
    {
        /*-------------------------------------------------*\
        | Convert colors to RGB format                      |
        \*-------------------------------------------------*/
        unsigned char r = RGBGetRValue(colors[led_idx]);
        unsigned char g = RGBGetGValue(colors[led_idx]);
        unsigned char b = RGBGetBValue(colors[led_idx]);

        /*-------------------------------------------------*\
        | Send packet                                       |
        \*-------------------------------------------------*/
        unsigned short zone_select                  = (unsigned short)(1u << led_idx);
        unsigned char packet[ACER_HID_PACKET_SIZE]  =
        {
            ACER_HID_REPORT_SET_LIGHTING,
            device_id,
            ACER_HID_MODE_STATIC,
            brightness,
            0,
            1,
            r,
            g,
            b,
            (unsigned char)(zone_select & 0xFF),
            (unsigned char)((zone_select >> 8) & 0xFF)
        };
        hid_send_feature_report(dev, packet, ACER_HID_PACKET_SIZE);
    }
}

void AcerNitroHidKeyboardController::SetAllLEDs(const RGBColor &color, unsigned char brightness, unsigned char speed, unsigned char direction, unsigned char mode, unsigned char device_id, unsigned char num_zones)
{
    std::lock_guard<std::mutex> guard(device_mutex);

    /*-----------------------------------------------------*\
    | Convert color to RGB format                           |
    \*-----------------------------------------------------*/
    unsigned char r = RGBGetRValue(color);
    unsigned char g = RGBGetGValue(color);
    unsigned char b = RGBGetBValue(color);

    if(num_zones == 0 || num_zones > ACER_HID_MAX_ZONES)
    {
        num_zones = 1;
    }

    /*-----------------------------------------------------*\
    | Send packet                                           |
    | Zone select = All zones                               |
    \*-----------------------------------------------------*/
    unsigned short zone_select                  = (unsigned short)((1u << num_zones) - 1u);
    unsigned char packet[ACER_HID_PACKET_SIZE]  =
    {
        ACER_HID_REPORT_SET_LIGHTING,
        device_id,
        mode,
        brightness,
        speed,
        direction,
        r,
        g,
        b,
        (unsigned char)(zone_select & 0xFF),
        (unsigned char)((zone_select >> 8) & 0xFF)
    };
    hid_send_feature_report(dev, packet, ACER_HID_PACKET_SIZE);
}
