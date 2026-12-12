/*---------------------------------------------------------*\
| NollieControllerDetect.cpp                                |
|                                                           |
|   Detector for Nollie                                     |
|                                                           |
|   Name (cnn1236661)                           25 Jun 2023 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <hidapi.h>
#include "DetectionManager.h"
#include "LogManager.h"
#include "NollieCDCController.h"
#include "NollieController.h"
#include "RGBController_Nollie.h"
#include "RGBController_NollieCDC.h"
#include "serial_port.h"

/*---------------------------------------------------------*\
| NollieOS 3 devices are driven over the USB CDC serial     |
| port (the baud rate is ignored by the device)             |
\*---------------------------------------------------------*/
#define NOLLIE_CDC_BAUD            115200

DetectedControllers DetectNollieControllers(hid_device_info* info, const std::string& name)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        NollieController*     controller     = new NollieController(dev, info->path, info->vendor_id, info->product_id, name);
        RGBController_Nollie* rgb_controller = new RGBController_Nollie(controller);

        detected_controllers.push_back(rgb_controller);
    }

    return(detected_controllers);
}

DetectedControllers DetectNollieCDCControllers(SerialDeviceInfo* port_info, const std::string& name)
{
    DetectedControllers     detected_controllers;
    const nollie_device*    device = nullptr;

    for(unsigned int i = 0; i < NOLLIE_NUM_DEVICES; i++)
    {
        if((nollie_device_list[i]->vid == port_info->vendor_id) && (nollie_device_list[i]->pid == port_info->product_id))
        {
            device = nollie_device_list[i];
        }
    }

    if(device == nullptr)
    {
        return(detected_controllers);
    }

    serial_port* port = new serial_port();

    if(!port->serial_open(port_info->port_path.c_str(), NOLLIE_CDC_BAUD))
    {
        LOG_WARNING("[%s] Failed to open serial port %s (in use by another program?)", name.c_str(), port_info->port_path.c_str());
        delete port;
        return(detected_controllers);
    }

    NollieCDCController*     controller     = new NollieCDCController(port, port_info->port_path, device, name);
    RGBController_NollieCDC* rgb_controller = new RGBController_NollieCDC(controller);

    detected_controllers.push_back(rgb_controller);

    return(detected_controllers);
}

REGISTER_HID_DETECTOR("Nollie 32CH", DetectNollieControllers, NOLLIE32_VID, NOLLIE32_PID);
REGISTER_HID_DETECTOR("Nollie 16CH", DetectNollieControllers, NOLLIE16_VID, NOLLIE16_PID);
REGISTER_HID_DETECTOR("Nollie 8CH", DetectNollieControllers, NOLLIE8_VID, NOLLIE8_PID);
REGISTER_HID_DETECTOR("Nollie 1CH", DetectNollieControllers, NOLLIE1_VID, NOLLIE1_PID);
REGISTER_HID_DETECTOR("Nollie 28 12", DetectNollieControllers, NOLLIE28_12_VID, NOLLIE28_12_PID);
REGISTER_HID_DETECTOR("Nollie 28 L1", DetectNollieControllers, NOLLIE28_12_VID, NOLLIE28_L1_PID);
REGISTER_HID_DETECTOR("Nollie 28 L2", DetectNollieControllers, NOLLIE28_12_VID, NOLLIE28_L2_PID);
//Nollie OS2 Firmware
REGISTER_HID_DETECTOR("Nollie 32_OS2", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE32_PID);
REGISTER_HID_DETECTOR("Nollie 16_OS2", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE16_PID);
REGISTER_HID_DETECTOR("Nollie 8_OS2", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE8_PID);
REGISTER_HID_DETECTOR("Nollie 1_OS2", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE1_PID);
/* OS2_1 composite device: RGB HID on interface 2 (1/8 CH) or 0 (16/32 CH) */
REGISTER_HID_DETECTOR_I("Nollie 32_OS2_1", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE32_OS2_1_PID, 0);
REGISTER_HID_DETECTOR_I("Nollie 16_OS2_1", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE16_OS2_1_PID, 0);
REGISTER_HID_DETECTOR_I("Nollie 8_OS2_1", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE8_OS2_1_PID, 2);
REGISTER_HID_DETECTOR_I("Prism8 8_OS2_1", DetectNollieControllers, NOLLIERGBOS_2_VID, PRISM8_OS2_1_PID, 2);
REGISTER_HID_DETECTOR_I("Nollie 1_OS2_1", DetectNollieControllers, NOLLIERGBOS_2_VID, NOLLIE1_OS2_1_PID, 2);
//NollieOS 3 Firmware (USB CDC serial port, including Nollie 8 Plus)
REGISTER_USB_SERIAL_DETECTOR("Nollie 32CH OS3", DetectNollieCDCControllers, NOLLIERGBOS_3_VID, NOLLIE32_OS2_1_PID);
REGISTER_USB_SERIAL_DETECTOR("Nollie 16CH OS3", DetectNollieCDCControllers, NOLLIERGBOS_3_VID, NOLLIE16_OS2_1_PID);
REGISTER_USB_SERIAL_DETECTOR("Nollie 16 Plus",  DetectNollieCDCControllers, NOLLIERGBOS_3_VID, NOLLIE16_PLUS_PID);
REGISTER_USB_SERIAL_DETECTOR("Nollie 8CH OS3",  DetectNollieCDCControllers, NOLLIERGBOS_3_VID, NOLLIE8_OS2_1_PID);
REGISTER_USB_SERIAL_DETECTOR("Nollie 8 Plus",   DetectNollieCDCControllers, NOLLIERGBOS_3_VID, NOLLIE8_PLUS_PID);
REGISTER_USB_SERIAL_DETECTOR("Nollie 1CH OS3",  DetectNollieCDCControllers, NOLLIERGBOS_3_VID, NOLLIE1_OS2_1_PID);
