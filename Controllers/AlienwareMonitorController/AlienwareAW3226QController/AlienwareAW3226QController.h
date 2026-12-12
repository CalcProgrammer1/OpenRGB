/*---------------------------------------------------------*\
| AlienwareAW3226QController.h                              |
|                                                           |
|   Driver for the Alienware AW3226Q monitor                |
|                                                           |
|   BlazeBlaster                                11 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <hidapi.h>

/*---------------------------------------------------------*\
| LED masks                                                 |
\*---------------------------------------------------------*/
#define ALIENWARE_AW3226Q_LED_LOGO                  0x01
#define ALIENWARE_AW3226Q_LED_POWER_BUTTON          0x08

class AlienwareAW3226QController
{
public:
    AlienwareAW3226QController(hid_device* dev_handle, const char* path, std::string dev_name);
    ~AlienwareAW3226QController();

    std::string GetLocation();
    std::string GetName();
    std::string GetSerialString();

    void        SendColor(unsigned char led_mask, unsigned char red, unsigned char grn, unsigned char blu);

private:
    hid_device* dev;
    std::string location;
    std::string name;

    static unsigned char ComputeChecksum(const unsigned char* cmd, unsigned int length);
};
