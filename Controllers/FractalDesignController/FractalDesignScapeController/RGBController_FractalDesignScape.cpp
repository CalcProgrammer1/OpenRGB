/*---------------------------------------------------------*\
| RGBController_FractalDesignScape.cpp                      |
|                                                           |
|   RGBController for Fractal Design Scape headset          |
|                                                           |
|   InterStella0                                16 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/
#include <cstring>
#include "RGBController_FractalDesignScape.h"
#include "LogManager.h"

/**------------------------------------------------------------------*\
    @name Fractal Design Scape
    @category Headset
    @type USB
    @save :robot:
    @direct :white_check_mark:
    @effects :x:
    @detectors DetectFractalDesignScapeControllers
    @comment
\*-------------------------------------------------------------------*/

RGBController_FractalDesignScape::RGBController_FractalDesignScape(FractalDesignScapeController* controller_ptr)
{
    controller                          = controller_ptr;

    name                                = controller->GetNameString();
    vendor                              = "Fractal Design";
    type                                = DEVICE_TYPE_HEADSET;
    description                         = "Fractal Design Scape Headset Device";
    location                            = controller->GetDeviceLocation();
    serial                              = controller->GetSerialString();
    version                             = controller->GetFirmwareVersion();
    streaming                           = false;

    /*-----------------------------------------------------*\
    | OpenRGB Only mode                                     |
    \*-----------------------------------------------------*/
    mode DirectMode;
    DirectMode.name                     = "Direct";
    DirectMode.value                    = FRACTAL_SCAPE_MODE_DIRECT;
    DirectMode.flags                    = MODE_FLAG_HAS_PER_LED_COLOR;
    DirectMode.color_mode               = MODE_COLORS_PER_LED;
    modes.push_back(DirectMode);

    mode CustomMode;
    CustomMode.name                     = "Custom";
    CustomMode.value                    = FRACTAL_SCAPE_MODE_CUSTOM;
    CustomMode.flags                    = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_AUTOMATIC_SAVE;
    CustomMode.color_mode               = MODE_COLORS_PER_LED;
    modes.push_back(CustomMode);

    mode OffMode;
    OffMode.name                        = "Off";
    OffMode.value                       = FRACTAL_SCAPE_MODE_OFF;
    OffMode.flags                       = MODE_FLAG_AUTOMATIC_SAVE;
    OffMode.color_mode                  = MODE_COLORS_NONE;
    modes.push_back(OffMode);

    SetupZones();

    /*-----------------------------------------------------*\
    | Start Custom on Fractal blue                          |
    \*-----------------------------------------------------*/
    SetAllColors(ToRGBColor(0x00, 0x74, 0xC5));

    if(modes[active_mode].value == FRACTAL_SCAPE_MODE_DIRECT)
    {
        StartStream();
    }
}

RGBController_FractalDesignScape::~RGBController_FractalDesignScape()
{
    Shutdown();

    delete controller;
}

void RGBController_FractalDesignScape::SetupZones()
{
    const std::string zone_names[2] =
    {
        "Left Cup" , "Right Cup"
    };
    const int zone_size = 2;

    for(unsigned int zone_idx = 0; zone_idx < zone_size; zone_idx++)
    {
        zone zone;
        zone.name           = zone_names[zone_idx];
        zone.type           = ZONE_TYPE_LINEAR_LOOP;
        zone.leds_min       = FRACTAL_SCAPE_LEDS_PER_CUP;
        zone.leds_max       = FRACTAL_SCAPE_LEDS_PER_CUP;
        zone.leds_count     = FRACTAL_SCAPE_LEDS_PER_CUP;
        zones.push_back(zone);

        for(unsigned int i = 0; i < FRACTAL_SCAPE_LEDS_PER_CUP; i++)
        {
            led cup_led;
            cup_led.name    = zone_names[zone_idx] + " LED " + std::to_string(i + 1);
            cup_led.value   = (zone_idx * FRACTAL_SCAPE_LEDS_PER_CUP) + i;
            leds.push_back(cup_led);
        }
    }

    SetupColors();
}

void RGBController_FractalDesignScape::DeviceUpdateLEDs()
{
    switch(modes[active_mode].value)
    {
        case FRACTAL_SCAPE_MODE_CUSTOM:
        case FRACTAL_SCAPE_MODE_DIRECT:
        {
            break;
        }
        default:
        {
            /*-------------------------------------------------*\
            | only custom and direct should be here             |
            \*-------------------------------------------------*/
            return;
        }
    }

    std::vector<unsigned char> frames;
    for(unsigned int led = 0; led < FRACTAL_SCAPE_LED_COUNT; led++)
    {
        frames.push_back(RGBGetRValue(colors[led]));
        frames.push_back(RGBGetGValue(colors[led]));
        frames.push_back(RGBGetBValue(colors[led]));
    }

    if(streaming)
    {
        controller->SendFrame(frames.data());
    }
    else
    {
        UploadEffect(FRACTAL_SCAPE_MODE_STILL, frames, 1);
    }
}

void RGBController_FractalDesignScape::DeviceUpdateZoneLEDs(int /*zone*/)
{
    DeviceUpdateLEDs();
}

void RGBController_FractalDesignScape::DeviceUpdateSingleLED(int /*led*/)
{
    DeviceUpdateLEDs();
}

void RGBController_FractalDesignScape::StartStream()
{
    streaming = controller->StartStream();

    if(!streaming)
    {
        return;
    }

    DeviceUpdateLEDs();
}

void RGBController_FractalDesignScape::StopStream()
{
    controller->StopStream();
    streaming = false;
}

void RGBController_FractalDesignScape::DeviceUpdateMode()
{
    if(streaming && modes[active_mode].value != FRACTAL_SCAPE_MODE_DIRECT)
    {
        StopStream();
    }

    switch(modes[active_mode].value)
    {
        case FRACTAL_SCAPE_MODE_DIRECT:
        {
            StartStream();
            return;
        }
        case FRACTAL_SCAPE_MODE_OFF:
        {
            controller->QueueEffect(std::vector<unsigned char>(), 0);
            break;
        }
        default:
        {
            DeviceUpdateLEDs();
            break;
        }
    }
}

void RGBController_FractalDesignScape::UploadEffect(unsigned char effect_type, std::vector<unsigned char>& frames, unsigned char seconds)
{
    std::vector<unsigned char> package(FRACTAL_SCAPE_HEADER_SIZE + frames.size(), 0);

    package[0] = FRACTAL_SCAPE_EFFECT_MAGIC_0;
    package[1] = FRACTAL_SCAPE_EFFECT_MAGIC_1;
    package[2] = (unsigned char)(frames.size() / FRACTAL_SCAPE_FRAME_SIZE);
    package[3] = 0xFF;
    package[4] = FRACTAL_SCAPE_FRAME_RATE;
    package[5] = seconds;
    package[7] = effect_type;

    memcpy(&package[FRACTAL_SCAPE_HEADER_SIZE], frames.data(), frames.size());

    controller->QueueEffect(package, FRACTAL_SCAPE_EFFECT_SLOT);
}
