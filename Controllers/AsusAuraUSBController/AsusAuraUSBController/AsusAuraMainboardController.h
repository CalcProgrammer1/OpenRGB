/*---------------------------------------------------------*\
| AsusAuraMainboardController.h                             |
|                                                           |
|   Driver for ASUS Aura mainboard                          |
|                                                           |
|   Martin Hartl (inlart)                       25 Apr 2020 |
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
#include "AsusAuraUSBController.h"

enum
{
    AURA_MAINBOARD_CONTROL_MODE_EFFECT            = 0x35,     /* Effect control mode                  */
    AURA_MAINBOARD_CONTROL_MODE_EFFECT_COLOR      = 0x36,     /* Effect color control mode            */
    AURA_MAINBOARD_CONTROL_MODE_COMMIT            = 0x3F,     /* Commit mode                          */
    AURA_MAINBOARD_SELECT_CHANNEL_INFO            = 0x31,     /* Select effect channel to describe    */
    AURA_MAINBOARD_REQUEST_CHANNEL_INFO           = 0xB1,     /* Request selected channel description */
};

#define AURA_MAINBOARD_MAX_EFFECT_CHANNELS  16

/*---------------------------------------------------------*\
| Effect channel type reported by the channel info request  |
| (high nibble), low nibble is the ARGB header index        |
\*---------------------------------------------------------*/
#define AURA_CHANNEL_TYPE_MASK              0xF0
#define AURA_CHANNEL_TYPE_FIXED             0x10
#define AURA_CHANNEL_TYPE_ADDRESSABLE       0x20

class AuraMainboardController : public AuraUSBController
{
public:
    AuraMainboardController(hid_device* dev_handle, const char* path, std::string dev_name);
    ~AuraMainboardController();

    void SetChannelLEDs
        (
        unsigned char   channel,
        RGBColor *      colors,
        unsigned int    num_colors
        );

    void SetMode
        (
        unsigned char   channel,
        unsigned char   mode,
        unsigned char   red,
        unsigned char   grn,
        unsigned char   blu
        );

    void SetMode
        (
        unsigned char   channel,
        unsigned char   mode,
        unsigned char   red,
        unsigned char   grn,
        unsigned char   blu,
        bool            shutdown_effect
        );

    void SendCommit();

private:
    unsigned int mode;

    unsigned short GetMask(int start, int size);

    void SendEffect
        (
        unsigned char   channel,
        unsigned char   mode,
        bool            shutdown_effect
        );

    void SendColor
        (
        unsigned char   channel,
        unsigned char   start_led,
        unsigned char   led_count,
        unsigned char*  led_data,
        bool            shutdown_effect
        );

    void SetGen1();

    bool ReadChannelInfo(std::vector<std::pair<unsigned char, unsigned char>>& channels);

    std::vector<unsigned char> effect_channels;
};
