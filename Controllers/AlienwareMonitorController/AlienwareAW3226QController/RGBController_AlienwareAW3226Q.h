/*---------------------------------------------------------*\
| RGBController_AlienwareAW3226Q.h                          |
|                                                           |
|   RGBController for the Alienware AW3226Q monitor         |
|                                                           |
|   BlazeBlaster                                11 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "RGBController.h"
#include "AlienwareAW3226QController.h"

class RGBController_AlienwareAW3226Q : public RGBController
{
public:
    RGBController_AlienwareAW3226Q(AlienwareAW3226QController* controller_ptr);
    ~RGBController_AlienwareAW3226Q();

    void        SetupZones();

    void        DeviceUpdateLEDs();
    void        DeviceUpdateZoneLEDs(int zone);
    void        DeviceUpdateSingleLED(int led);

    void        DeviceUpdateMode();

private:
    AlienwareAW3226QController* controller;
};
