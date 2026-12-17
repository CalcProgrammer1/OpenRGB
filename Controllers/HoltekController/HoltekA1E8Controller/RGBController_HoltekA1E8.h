/*---------------------------------------------------------*\
| RGBController_HoltekA1E8.h                                |
|                                                           |
|   RGBController for Holtek A1E8 mouse (Motospeed V70)     |
|                                                           |
|   Victor Perin (victorperin)                  14 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "RGBController.h"
#include "HoltekA1E8Controller.h"

class RGBController_HoltekA1E8 : public RGBController
{
public:
    RGBController_HoltekA1E8(HoltekA1E8Controller* controller_ptr);
    ~RGBController_HoltekA1E8();

    void        SetupZones();

    void        DeviceUpdateLEDs();
    void        DeviceUpdateZoneLEDs(int zone);
    void        DeviceUpdateSingleLED(int led);

    void        DeviceUpdateMode();

private:
    HoltekA1E8Controller* controller;
};
