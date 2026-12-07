/*---------------------------------------------------------*\
| FractalDesignScapeControllerDetect.cpp                    |
|                                                           |
|   Detector for Fractal Design Scape                       |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <hidapi.h>
#include "DetectionManager.h"
#include "FractalDesignScapeController.h"
#include "RGBController_FractalDesignScape.h"

/*---------------------------------------------------------*\
| Fractal Design vendor ID                                  |
\*---------------------------------------------------------*/
#define FRACTAL_DESIGN_VID                  0x36BC

/*---------------------------------------------------------*\
| Scape product IDs                                         |
\*---------------------------------------------------------*/
#define FRACTAL_SCAPE_DONGLE_PID            0x0001
#define FRACTAL_SCAPE_WIRED_PID             0x2001

DetectedControllers DetectFractalDesignScapeControllers(hid_device_info* info, const std::string& name)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        FractalDesignScapeController*       controller      = new FractalDesignScapeController(dev, *info, name);
        RGBController_FractalDesignScape*   rgb_controller  = new RGBController_FractalDesignScape(controller);

        detected_controllers.push_back(rgb_controller);
    }

    return(detected_controllers);
}

REGISTER_HID_DETECTOR_PU("Fractal Design Scape",            DetectFractalDesignScapeControllers,    FRACTAL_DESIGN_VID, FRACTAL_SCAPE_DONGLE_PID,   0xFF00, 0x01);
REGISTER_HID_DETECTOR_PU("Fractal Design Scape (Wired)",    DetectFractalDesignScapeControllers,    FRACTAL_DESIGN_VID, FRACTAL_SCAPE_WIRED_PID,    0xFF00, 0x01);
