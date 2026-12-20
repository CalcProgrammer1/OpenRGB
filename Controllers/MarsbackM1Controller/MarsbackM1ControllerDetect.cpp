/*---------------------------------------------------------*\
| MarsbackM1ControllerDetect.cpp                            |
|                                                           |
|   Detector for Marsback M1 keyboard                       |
|                                                           |
|   Kasper24                                    08 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "DetectionManager.h"
#include "MarsbackM1Controller.h"
#include "RGBController_MarsbackM1.h"

/*---------------------------------------------------------*\
| Marsback vendor ID                                        |
\*---------------------------------------------------------*/
#define MARSBACK_VID                                0x31D6

/*---------------------------------------------------------*\
| Product ID                                                |
\*---------------------------------------------------------*/
#define MARSBACK_M1_PID                             0x006E

DetectedControllers DetectMarsbackM1Controllers(hid_device_info* info, const std::string& name)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        MarsbackM1Controller*       controller      = new MarsbackM1Controller(dev, *info, name);
        RGBController_MarsbackM1*   rgb_controller  = new RGBController_MarsbackM1(controller);

        detected_controllers.push_back(rgb_controller);
    }

    return(detected_controllers);
}

REGISTER_HID_DETECTOR_I("Marsback M1", DetectMarsbackM1Controllers, MARSBACK_VID, MARSBACK_M1_PID, 2);
