/*---------------------------------------------------------*\
| AsusAuraMainboardController.cpp                           |
|                                                           |
|   Driver for ASUS Aura mainboard                          |
|                                                           |
|   Martin Hartl (inlart)                       25 Apr 2020 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstring>
#include <thread>
#include "AsusAuraMainboardController.h"
#include "LogManager.h"

AuraMainboardController::AuraMainboardController(hid_device* dev_handle, const char* path, std::string dev_name) : AuraUSBController(dev_handle, path, dev_name), mode(AURA_MODE_DIRECT)
{
    unsigned char num_total_mainboard_leds  = config_table[0x1B];
    unsigned char num_rgb_headers           = config_table[0x1D];
    unsigned char num_addressable_headers   = config_table[0x02];
    unsigned char effect_channel            = 0;

    if(num_total_mainboard_leds < num_rgb_headers)
    {
        num_rgb_headers = 0;
    }

    /*-----------------------------------------------------*\
    | Ask the controller which effect channel drives what.  |
    | e.g. AULA3-AR32-0304 reports channels 0-2 as fixed    |
    | (onboard + 12V) and 3-5 as ARGB headers 1-3.          |
    \*-----------------------------------------------------*/
    std::vector<std::pair<unsigned char, unsigned char>> channel_info;
    std::vector<unsigned char>                           fixed_effect_channels;
    std::vector<int>                                     argb_effect_channels(num_addressable_headers, -1);

    if(ReadChannelInfo(channel_info))
    {
        for(const std::pair<unsigned char, unsigned char>& entry : channel_info)
        {
            unsigned char type = entry.second & AURA_CHANNEL_TYPE_MASK;
            unsigned char idx  = entry.second & 0x0F;

            if(type == AURA_CHANNEL_TYPE_FIXED)
            {
                fixed_effect_channels.push_back(entry.first);
            }
            else if(type == AURA_CHANNEL_TYPE_ADDRESSABLE && idx < num_addressable_headers)
            {
                argb_effect_channels[idx] = entry.first;
            }
        }
    }

    bool use_channel_info = !channel_info.empty()
                         && (num_total_mainboard_leds == 0 || !fixed_effect_channels.empty());

    for(int argb_effect_channel : argb_effect_channels)
    {
        use_channel_info &= (argb_effect_channel >= 0);
    }

    if(use_channel_info)
    {
        LOG_INFO("[%s] Using effect channels reported by the controller", version);

        for(const std::pair<unsigned char, unsigned char>& entry : channel_info)
        {
            effect_channels.push_back(entry.first);
        }
    }

    /*-----------------------------------------------------*\
    | Fallback when the controller does not report channel  |
    | info: AULA3-AR32 ARGB effect channels start at 0,     |
    | other firmwares start at 1.                           |
    \*-----------------------------------------------------*/
    bool argb_effect_channels_from_zero = (strncmp(version, "AULA3-AR32", 10) == 0);

    /*-----------------------------------------------------*\
    | Add mainboard device                                  |
    \*-----------------------------------------------------*/
    if(num_total_mainboard_leds > 0)
    {
        unsigned char mainboard_effect_channel;

        if(use_channel_info)
        {
            mainboard_effect_channel = fixed_effect_channels[0];
        }
        else
        {
            mainboard_effect_channel = argb_effect_channels_from_zero ? num_addressable_headers : effect_channel;

            if(!argb_effect_channels_from_zero)
            {
                effect_channel++;
            }
        }

        device_info.push_back({mainboard_effect_channel, 0x04, num_total_mainboard_leds, num_rgb_headers, AuraDeviceType::FIXED});
    }

    /*-----------------------------------------------------*\
    | Add addressable devices                               |
    \*-----------------------------------------------------*/
    for(int i = 0; i < num_addressable_headers; i++)
    {
        unsigned char argb_effect_channel = use_channel_info ? (unsigned char)argb_effect_channels[i] : effect_channel;

        device_info.push_back({argb_effect_channel, (unsigned char)i, 0x01, 0, AuraDeviceType::ADDRESSABLE});
        effect_channel++;
    }

    if(!use_channel_info)
    {
        for(const AuraDeviceInfo& info : device_info)
        {
            effect_channels.push_back(info.effect_channel);
        }
    }

    SetGen1();
}

AuraMainboardController::~AuraMainboardController()
{
}

void AuraMainboardController::SetGen1()
{
    unsigned char usb_buf[65];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up custom command packet                          |
    \*-----------------------------------------------------*/
    usb_buf[0x00] = 0xEC;
    usb_buf[0x01] = 0x52;
    usb_buf[0x02] = 0x53;
    usb_buf[0x03] = 0x00;
    usb_buf[0x04] = 0x01;

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    LOG_INFO("[%s] Switching ASUS Aura USB controller to Gen1 protocol", version);
    hid_write(dev, usb_buf, 65);

    /*-----------------------------------------------------*\
    | Swallow any reply and give the firmware time to       |
    | switch before sending further commands                |
    \*-----------------------------------------------------*/
    hid_read_timeout(dev, usb_buf, 65, 100);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    /*-----------------------------------------------------*\
    | Put every effect channel into direct mode right away  |
    \*-----------------------------------------------------*/
    for(unsigned char channel : effect_channels)
    {
        SendEffect(channel, AURA_MODE_DIRECT, false);
    }
}

bool AuraMainboardController::ReadChannelInfo(std::vector<std::pair<unsigned char, unsigned char>>& channels)
{
    unsigned char usb_buf[65];

    channels.clear();

    for(unsigned char channel = 0; channel < AURA_MAINBOARD_MAX_EFFECT_CHANNELS; channel++)
    {
        ClearReadBuffer();

        /*-------------------------------------------------*\
        | Select the channel, then request its description |
        \*-------------------------------------------------*/
        memset(usb_buf, 0x00, sizeof(usb_buf));
        usb_buf[0x00]   = 0xEC;
        usb_buf[0x01]   = AURA_MAINBOARD_SELECT_CHANNEL_INFO;
        usb_buf[0x02]   = channel;
        hid_write(dev, usb_buf, 65);

        memset(usb_buf, 0x00, sizeof(usb_buf));
        usb_buf[0x00]   = 0xEC;
        usb_buf[0x01]   = AURA_MAINBOARD_REQUEST_CHANNEL_INFO;
        hid_write(dev, usb_buf, 65);

        memset(usb_buf, 0x00, sizeof(usb_buf));
        int ret = hid_read_timeout(dev, usb_buf, 65, AURA_READ_TIMEOUT_MS);

        /*-------------------------------------------------*\
        | Reply: EC 31 <channel> <type> 00 <max leds> ...   |
        | A type of 0 marks the end of the list             |
        \*-------------------------------------------------*/
        if(ret <= 0 || usb_buf[1] != AURA_MAINBOARD_SELECT_CHANNEL_INFO || usb_buf[2] != channel || usb_buf[3] == 0x00)
        {
            break;
        }

        LOG_DEBUG("[%s] Effect channel %d: type %02X, max LEDs %d", version, channel, usb_buf[3], usb_buf[5]);

        channels.push_back({channel, usb_buf[3]});
    }

    return !channels.empty();
}

void AuraMainboardController::SetChannelLEDs(unsigned char channel, RGBColor * colors, unsigned int num_colors)
{
    SendDirect
    (
        device_info[channel].direct_channel,
        num_colors,
        colors
    );

}

void AuraMainboardController::SetMode
    (
    unsigned char   channel,
    unsigned char   mode,
    unsigned char   red,
    unsigned char   grn,
    unsigned char   blu
    )
{
    SetMode(channel, mode, red, grn, blu, false);
}

void AuraMainboardController::SetMode
    (
    unsigned char   channel,
    unsigned char   mode,
    unsigned char   red,
    unsigned char   grn,
    unsigned char   blu,
    bool            shutdown_effect
    )
{
    this->mode = mode;
    RGBColor color = ToRGBColor(red, grn, blu);

    SendEffect(device_info[channel].effect_channel, mode, shutdown_effect);
    if(mode == AURA_MODE_DIRECT)
    {
        return;
    }

    unsigned char   led_data[60];
    unsigned char   start_led = 0;

    for(std::size_t i = 0; i < channel; ++i)
    {
        start_led += device_info[i].num_leds;
    }

    for(std::size_t led_idx = 0; led_idx < device_info[channel].num_leds; led_idx++)
    {
        led_data[(led_idx * 3) + 0] = RGBGetRValue(color);
        led_data[(led_idx * 3) + 1] = RGBGetGValue(color);
        led_data[(led_idx * 3) + 2] = RGBGetBValue(color);
    }

    SendColor
    (
        channel,
        start_led,
        device_info[channel].num_leds,
        led_data,
        shutdown_effect
    );
}

unsigned short AuraMainboardController::GetMask(int start, int size)
{
    return(((1 << size) - 1) << start);
}

void AuraMainboardController::SendEffect
    (
    unsigned char   channel,
    unsigned char   mode,
    bool            shutdown_effect
    )
{
    unsigned char usb_buf[65];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up message packet                                 |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0xEC;
    usb_buf[0x01]   = AURA_MAINBOARD_CONTROL_MODE_EFFECT;
    usb_buf[0x02]   = channel;
    usb_buf[0x03]   = 0x00;
    usb_buf[0x04]   = shutdown_effect ? 0x01 : 0x00;
    usb_buf[0x05]   = mode;

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    hid_write(dev, usb_buf, 65);
}

void AuraMainboardController::SendColor
    (
    unsigned char   /*channel*/,
    unsigned char   start_led,
    unsigned char   led_count,
    unsigned char*  led_data,
    bool            shutdown_effect
    )
{
    unsigned short  mask = GetMask(start_led, led_count);
    unsigned char   usb_buf[65];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up message packet                                 |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0xEC;
    usb_buf[0x01]   = AURA_MAINBOARD_CONTROL_MODE_EFFECT_COLOR;
    usb_buf[0x02]   = mask >> 8;
    usb_buf[0x03]   = mask & 0xff;
    usb_buf[0x04]   = shutdown_effect ? 0x01 : 0x00;

    /*-----------------------------------------------------*\
    | Copy in color data bytes                              |
    \*-----------------------------------------------------*/
    memcpy(&usb_buf[0x05 + 3 * start_led], led_data, led_count * 3);

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    hid_write(dev, usb_buf, 65);
}

void AuraMainboardController::SendCommit()
{
    unsigned char usb_buf[65];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up message packet                                 |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0xEC;
    usb_buf[0x01]   = AURA_MAINBOARD_CONTROL_MODE_COMMIT;
    usb_buf[0x02]   = 0x55;

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    hid_write(dev, usb_buf, 65);
}
