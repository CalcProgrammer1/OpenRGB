/*---------------------------------------------------------*\
| RGBController_HoltekA1E8.cpp                              |
|                                                           |
|   RGBController for Holtek A1E8 mouse (Motospeed V70)     |
|                                                           |
|   Victor Perin (victorperin)                  14 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_HoltekA1E8.h"

/**------------------------------------------------------------------*\
    @name Holtek A1E8
    @category Mouse
    @type USB
    @save :white_check_mark:
    @direct :x:
    @effects :white_check_mark:
    @detectors DetectHoltekA1E8Controllers
    @comment Sold as Motospeed V70 (PMW3360 version).  Every change
        is stored in the mouse's onboard memory, so there is no Direct
        mode.  The colour is written to all 8 palette entries.
\*-------------------------------------------------------------------*/

RGBController_HoltekA1E8::RGBController_HoltekA1E8(HoltekA1E8Controller* controller_ptr)
{
    controller                      = controller_ptr;

    name                            = controller->GetNameString();
    vendor                          = "Motospeed";
    type                            = DEVICE_TYPE_MOUSE;
    description                     = "Holtek A1E8 Mouse Device";
    location                        = controller->GetDeviceLocation();
    serial                          = controller->GetSerialString();

    mode Static;
    Static.name                     = "Static";
    Static.value                    = HOLTEK_A1E8_MODE_STATIC;
    Static.flags                    = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_AUTOMATIC_SAVE;
    Static.color_mode               = MODE_COLORS_PER_LED;
    Static.brightness_min           = HOLTEK_A1E8_BRIGHTNESS_MIN;
    Static.brightness_max           = HOLTEK_A1E8_BRIGHTNESS_MAX;
    Static.brightness               = HOLTEK_A1E8_BRIGHTNESS_MAX;
    modes.push_back(Static);

    mode Breathing;
    Breathing.name                  = "Breathing";
    Breathing.value                 = HOLTEK_A1E8_MODE_BREATHING;
    Breathing.flags                 = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_SPEED | MODE_FLAG_AUTOMATIC_SAVE;
    Breathing.color_mode            = MODE_COLORS_PER_LED;
    Breathing.speed_min             = HOLTEK_A1E8_SPEED_SLOWEST;
    Breathing.speed_max             = HOLTEK_A1E8_SPEED_FASTEST;
    Breathing.speed                 = HOLTEK_A1E8_SPEED_NORMAL;
    modes.push_back(Breathing);

    mode SpectrumCycle;
    SpectrumCycle.name              = "Spectrum Cycle";
    SpectrumCycle.value             = HOLTEK_A1E8_MODE_SPECTRUM_CYCLE;
    SpectrumCycle.flags             = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_AUTOMATIC_SAVE;
    SpectrumCycle.color_mode        = MODE_COLORS_NONE;
    SpectrumCycle.speed_min         = HOLTEK_A1E8_SPEED_SLOWEST;
    SpectrumCycle.speed_max         = HOLTEK_A1E8_SPEED_FASTEST;
    SpectrumCycle.speed             = HOLTEK_A1E8_SPEED_NORMAL;
    SpectrumCycle.brightness_min    = HOLTEK_A1E8_BRIGHTNESS_MIN;
    SpectrumCycle.brightness_max    = HOLTEK_A1E8_BRIGHTNESS_MAX;
    SpectrumCycle.brightness        = HOLTEK_A1E8_BRIGHTNESS_MAX;
    modes.push_back(SpectrumCycle);

    mode Wave;
    Wave.name                       = "Rainbow Wave";
    Wave.value                      = HOLTEK_A1E8_MODE_WAVE;
    Wave.flags                      = MODE_FLAG_HAS_SPEED | MODE_FLAG_AUTOMATIC_SAVE;
    Wave.color_mode                 = MODE_COLORS_NONE;
    Wave.speed_min                  = HOLTEK_A1E8_SPEED_SLOWEST;
    Wave.speed_max                  = HOLTEK_A1E8_SPEED_FASTEST;
    Wave.speed                      = HOLTEK_A1E8_SPEED_NORMAL;
    modes.push_back(Wave);

    mode Off;
    Off.name                        = "Off";
    Off.value                       = HOLTEK_A1E8_MODE_OFF;
    Off.flags                       = MODE_FLAG_AUTOMATIC_SAVE;
    Off.color_mode                  = MODE_COLORS_NONE;
    modes.push_back(Off);

    SetupZones();
}

RGBController_HoltekA1E8::~RGBController_HoltekA1E8()
{
    Shutdown();

    delete controller;
}

void RGBController_HoltekA1E8::SetupZones()
{
    zone mouse_zone;
    mouse_zone.name             = "Mouse";
    mouse_zone.type             = ZONE_TYPE_SINGLE;
    mouse_zone.leds_min         = 1;
    mouse_zone.leds_max         = 1;
    mouse_zone.leds_count       = 1;
    zones.push_back(mouse_zone);

    led mouse_led;
    mouse_led.name              = "Mouse";
    leds.push_back(mouse_led);

    SetupColors();
}

void RGBController_HoltekA1E8::DeviceUpdateLEDs()
{
    DeviceUpdateMode();
}

void RGBController_HoltekA1E8::DeviceUpdateZoneLEDs(int /*zone*/)
{
    DeviceUpdateMode();
}

void RGBController_HoltekA1E8::DeviceUpdateSingleLED(int /*led*/)
{
    DeviceUpdateMode();
}

void RGBController_HoltekA1E8::DeviceUpdateMode()
{
    mode&           active      = modes[active_mode];
    unsigned char   brightness  = HOLTEK_A1E8_BRIGHTNESS_MAX;
    unsigned char   speed       = 0x00;
    RGBColor        palette[HOLTEK_A1E8_PALETTE_SIZE];
    RGBColor*       palette_ptr = NULL;

    if(active.flags & MODE_FLAG_HAS_BRIGHTNESS)
    {
        brightness = (unsigned char)active.brightness;
    }

    if(active.flags & MODE_FLAG_HAS_SPEED)
    {
        speed = (unsigned char)(HOLTEK_A1E8_SPEED_FASTEST + HOLTEK_A1E8_SPEED_SLOWEST - active.speed);
    }

    /*-----------------------------------------------------*\
    | Fill the whole palette with the LED colour so every   |
    | zone of the mouse shows the same colour               |
    \*-----------------------------------------------------*/
    if(active.color_mode == MODE_COLORS_PER_LED)
    {
        for(unsigned int i = 0; i < HOLTEK_A1E8_PALETTE_SIZE; i++)
        {
            palette[i] = colors[0];
        }

        palette_ptr = palette;
    }

    controller->SetLighting((unsigned char)active.value, brightness, speed, palette_ptr);
}
