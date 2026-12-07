/*---------------------------------------------------------*\
| RGBController_DuckyOneSeries.h                            |
|                                                           |
|   RGBController for the Ducky One Series RGB keyboard     |
|   (DKON1708ST, VID:PID 04D9:0245).                        |
|                                                           |
|   stef.dev@free.fr                            13 Oct 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "RGBController.h"
#include "DuckyOneSeriesController.h"

class RGBController_DuckyOneSeries : public RGBController
{
public:
    RGBController_DuckyOneSeries(DuckyOneSeriesController* controller_ptr);
    ~RGBController_DuckyOneSeries();

    void        SetupZones();

    void        DeviceUpdateLEDs();
    void        DeviceUpdateZoneLEDs(int zone);
    void        DeviceUpdateSingleLED(int led);

    void        DeviceUpdateMode();

    void        DeviceSaveMode();

    void        DeviceUpdateDeviceSpecificConfiguration();

private:
    DuckyOneSeriesController* controller;

    /*-----------------------------------------------------*\
    | keyboard_layout holds DUCKY_LAYOUT_US or              |
    | DUCKY_LAYOUT_EU and selects both the zone matrix and  |
    | the fwindex_wired mask, which marks the FWIndex slots |
    | the selected layout populates                         |
    \*-----------------------------------------------------*/
    unsigned int              keyboard_layout;
    bool                      fwindex_wired[DUCKY_ONE_SERIES_LED_COUNT];

    void        ApplyDeviceSpecificConfiguration();
};
