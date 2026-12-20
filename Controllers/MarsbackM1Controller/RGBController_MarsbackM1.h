/*---------------------------------------------------------*\
| RGBController_MarsbackM1.h                                |
|                                                           |
|   RGBController for Marsback M1 keyboard                  |
|                                                           |
|   Kasper24                                    08 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <vector>
#include "MarsbackM1Controller.h"
#include "RGBController.h"

class RGBController_MarsbackM1 : public RGBController
{
public:
    RGBController_MarsbackM1(MarsbackM1Controller* controller_ptr);
    ~RGBController_MarsbackM1();

    void SetupZones();
    void SetupModes();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);

    void DeviceUpdateMode();
    void DeviceUpdateZoneMode(int zone);
    void DeviceSaveMode();

private:
    MarsbackM1Controller*   controller;
    std::vector<RGBColor>   sent_colors;
    std::vector<bool>       sent_colors_valid;

    void        ForgetSentColors();
    bool        ZoneUsesDeviceMode(unsigned int zone_idx);
    const mode* GetEffectiveMode(unsigned int zone_idx);
};
