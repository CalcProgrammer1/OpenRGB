/*---------------------------------------------------------*\
| MSIFunctionLEDSuperIOController.h                         |
|                                                           |
|   Driver for MSI motherboard Super-IO function LEDs       |
|                                                           |
|   MegaBytesMe                                 06 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>

enum msi_function_led_mode : unsigned char
{
    MSI_FUNCTION_LED_MODE_STEADY    = 0x00,
    MSI_FUNCTION_LED_MODE_OFF       = 0x01,
    MSI_FUNCTION_LED_MODE_BREATHING = 0x09,
};

class MSIFunctionLEDSuperIOController
{
public:
    MSIFunctionLEDSuperIOController(int sio_port, std::string device_name);
    ~MSIFunctionLEDSuperIOController();

    std::string GetDeviceName();
    std::string GetDeviceLocation();
    bool        SetMode(msi_function_led_mode mode);

private:
    int         sio_addr;
    std::string name;
};
