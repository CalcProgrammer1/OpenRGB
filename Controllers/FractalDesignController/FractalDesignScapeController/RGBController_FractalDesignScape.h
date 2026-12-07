/*---------------------------------------------------------*\
| RGBController_FractalDesignScape.h                        |
|                                                           |
|   RGBController for Fractal Design Scape headset          |
|                                                           |
|   InterStella0                                16 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include "RGBController.h"
#include "FractalDesignScapeController.h"

class RGBController_FractalDesignScape : public RGBController
{
public:
    RGBController_FractalDesignScape(FractalDesignScapeController* controller_ptr);
    ~RGBController_FractalDesignScape();

    void SetupZones();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);

    void DeviceUpdateMode();

private:
    FractalDesignScapeController* controller;
    bool streaming;

    void StartStream();
    void StopStream();

    void UploadEffect(unsigned char effect_type, std::vector<unsigned char>& frames, unsigned char seconds);
};
