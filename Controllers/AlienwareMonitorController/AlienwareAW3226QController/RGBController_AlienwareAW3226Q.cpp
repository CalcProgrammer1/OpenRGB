/*---------------------------------------------------------*\
| RGBController_AlienwareAW3226Q.cpp                        |
|                                                           |
|   RGBController for the Alienware AW3226Q monitor         |
|                                                           |
|   BlazeBlaster                                11 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_AlienwareAW3226Q.h"

/**------------------------------------------------------------------*\
    @name Alienware AW3226Q
    @category Accessory
    @type USB
    @save :x:
    @direct :white_check_mark:
    @effects :x:
    @detectors DetectAlienwareAW3226QControllers
    @comment
\*-------------------------------------------------------------------*/

RGBController_AlienwareAW3226Q::RGBController_AlienwareAW3226Q(AlienwareAW3226QController* controller_ptr)
{
    controller              = controller_ptr;

    name                    = controller->GetName();
    description             = "Alienware AW3226Q Monitor";
    vendor                  = "Alienware";
    type                    = DEVICE_TYPE_MONITOR;
    location                = controller->GetLocation();
    serial                  = controller->GetSerialString();

    mode Direct;
    Direct.name             = "Direct";
    Direct.flags            = MODE_FLAG_HAS_PER_LED_COLOR;
    Direct.color_mode       = MODE_COLORS_PER_LED;
    modes.push_back(Direct);

    active_mode             = 0;

    SetupZones();
}

RGBController_AlienwareAW3226Q::~RGBController_AlienwareAW3226Q()
{
    Shutdown();

    delete controller;
}

void RGBController_AlienwareAW3226Q::SetupZones()
{
    /*-----------------------------------------------------*\
    | Logo zone (rear)                                      |
    \*-----------------------------------------------------*/
    zone Logo;
    Logo.name               = "Logo";
    Logo.type               = ZONE_TYPE_SINGLE;
    Logo.leds_min           = 1;
    Logo.leds_max           = 1;
    Logo.leds_count         = 1;
    zones.push_back(Logo);

    led Logo_LED;
    Logo_LED.name           = "Logo";
    Logo_LED.value          = ALIENWARE_AW3226Q_LED_LOGO;
    leds.push_back(Logo_LED);

    /*-----------------------------------------------------*\
    | Power button zone (front)                             |
    \*-----------------------------------------------------*/
    zone PowerButton;
    PowerButton.name        = "Power Button";
    PowerButton.type        = ZONE_TYPE_SINGLE;
    PowerButton.leds_min    = 1;
    PowerButton.leds_max    = 1;
    PowerButton.leds_count  = 1;
    zones.push_back(PowerButton);

    led PowerButton_LED;
    PowerButton_LED.name    = "Power Button";
    PowerButton_LED.value   = ALIENWARE_AW3226Q_LED_POWER_BUTTON;
    leds.push_back(PowerButton_LED);

    SetupColors();
}

void RGBController_AlienwareAW3226Q::DeviceUpdateLEDs()
{
    /*-----------------------------------------------------*\
    | Each command takes 200ms, so if every LED is the same |
    | color, set them all at once by combining their masks  |
    \*-----------------------------------------------------*/
    bool            all_same    = true;
    unsigned char   led_mask    = 0x00;

    for(unsigned int led_idx = 0; led_idx < leds.size(); led_idx++)
    {
        if(colors[led_idx] != colors[0])
        {
            all_same            = false;
        }

        led_mask               |= leds[led_idx].value;
    }

    if(all_same)
    {
        unsigned char red = RGBGetRValue(colors[0]);
        unsigned char grn = RGBGetGValue(colors[0]);
        unsigned char blu = RGBGetBValue(colors[0]);

        controller->SendColor(led_mask, red, grn, blu);
    }
    else
    {
        for(unsigned int led_idx = 0; led_idx < leds.size(); led_idx++)
        {
            DeviceUpdateSingleLED(led_idx);
        }
    }
}

void RGBController_AlienwareAW3226Q::DeviceUpdateZoneLEDs(int zone)
{
    for(unsigned int led_idx = 0; led_idx < zones[zone].leds_count; led_idx++)
    {
        DeviceUpdateSingleLED(zones[zone].start_idx + led_idx);
    }
}

void RGBController_AlienwareAW3226Q::DeviceUpdateSingleLED(int led)
{
    unsigned char red = RGBGetRValue(colors[led]);
    unsigned char grn = RGBGetGValue(colors[led]);
    unsigned char blu = RGBGetBValue(colors[led]);

    controller->SendColor(leds[led].value, red, grn, blu);
}

void RGBController_AlienwareAW3226Q::DeviceUpdateMode()
{

}
