/*---------------------------------------------------------*\
| RGBController_MSIFunctionLEDSuperIO.cpp                   |
|                                                           |
|   RGBController for MSI motherboard Super-IO function LEDs|
|                                                           |
|   MegaBytesMe                                 06 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_MSIFunctionLEDSuperIO.h"

/**------------------------------------------------------------------*\
    @name MSI Function LED Super-IO
    @category Motherboard
    @type Super-IO
    @save :x:
    @direct :x:
    @effects :white_check_mark:
    @detectors DetectMSIFunctionLEDSuperIOControllers
    @comment Fixed-color Super-IO function/status LEDs on MSI motherboards (NCT6795D LDN 0x12).
\*-------------------------------------------------------------------*/

RGBController_MSIFunctionLEDSuperIO::RGBController_MSIFunctionLEDSuperIO(MSIFunctionLEDSuperIOController* controller_ptr)
{
    controller  = controller_ptr;
    name        = controller->GetDeviceName();
    vendor      = "MSI";
    type        = DEVICE_TYPE_MOTHERBOARD;
    description = "MSI Function LED Super-IO";
    location    = controller->GetDeviceLocation();

    SetupModes();
    SetupZones();
}

RGBController_MSIFunctionLEDSuperIO::~RGBController_MSIFunctionLEDSuperIO()
{
    delete controller;
}

void RGBController_MSIFunctionLEDSuperIO::SetupModes()
{
    mode Steady;
    Steady.name       = "Steady";
    Steady.value      = MSI_FUNCTION_LED_MODE_STEADY;
    Steady.flags      = 0;
    Steady.color_mode = MODE_COLORS_NONE;
    modes.push_back(Steady);

    mode Off;
    Off.name       = "Off";
    Off.value      = MSI_FUNCTION_LED_MODE_OFF;
    Off.flags      = 0;
    Off.color_mode = MODE_COLORS_NONE;
    modes.push_back(Off);

    mode Breathing;
    Breathing.name       = "Breathing";
    Breathing.value      = MSI_FUNCTION_LED_MODE_BREATHING;
    Breathing.flags      = 0;
    Breathing.color_mode = MODE_COLORS_NONE;
    modes.push_back(Breathing);
}

void RGBController_MSIFunctionLEDSuperIO::SetupZones()
{
    zone function_zone;
    function_zone.name       = "MB Function LED";
    function_zone.type       = ZONE_TYPE_SINGLE;
    function_zone.leds_min   = 1;
    function_zone.leds_max   = 1;
    function_zone.leds_count = 1;
    zones.push_back(function_zone);

    led function_led;
    function_led.name = "MB Function LED";
    leds.push_back(function_led);

    SetupColors();
}

void RGBController_MSIFunctionLEDSuperIO::DeviceUpdateLEDs()
{
}

void RGBController_MSIFunctionLEDSuperIO::DeviceUpdateZoneLEDs(int /*zone*/)
{
}

void RGBController_MSIFunctionLEDSuperIO::DeviceUpdateSingleLED(int /*led*/)
{
}

void RGBController_MSIFunctionLEDSuperIO::DeviceUpdateMode()
{
    controller->SetMode((msi_function_led_mode)modes[active_mode].value);
}
