/*---------------------------------------------------------*\
| AlienwareAW3226QControllerDetect.cpp                      |
|                                                           |
|   Detector for the Alienware AW3226Q monitor              |
|                                                           |
|   BlazeBlaster                                11 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <hidapi.h>

#include "AlienwareAW3226QController.h"
#include "DetectionManager.h"
#include "RGBController_AlienwareAW3226Q.h"

/*---------------------------------------------------------*\
| Alienware Vendor ID                                       |
\*---------------------------------------------------------*/
#define ALIENWARE_VID                               0x187C

/*---------------------------------------------------------*\
| Alienware Product ID                                      |
\*---------------------------------------------------------*/
#define ALIENWARE_AW3226Q_PID                       0x1020
#define ALIENWARE_USAGE_PAGE                        0xFFDA
#define ALIENWARE_USAGE                             0x00DA

DetectedControllers DetectAlienwareAW3226QControllers(hid_device_info* info, const std::string& name)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        AlienwareAW3226QController*     controller     = new AlienwareAW3226QController(dev, info->path, name);
        RGBController_AlienwareAW3226Q* rgb_controller = new RGBController_AlienwareAW3226Q(controller);

        detected_controllers.push_back(rgb_controller);
    }

    return(detected_controllers);
}

REGISTER_HID_DETECTOR_PU("Alienware AW3226Q", DetectAlienwareAW3226QControllers, ALIENWARE_VID, ALIENWARE_AW3226Q_PID, ALIENWARE_USAGE_PAGE, ALIENWARE_USAGE);
