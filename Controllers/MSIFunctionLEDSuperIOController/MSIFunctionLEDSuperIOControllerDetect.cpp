/*---------------------------------------------------------*\
| MSIFunctionLEDSuperIOControllerDetect.cpp                 |
|                                                           |
|   Detector for MSI motherboard Super-IO function LEDs     |
|                                                           |
|   MegaBytesMe                                 06 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "DetectionManager.h"
#include "dmiinfo.h"
#include "super_io.h"
#include "RGBController_MSIFunctionLEDSuperIO.h"

typedef struct
{
    const char* mainboard;
    const char* name;
    int         sio_port;
    int         sio_id;
} msi_function_led_device;

static const msi_function_led_device device_list[] =
{
    { "X470 GAMING PRO CARBON (MS-7B78)", "MSI X470 Gaming Pro Carbon Function LED", 0x4E, SIO_NCT6795_ID },
};

DetectedControllers DetectMSIFunctionLEDSuperIOControllers()
{
    DetectedControllers detected_controllers;
    DMIInfo             board;
    std::string         mainboard = board.getMainboard();

    for(unsigned int dev_idx = 0; dev_idx < sizeof(device_list) / sizeof(device_list[0]); dev_idx++)
    {
        if(mainboard != device_list[dev_idx].mainboard)
        {
            continue;
        }

        const int sio_port = device_list[dev_idx].sio_port;
        superio_enter(sio_port);

        const int id_high = superio_inb(sio_port, SIO_REG_DEVID);
        const int id_low  = superio_inb(sio_port, SIO_REG_DEVID + 1);
        if(id_high >= 0 && id_low >= 0 && (((id_high << 8) | id_low) & SIO_ID_MASK) == device_list[dev_idx].sio_id)
        {
            MSIFunctionLEDSuperIOController*     controller     = new MSIFunctionLEDSuperIOController(sio_port, device_list[dev_idx].name);
            RGBController_MSIFunctionLEDSuperIO* rgb_controller = new RGBController_MSIFunctionLEDSuperIO(controller);
            detected_controllers.push_back(rgb_controller);
        }
        break;
    }

    return(detected_controllers);
}

REGISTER_DETECTOR("MSI Function LED Super-IO", DetectMSIFunctionLEDSuperIOControllers);
