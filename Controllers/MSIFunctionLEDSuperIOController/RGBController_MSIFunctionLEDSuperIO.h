/*---------------------------------------------------------*\
| RGBController_MSIFunctionLEDSuperIO.h                     |
|                                                           |
|   RGBController for MSI motherboard Super-IO function LEDs|
|                                                           |
|   MegaBytesMe                                 06 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "MSIFunctionLEDSuperIOController.h"
#include "RGBController.h"

class RGBController_MSIFunctionLEDSuperIO : public RGBController
{
public:
    RGBController_MSIFunctionLEDSuperIO(MSIFunctionLEDSuperIOController* controller_ptr);
    ~RGBController_MSIFunctionLEDSuperIO();

    void SetupZones();
    void SetupModes();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);
    void DeviceUpdateMode();

private:
    MSIFunctionLEDSuperIOController* controller;
};
