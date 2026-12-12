/*---------------------------------------------------------*\
| AlienwareAW3226QController.cpp                            |
|                                                           |
|   Driver for the Alienware AW3226Q monitor                |
|                                                           |
|   BlazeBlaster                                11 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstring>
#include <thread>

#include "AlienwareAW3226QController.h"
#include "StringUtils.h"

/*---------------------------------------------------------*\
| The monitor uses 192 byte reports with report ID 0.  The  |
| color command is a DDC/CI style message placed at offset  |
| 0x40, behind a fixed header.  Unlike the AW3423DWF, no    |
| login packet is needed and the login packet is rejected.  |
\*---------------------------------------------------------*/
#define ALIENWARE_AW3226Q_REPORT_SIZE               192
#define ALIENWARE_AW3226Q_COMMAND_OFFSET            0x40
#define ALIENWARE_AW3226Q_CHECKSUM_SEED             0x6E
#define ALIENWARE_AW3226Q_BRIGHTNESS                0x64

/*---------------------------------------------------------*\
| The monitor drops a command that arrives too soon after   |
| the previous one.  Testing showed 100ms was not enough    |
| and 150ms was, so wait 200ms after each command.          |
\*---------------------------------------------------------*/
#define ALIENWARE_AW3226Q_COMMAND_DELAY_MS          200

AlienwareAW3226QController::AlienwareAW3226QController(hid_device* dev_handle, const char* path, std::string dev_name)
{
    dev         = dev_handle;
    location    = path;
    name        = dev_name;
}

AlienwareAW3226QController::~AlienwareAW3226QController()
{
    hid_close(dev);
}

std::string AlienwareAW3226QController::GetLocation()
{
    return("HID: " + location);
}

std::string AlienwareAW3226QController::GetName()
{
    return(name);
}

std::string AlienwareAW3226QController::GetSerialString()
{
    wchar_t serial[256];

    if(hid_get_serial_number_string(dev, serial, 256) >= 0)
    {
        std::wstring ws(serial);

        return(StringUtils::wstring_to_string(ws));
    }

    return("");
}

void AlienwareAW3226QController::SendColor(unsigned char led_mask, unsigned char red, unsigned char grn, unsigned char blu)
{
    unsigned char   usb_buf[ALIENWARE_AW3226Q_REPORT_SIZE + 1];
    unsigned char*  cmd;

    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Report ID                                             |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x00;

    /*-----------------------------------------------------*\
    | Header                                                |
    \*-----------------------------------------------------*/
    usb_buf[0x01]   = 0x40;
    usb_buf[0x02]   = 0xC6;
    usb_buf[0x07]   = 0x0A;
    usb_buf[0x09]   = 0x6E;
    usb_buf[0x0B]   = 0x82;

    /*-----------------------------------------------------*\
    | Set color command                                     |
    \*-----------------------------------------------------*/
    cmd             = &usb_buf[1 + ALIENWARE_AW3226Q_COMMAND_OFFSET];

    cmd[0]          = 0x51;
    cmd[1]          = 0x87;
    cmd[2]          = 0xD0;
    cmd[3]          = 0x04;
    cmd[4]          = led_mask;
    cmd[5]          = red;
    cmd[6]          = grn;
    cmd[7]          = blu;
    cmd[8]          = ALIENWARE_AW3226Q_BRIGHTNESS;

    cmd[9]          = ComputeChecksum(cmd, 9);

    hid_write(dev, usb_buf, sizeof(usb_buf));

    std::this_thread::sleep_for(std::chrono::milliseconds(ALIENWARE_AW3226Q_COMMAND_DELAY_MS));
}

/*---------------------------------------------------------*\
| The checksum is the seed XORed with each command byte     |
\*---------------------------------------------------------*/
unsigned char AlienwareAW3226QController::ComputeChecksum(const unsigned char* cmd, unsigned int length)
{
    unsigned char checksum = ALIENWARE_AW3226Q_CHECKSUM_SEED;

    for(unsigned int i = 0; i < length; i++)
    {
        checksum ^= cmd[i];
    }

    return(checksum);
}
