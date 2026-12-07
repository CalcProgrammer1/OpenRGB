/*---------------------------------------------------------*\
| RGBController_MSIMysticLightSMBus.h                       |
|                                                           |
|   RGBController for MSI Mystic Light SMBus                |
|                                                           |
|   MegaBytesMe                                 19 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "MSIMysticLightSMBusController.h"
#include "RGBController.h"

class RGBController_MSIMysticLightSMBus : public RGBController
{
public:
    RGBController_MSIMysticLightSMBus(i2c_smbus_interface* bus);
    ~RGBController_MSIMysticLightSMBus();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);
    void DeviceUpdateMode();
    void DeviceUpdateZoneMode(int zone);

private:
    MSIMysticLightSMBusController* controller;

    void SetupZones();
    void SetupModes();
    bool SetLEDColor(unsigned int led);
    const mode& GetAnalogMode(unsigned int zone) const;
    void ApplyAnalogZone(unsigned int zone);
};
