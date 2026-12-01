/*---------------------------------------------------------*\
| RGBController_ColorfulGPU.cpp                             |
|                                                           |
|   RGBController for Colorful GPU                          |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <array>
#include "RGBController_ColorfulGPU.h"

/**------------------------------------------------------------------*\
    @name Colorful GPU
    @category GPU
    @type I2C
    @save :x:
    @direct :white_check_mark:
    @effects :white_check_mark:
    @detectors DetectColorfulGPUControllers
    @comment V1 cards support Direct, Off, Breathing, and Spectrum Cycle modes; V2 cards support Direct mode.
\*-------------------------------------------------------------------*/

RGBController_ColorfulGPU::RGBController_ColorfulGPU(ColorfulGPUController * colorful_gpu_ptr)
{
    controller  = colorful_gpu_ptr;

    name        = controller->GetDeviceName();
    vendor      = "Colorful";
    type        = DEVICE_TYPE_GPU;
    description = name;
    location    = controller->GetDeviceLocation();

    if(controller->IsV2())
    {
        mode Direct;
        Direct.name                 = "Direct";
        Direct.value                = COLORFUL_GPU_MODE_DIRECT;
        Direct.flags                = MODE_FLAG_HAS_PER_LED_COLOR;
        Direct.color_mode           = MODE_COLORS_PER_LED;
        modes.push_back(Direct);
    }
    else
    {
        mode Direct;
        Direct.name                 = "Direct";
        Direct.value                = COLORFUL_GPU_MODE_DIRECT;
        Direct.flags                = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS;
        Direct.color_mode           = MODE_COLORS_PER_LED;
        Direct.brightness_min       = COLORFUL_GPU_BRIGHTNESS_MIN;
        Direct.brightness_max       = COLORFUL_GPU_BRIGHTNESS_MAX;
        Direct.brightness           = COLORFUL_GPU_BRIGHTNESS_DEFAULT;
        modes.push_back(Direct);

        mode Off;
        Off.name                    = "Off";
        Off.value                   = COLORFUL_GPU_MODE_OFF;
        Off.flags                   = 0;
        Off.color_mode              = MODE_COLORS_NONE;
        modes.push_back(Off);

        mode Breathing;
        Breathing.name              = "Breathing";
        Breathing.value             = COLORFUL_GPU_MODE_BREATHING;
        Breathing.flags             = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR | MODE_FLAG_HAS_SPEED;
        Breathing.color_mode        = MODE_COLORS_MODE_SPECIFIC;
        Breathing.colors_min        = 1;
        Breathing.colors_max        = 1;
        Breathing.colors.resize(1);
        Breathing.colors[0]         = ToRGBColor(255, 0, 0);
        Breathing.speed_min         = COLORFUL_GPU_SPEED_MIN;
        Breathing.speed_max         = COLORFUL_GPU_SPEED_MAX;
        Breathing.speed             = COLORFUL_GPU_SPEED_DEFAULT;
        modes.push_back(Breathing);

        mode SpectrumCycle;
        SpectrumCycle.name              = "Spectrum Cycle";
        SpectrumCycle.value             = COLORFUL_GPU_MODE_SPECTRUM_CYCLE;
        SpectrumCycle.flags             = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_DIRECTION_LR | MODE_FLAG_HAS_BRIGHTNESS;
        SpectrumCycle.color_mode        = MODE_COLORS_NONE;
        SpectrumCycle.speed_min         = COLORFUL_GPU_SPEED_MIN;
        SpectrumCycle.speed_max         = COLORFUL_GPU_SPEED_MAX;
        SpectrumCycle.speed             = COLORFUL_GPU_SPEED_DEFAULT;
        SpectrumCycle.direction         = MODE_DIRECTION_LEFT;
        SpectrumCycle.brightness_min    = COLORFUL_GPU_BRIGHTNESS_MIN;
        SpectrumCycle.brightness_max    = COLORFUL_GPU_BRIGHTNESS_MAX;
        SpectrumCycle.brightness        = COLORFUL_GPU_BRIGHTNESS_DEFAULT;
        modes.push_back(SpectrumCycle);
    }

    SetupZones();

}

RGBController_ColorfulGPU::~RGBController_ColorfulGPU()
{
    Shutdown();

    delete controller;
}

void RGBController_ColorfulGPU::SetupZones()
{
    zone new_zone;

    new_zone.name       = "GPU";
    new_zone.type       = ZONE_TYPE_LINEAR;
    new_zone.leds_min   = 1;
    new_zone.leds_max   = 1;
    new_zone.leds_count = 1;

    zones.emplace_back(new_zone);

    leds.resize(new_zone.leds_count);
    leds[0].name = "GPU LED";

    SetupColors();
}

void RGBController_ColorfulGPU::DeviceUpdateLEDs()
{
    if(!colors.empty() && modes[active_mode].value == COLORFUL_GPU_MODE_DIRECT)
    {
        uint8_t brightness = controller->IsV2() ? COLORFUL_GPU_BRIGHTNESS_DEFAULT : (uint8_t)modes[active_mode].brightness;
        controller->SetDirect(colors[0], brightness);
    }
}

void RGBController_ColorfulGPU::DeviceUpdateZoneLEDs(int /*zone*/)
{
    DeviceUpdateLEDs();
}

void RGBController_ColorfulGPU::DeviceUpdateSingleLED(int /*led*/)
{
    DeviceUpdateLEDs();
}

void RGBController_ColorfulGPU::DeviceUpdateMode()
{
    switch(modes[active_mode].value)
    {
        case COLORFUL_GPU_MODE_OFF:
            controller->SetOff();
            break;

        case COLORFUL_GPU_MODE_DIRECT:
            DeviceUpdateLEDs();
            break;

        case COLORFUL_GPU_MODE_BREATHING:
            if(!modes[active_mode].colors.empty())
            {
                controller->SetBreathing(modes[active_mode].colors[0], (uint8_t)modes[active_mode].speed);
            }
            break;

        case COLORFUL_GPU_MODE_SPECTRUM_CYCLE:
            controller->SetSpectrumCycle((uint8_t)modes[active_mode].speed, (uint8_t)modes[active_mode].direction, (uint8_t)modes[active_mode].brightness);
            break;
    }
}
