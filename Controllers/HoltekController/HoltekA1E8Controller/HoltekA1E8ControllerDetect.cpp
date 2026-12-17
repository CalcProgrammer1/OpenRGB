/*---------------------------------------------------------*\
| HoltekA1E8ControllerDetect.cpp                            |
|                                                           |
|   Detector for Holtek A1E8 mouse (Motospeed V70 3360)     |
|                                                           |
|   Victor Perin (victorperin)                  14 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "DetectionManager.h"
#include "HoltekA1E8Controller.h"
#include "RGBController_HoltekA1E8.h"

/*---------------------------------------------------------*\
| Holtek Semiconductor Inc. vendor ID                       |
\*---------------------------------------------------------*/
#define HOLTEK_VID                                  0x04D9

/*---------------------------------------------------------*\
| Mouse product IDs                                         |
\*---------------------------------------------------------*/
#define HOLTEK_A1E8_PID                             0xA1E8

DetectedControllers DetectHoltekA1E8Controllers(hid_device_info* info, const std::string& name)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        HoltekA1E8Controller*     controller     = new HoltekA1E8Controller(dev, info->path, name);
        RGBController_HoltekA1E8* rgb_controller = new RGBController_HoltekA1E8(controller);

        detected_controllers.push_back(rgb_controller);
    }

    return(detected_controllers);
}

REGISTER_HID_DETECTOR_IPU("Motospeed V70", DetectHoltekA1E8Controllers, HOLTEK_VID, HOLTEK_A1E8_PID, 2, 0xFF00, 0xFF00);
