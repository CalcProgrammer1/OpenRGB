/*---------------------------------------------------------*\
| HoltekA1E8Controller.cpp                                  |
|                                                           |
|   Driver for Holtek A1E8 mouse (Motospeed V70 3360)       |
|                                                           |
|   Victor Perin (victorperin)                  14 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstring>
#include <thread>
#include "HoltekA1E8Controller.h"
#include "StringUtils.h"

using namespace std::chrono_literals;

HoltekA1E8Controller::HoltekA1E8Controller(hid_device* dev_handle, const char* path, std::string dev_name)
{
    dev         = dev_handle;
    location    = path;
    name        = dev_name;
}

HoltekA1E8Controller::~HoltekA1E8Controller()
{
    hid_close(dev);
}

std::string HoltekA1E8Controller::GetDeviceLocation()
{
    return("HID: " + location);
}

std::string HoltekA1E8Controller::GetNameString()
{
    return(name);
}

std::string HoltekA1E8Controller::GetSerialString()
{
    wchar_t serial_string[128];
    int ret = hid_get_serial_number_string(dev, serial_string, 128);

    if(ret != 0)
    {
        return("");
    }

    return(StringUtils::wstring_to_string(serial_string));
}

/*---------------------------------------------------------*\
| Send an 8 byte command as a feature report:               |
|   [cmd, arg1, arg2, 0, 0, 0, 0, checksum]                 |
| checksum = 0xFF - (sum of the first 7 bytes).             |
| The device answers with a feature report that starts      |
| with the command byte.                                    |
\*---------------------------------------------------------*/
bool HoltekA1E8Controller::SendCommand(unsigned char command, unsigned char arg1, unsigned char arg2, unsigned char* reply)
{
    unsigned char usb_buf[HOLTEK_A1E8_PACKET_SIZE + 1];
    unsigned char checksum = 0;

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = 0x00;
    usb_buf[0x01]   = command;
    usb_buf[0x02]   = arg1;
    usb_buf[0x03]   = arg2;

    for(unsigned int i = 1; i < HOLTEK_A1E8_PACKET_SIZE; i++)
    {
        checksum += usb_buf[i];
    }

    usb_buf[HOLTEK_A1E8_PACKET_SIZE] = 0xFF - checksum;

    if(hid_send_feature_report(dev, usb_buf, sizeof(usb_buf)) < 0)
    {
        return(false);
    }

    std::this_thread::sleep_for(20ms);

    memset(usb_buf, 0x00, sizeof(usb_buf));

    if(hid_get_feature_report(dev, usb_buf, sizeof(usb_buf)) < 0)
    {
        return(false);
    }

    if(reply != NULL)
    {
        memcpy(reply, &usb_buf[1], HOLTEK_A1E8_PACKET_SIZE);
    }

    return(usb_buf[1] == command);
}

unsigned char HoltekA1E8Controller::GetCurrentProfile()
{
    unsigned char reply[HOLTEK_A1E8_PACKET_SIZE];

    if(!SendCommand(HOLTEK_A1E8_CMD_GET_CURRENT_PROFILE, 0x00, 0x00, reply))
    {
        return(HOLTEK_A1E8_PALETTE_PROFILE);
    }

    return(reply[1]);
}

/*---------------------------------------------------------*\
| Read a 128 byte profile, which arrives as two 64 byte     |
| input reports after the read command.                     |
\*---------------------------------------------------------*/
bool HoltekA1E8Controller::ReadProfile(unsigned char profile, unsigned char* data)
{
    unsigned char usb_buf[HOLTEK_A1E8_DATA_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Drop any stale input reports                          |
    \*-----------------------------------------------------*/
    while(hid_read_timeout(dev, usb_buf, sizeof(usb_buf), 0) > 0)
    {
    }

    if(!SendCommand(HOLTEK_A1E8_CMD_GET_PROFILE_DATA, profile, 0x00, NULL))
    {
        return(false);
    }

    for(unsigned int offset = 0; offset < HOLTEK_A1E8_PROFILE_SIZE; offset += HOLTEK_A1E8_DATA_PACKET_SIZE)
    {
        if(hid_read_timeout(dev, usb_buf, sizeof(usb_buf), 500) != HOLTEK_A1E8_DATA_PACKET_SIZE)
        {
            return(false);
        }

        memcpy(&data[offset], usb_buf, HOLTEK_A1E8_DATA_PACKET_SIZE);
    }

    return(true);
}

/*---------------------------------------------------------*\
| Write a 128 byte profile: announce it with a feature      |
| report, then send two 64 byte output reports.  The mouse  |
| stores the profile in its onboard memory.                 |
\*---------------------------------------------------------*/
bool HoltekA1E8Controller::WriteProfile(unsigned char profile, unsigned char* data)
{
    unsigned char usb_buf[HOLTEK_A1E8_DATA_PACKET_SIZE + 1];

    if(!SendCommand(HOLTEK_A1E8_CMD_SET_PROFILE_DATA, profile, HOLTEK_A1E8_PROFILE_SIZE, NULL))
    {
        return(false);
    }

    for(unsigned int offset = 0; offset < HOLTEK_A1E8_PROFILE_SIZE; offset += HOLTEK_A1E8_DATA_PACKET_SIZE)
    {
        usb_buf[0x00] = 0x00;
        memcpy(&usb_buf[1], &data[offset], HOLTEK_A1E8_DATA_PACKET_SIZE);

        if(hid_write(dev, usb_buf, sizeof(usb_buf)) < 0)
        {
            return(false);
        }

        std::this_thread::sleep_for(20ms);
    }

    return(true);
}

/*---------------------------------------------------------*\
| Update the lighting.  Profiles also hold DPI and button   |
| settings, so they are read, patched and only written back |
| when the lighting bytes actually changed.                 |
\*---------------------------------------------------------*/
void HoltekA1E8Controller::SetLighting(unsigned char effect, unsigned char brightness, unsigned char speed, RGBColor* palette)
{
    unsigned char current[HOLTEK_A1E8_PROFILE_SIZE];
    unsigned char updated[HOLTEK_A1E8_PROFILE_SIZE];
    unsigned char profile = GetCurrentProfile();

    /*-----------------------------------------------------*\
    | Palette, stored in profile 0                          |
    \*-----------------------------------------------------*/
    if(palette != NULL)
    {
        if(!ReadProfile(HOLTEK_A1E8_PALETTE_PROFILE, current))
        {
            return;
        }

        memcpy(updated, current, sizeof(updated));

        for(unsigned int i = 0; i < HOLTEK_A1E8_PALETTE_SIZE; i++)
        {
            updated[HOLTEK_A1E8_PALETTE_OFFSET + (i * 3) + 0] = RGBGetRValue(palette[i]);
            updated[HOLTEK_A1E8_PALETTE_OFFSET + (i * 3) + 1] = RGBGetGValue(palette[i]);
            updated[HOLTEK_A1E8_PALETTE_OFFSET + (i * 3) + 2] = RGBGetBValue(palette[i]);
        }

        if(profile == HOLTEK_A1E8_PALETTE_PROFILE)
        {
            updated[HOLTEK_A1E8_EFFECT_OFFSET]      = effect;
            updated[HOLTEK_A1E8_BRIGHTNESS_OFFSET]  = brightness;
            updated[HOLTEK_A1E8_SPEED_OFFSET]       = speed;
        }

        if(memcmp(current, updated, sizeof(updated)) != 0)
        {
            WriteProfile(HOLTEK_A1E8_PALETTE_PROFILE, updated);
        }

        if(profile == HOLTEK_A1E8_PALETTE_PROFILE)
        {
            return;
        }
    }

    /*-----------------------------------------------------*\
    | Effect, brightness and speed, in the active profile   |
    \*-----------------------------------------------------*/
    if(!ReadProfile(profile, current))
    {
        return;
    }

    memcpy(updated, current, sizeof(updated));

    updated[HOLTEK_A1E8_EFFECT_OFFSET]      = effect;
    updated[HOLTEK_A1E8_BRIGHTNESS_OFFSET]  = brightness;
    updated[HOLTEK_A1E8_SPEED_OFFSET]       = speed;

    if(memcmp(current, updated, sizeof(updated)) != 0)
    {
        WriteProfile(profile, updated);
    }
}
