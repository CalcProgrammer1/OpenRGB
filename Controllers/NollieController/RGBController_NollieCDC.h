/*---------------------------------------------------------*\
| RGBController_NollieCDC.h                                 |
|                                                           |
|   RGBController for Nollie (NollieOS 3, USB CDC)          |
|                                                           |
|   Name (cnn1236661)                           05 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <atomic>
#include <chrono>
#include <thread>
#include "RGBController.h"
#include "NollieCDCController.h"

class RGBController_NollieCDC : public RGBController
{
public:
    RGBController_NollieCDC(NollieCDCController* controller_ptr);
    ~RGBController_NollieCDC();

    void        SetupZones();
    void        DeviceConfigureZone(int zone_idx);

    void        DeviceUpdateLEDs();
    void        DeviceUpdateZoneLEDs(int zone);
    void        DeviceUpdateSingleLED(int led);

    void        DeviceUpdateMode();

    void        KeepaliveThreadFunction();

private:
    NollieCDCController*                                controller;
    std::atomic<std::chrono::steady_clock::rep>         last_update_time;
    std::atomic<bool>                                   keepalive_thread_run;
    std::thread                                         keepalive_thread;
};
