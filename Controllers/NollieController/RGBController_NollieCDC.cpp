/*---------------------------------------------------------*\
| RGBController_NollieCDC.cpp                               |
|                                                           |
|   RGBController for Nollie (NollieOS 3, USB CDC)          |
|                                                           |
|   Name (cnn1236661)                           05 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_NollieCDC.h"

using namespace std::chrono_literals;

/*---------------------------------------------------------*\
| The device returns to its built-in effects 3 seconds      |
| after the last frame                                      |
\*---------------------------------------------------------*/
#define NOLLIE_CDC_KEEPALIVE_PERIOD     500ms
#define NOLLIE_CDC_KEEPALIVE_POLL       100ms

/**------------------------------------------------------------------*\
    @name Nollie Controller (USB CDC)
    @category LEDStrip
    @type Serial
    @save :x:
    @direct :white_check_mark:
    @effects :x:
    @detectors DetectNollieCDCControllers
    @comment NollieOS 3 firmware (USB VID 0x3A59). Direct mode is sent
    over the controller's USB serial port.
\*-------------------------------------------------------------------*/

RGBController_NollieCDC::RGBController_NollieCDC(NollieCDCController* controller_ptr)
{
    controller          = controller_ptr;

    name                = controller->GetNameString();
    vendor              = "Nollie";
    description         = "Nollie Controller Device";
    type                = DEVICE_TYPE_LEDSTRIP;
    location            = controller->GetLocationString();

    mode Direct;
    Direct.name         = "Direct";
    Direct.value        = 0xFFFF;
    Direct.flags        = MODE_FLAG_HAS_PER_LED_COLOR;
    Direct.color_mode   = MODE_COLORS_PER_LED;
    modes.push_back(Direct);

    SetupZones();

    last_update_time     = std::chrono::steady_clock::now().time_since_epoch().count();
    keepalive_thread_run = true;
    keepalive_thread     = std::thread(&RGBController_NollieCDC::KeepaliveThreadFunction, this);
}

RGBController_NollieCDC::~RGBController_NollieCDC()
{
    keepalive_thread_run = false;
    keepalive_thread.join();

    Shutdown();

    delete controller;
}

void RGBController_NollieCDC::SetupZones()
{
    /*-----------------------------------------------------*\
    | Only set LED count on the first run                   |
    \*-----------------------------------------------------*/
    bool first_run = false;

    if(zones.size() == 0)
    {
        first_run = true;
    }

    /*-----------------------------------------------------*\
    | Clear any existing color/LED configuration            |
    \*-----------------------------------------------------*/
    leds.clear();
    colors.clear();
    zones.resize(controller->GetNumChannels());

    /*-----------------------------------------------------*\
    | Set up zones                                          |
    \*-----------------------------------------------------*/
    for(std::size_t channel_idx = 0; channel_idx < zones.size(); channel_idx++)
    {
        zones[channel_idx].leds_min                 = 0;
        zones[channel_idx].leds_max                 = controller->GetLEDsPerChannel();

        if(first_run)
        {
            zones[channel_idx].flags                = ZONE_FLAG_MANUALLY_CONFIGURABLE_SIZE
                                                    | ZONE_FLAG_MANUALLY_CONFIGURABLE_NAME
                                                    | ZONE_FLAG_MANUALLY_CONFIGURABLE_TYPE
                                                    | ZONE_FLAG_MANUALLY_CONFIGURABLE_MATRIX_MAP
                                                    | ZONE_FLAG_MANUALLY_CONFIGURABLE_SEGMENTS;
        }

        if(!(zones[channel_idx].flags & ZONE_FLAG_MANUALLY_CONFIGURED_NAME))
        {
            zones[channel_idx].name                 = controller->GetChannelName((unsigned short)channel_idx);
        }

        if(!(zones[channel_idx].flags & ZONE_FLAG_MANUALLY_CONFIGURED_SIZE))
        {
            zones[channel_idx].leds_count           = 0;
        }

        if(!(zones[channel_idx].flags & ZONE_FLAG_MANUALLY_CONFIGURED_TYPE))
        {
            zones[channel_idx].type                 = ZONE_TYPE_LINEAR;
        }

        if(!(zones[channel_idx].flags & ZONE_FLAG_MANUALLY_CONFIGURED_MATRIX_MAP))
        {
            zones[channel_idx].matrix_map.width     = 0;
            zones[channel_idx].matrix_map.height    = 0;
            zones[channel_idx].matrix_map.map.resize(0);
        }

        for(unsigned int led_ch_idx = 0; led_ch_idx < zones[channel_idx].leds_count; led_ch_idx++)
        {
            led new_led;
            new_led.name                = zones[channel_idx].name + ", LED " + std::to_string(led_ch_idx);
            leds.push_back(new_led);
        }
    }

    SetupColors();
}

void RGBController_NollieCDC::DeviceConfigureZone(int zone_idx)
{
    if((size_t)zone_idx < zones.size())
    {
        SetupZones();
    }
}

void RGBController_NollieCDC::DeviceUpdateLEDs()
{
    const int* channel_index = controller->GetChannelIndex();

    last_update_time = std::chrono::steady_clock::now().time_since_epoch().count();

    /*-----------------------------------------------------*\
    | No zone sized yet: leave the device on its own        |
    | effects instead of turning everything off             |
    \*-----------------------------------------------------*/
    if(leds.size() == 0)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Zones are listed in board order, channel_index maps   |
    | them to the device's channel numbers                  |
    \*-----------------------------------------------------*/
    for(std::size_t zone_idx = 0; zone_idx < zones.size(); zone_idx++)
    {
        controller->SetChannelLEDs((unsigned char)channel_index[zone_idx], zones[zone_idx].colors, zones[zone_idx].leds_count);
    }

    controller->SendFrame();
}

void RGBController_NollieCDC::DeviceUpdateZoneLEDs(int /*zone*/)
{
    DeviceUpdateLEDs();
}

void RGBController_NollieCDC::DeviceUpdateSingleLED(int /*led*/)
{
    DeviceUpdateLEDs();
}

void RGBController_NollieCDC::DeviceUpdateMode()
{
    DeviceUpdateLEDs();
}

void RGBController_NollieCDC::KeepaliveThreadFunction()
{
    while(keepalive_thread_run.load())
    {
        std::chrono::steady_clock::time_point last_update(std::chrono::steady_clock::duration(last_update_time.load()));

        if((std::chrono::steady_clock::now() - last_update) >= NOLLIE_CDC_KEEPALIVE_PERIOD)
        {
            /*---------------------------------------------*\
            | Runs DeviceUpdateLEDs on the update thread    |
            \*---------------------------------------------*/
            last_update_time = std::chrono::steady_clock::now().time_since_epoch().count();
            UpdateLEDsInternal();
        }

        std::this_thread::sleep_for(NOLLIE_CDC_KEEPALIVE_POLL);
    }
}
