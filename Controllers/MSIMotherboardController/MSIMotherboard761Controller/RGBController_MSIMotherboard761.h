/*---------------------------------------------------------*\
| RGBController_MSIMotherboard761.h                         |
|                                                           |
|   RGBController for MSI Mystic Light 761-byte motherboard |
|                                                           |
|                                                           |
|   rom4ster                                    11 Jun 2025 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "RGBController.h"
#include "MSIMotherboard761Controller.h"

class RGBController_MSIMotherboard761: public RGBController
{
public:
    RGBController_MSIMotherboard761(MSIMotherboard761Controller* controller_ptr);
    ~RGBController_MSIMotherboard761();

    void        SetupZones();
    void        DeviceConfigureZone(int zone_idx);

    void        DeviceUpdateLEDs();
    void        DeviceUpdateZoneLEDs(int zone);
    void        DeviceUpdateSingleLED(int led);

    void        DeviceUpdateMode();
    void        DeviceSaveMode();

private:
    void        SetupModes();
    void        UpdateLed
        (
            int zone,
            int led
            );
    void        SetupMode
        (
            const char                  *name,
            MSI_MODE                    mode,
            unsigned int                flags,
            unsigned int                colors_min      = 0,
            unsigned int                colors_max      = 0,
            const std::vector<RGBColor>& default_colors = {}
            );
    int         GetDeviceMode();
    void        GetDeviceConfig();

    MSIMotherboard761Controller* controller;
    MSI_ZONE                        last_resizable_zone;
};
