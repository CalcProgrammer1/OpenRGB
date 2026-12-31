/*---------------------------------------------------------*\
| NZXTHue2Controller.cpp                                    |
|                                                           |
|   Driver for NZXT Hue 2                                   |
|                                                           |
|   Adam Honse (calcprogrammer1@gmail.com)      29 Dec 2019 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include "LogManager.h"
#include "NZXTHue2Controller.h"
#include "StringUtils.h"

NZXTHue2Controller::NZXTHue2Controller(hid_device* dev_handle, const char* path, unsigned short dev_pid, std::string dev_name)
{
    dev          = dev_handle;
    location     = path;
    name         = dev_name;
    pid          = dev_pid;
    device_index = NZXT_HUE_2_NUM_DEVICES;

    /*-----------------------------------------------------*\
    | Loop through all known devices to look for a PID      |
    | match                                                 |
    \*-----------------------------------------------------*/
    for(unsigned int i = 0; i < NZXT_HUE_2_NUM_DEVICES; i++)
    {
        if(nzxt_hue2_device_list[i]->pid == dev_pid)
        {
            /*---------------------------------------------*\
            | Set device index                              |
            \*---------------------------------------------*/
            device_index = i;
            break;
        }
    }

    if(!IsDeviceSupported())
    {
        return;
    }

    packet_size      = nzxt_hue2_device_list[device_index]->packet_size;
    protocol         = nzxt_hue2_device_list[device_index]->protocol;
    num_fan_channels = nzxt_hue2_device_list[device_index]->num_fan_channels;
    num_rgb_channels = nzxt_hue2_device_list[device_index]->num_rgb_channels;

    SendFirmwareRequest();
    UpdateDeviceList();

    fan_cmd.resize(num_fan_channels);
    fan_rpm.resize(num_fan_channels);
    UpdateStatus();
}

NZXTHue2Controller::~NZXTHue2Controller()
{
    hid_close(dev);
}

unsigned int NZXTHue2Controller::GetDeviceIndex()
{
    return(device_index);
}

bool NZXTHue2Controller::IsDeviceSupported()
{
    return(device_index < NZXT_HUE_2_NUM_DEVICES);
}

unsigned char NZXTHue2Controller::GetFanCommand
    (
    unsigned char   fan_channel
    )
{
    return(fan_cmd[fan_channel]);
}

unsigned short NZXTHue2Controller::GetFanRPM
    (
    unsigned char   fan_channel
    )
{
    return(fan_rpm[fan_channel]);
}

std::string NZXTHue2Controller::GetLocation()
{
    return("HID: " + location);
}

std::string NZXTHue2Controller::GetName()
{
    return(name);
}

unsigned short NZXTHue2Controller::GetPID()
{
    return(pid);
}

nzxt_hue2_protocol NZXTHue2Controller::GetProtocol()
{
    return(protocol);
}

unsigned int NZXTHue2Controller::GetNumFanChannels()
{
    return(num_fan_channels);
}

unsigned int NZXTHue2Controller::GetNumRGBChannels()
{
    return(num_rgb_channels);
}

std::string NZXTHue2Controller::GetFirmwareVersion()
{
    return(firmware_version);
}

std::string NZXTHue2Controller::GetSerialString()
{
    wchar_t serial_string[128];
    int ret = hid_get_serial_number_string(dev, serial_string, 128);

    if(ret != 0)
    {
        return("");
    }

    return(StringUtils::wstring_to_string(serial_string));
}

void NZXTHue2Controller::SendFan
    (
        unsigned char       port,
        unsigned char       /*mode*/,
        unsigned char       speed
    )
{
    unsigned char usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up RGB packet                                     |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x62;
    usb_buf[0x01]   = 0x01;
    usb_buf[0x02]   = 1 << port;
    usb_buf[port + 3] = speed;

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    hid_write(dev, usb_buf, packet_size);
    hid_read(dev, usb_buf, packet_size);
}

void NZXTHue2Controller::UpdateDeviceList()
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];
    unsigned int    ret_val = 0;

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Device Information Request packet              |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x20;
    usb_buf[0x01]   = 0x03;

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    hid_write(dev, usb_buf, packet_size);

    /*-----------------------------------------------------*\
    | Receive packets until 0x21 0x03 is received, bailing  |
    | out after the retry cap rather than looping forever   |
    | if it never arrives. A plain blocking hid_read() has  |
    | no timeout of its own, so hid_read_timeout() is what  |
    | actually bounds this - a bare retry count does not,   |
    | since a device that goes silent (rather than replying |
    | with the wrong packet) would still block forever on   |
    | the very first call.                                  |
    \*-----------------------------------------------------*/
    int retries = 0;
    do
    {
        ret_val = hid_read_timeout(dev, usb_buf, packet_size, NZXT_HUE_2_DEVICE_LIST_READ_TIMEOUT_MS);
        retries++;
    } while( ((ret_val != packet_size) || (usb_buf[0] != 0x21) || (usb_buf[1] != 0x03)) && retries < NZXT_HUE_2_DEVICE_LIST_MAX_RETRIES );

    if((ret_val != packet_size) || (usb_buf[0] != 0x21) || (usb_buf[1] != 0x03))
    {
        memset(usb_buf, 0x00, sizeof(usb_buf));
    }

    for(unsigned int chan = 0; chan < num_rgb_channels; chan++)
    {
        unsigned int start = 0x0F + (6 * chan);
        unsigned int num_leds_on_channel = 0;

        for(int dev = 0; dev < 6; dev++)
        {
            unsigned int num_leds_in_device = 0;

            switch(usb_buf[start + dev])
            {
            case 0x01: //Hue 1 strip
                num_leds_in_device = 10;
                break;

            case 0x02: //Aer 1 fan
                num_leds_in_device = 8;
                break;

            case 0x04: //Hue 2 strip (10 LEDs)
                num_leds_in_device = 10;
                break;

            case 0x05: //Hue 2 strip (8 LEDs)
                num_leds_in_device = 8;
                break;

            case 0x06: //Hue 2 strip (6 LEDs)
                num_leds_in_device = 6;
                break;

            case 0x08: //Hue 2 Cable Comb (14 LEDs)
                num_leds_in_device = 14;
                break;

            case 0x09: //Hue 2 Underglow (300mm) (15 LEDs)
                num_leds_in_device = 15;
                break;

            case 0x0A: //Hue 2 Underglow (200mm) (10 LEDs)
                num_leds_in_device = 10;
                break;

            case 0x0B: //Aer 2 fan (120mm)
                num_leds_in_device = 8;
                break;

            case 0x0C: //Aer 2 fan (140mm)
                num_leds_in_device = 8;
                break;

            case 0x10: //Kraken X3 ring
                num_leds_in_device = 8;
                break;

            case 0x11: //Kraken X3 logo
                num_leds_in_device = 1;
                break;

            case 0x13: //F120 RGB fan (120mm)
                num_leds_in_device = 18;
                break;

            case 0x14: //F140 RGB fan (140mm)
                num_leds_in_device = 18;
                break;

            case 0x15: //F120 RGB Duo fan (120mm)
                num_leds_in_device = 20;
                break;

            case 0x16: //F140 RGB Duo fan (140mm)
                num_leds_in_device = 20;
                break;

            case 0x17: //F120 RGB Core fan (120mm)
                num_leds_in_device = 8;
                break;

            case 0x18: //F140 RGB Core fan (140mm)
                num_leds_in_device = 8;
                break;

            case 0x19: //F120 RGB Core fan case version (120mm)
                num_leds_in_device = 8;
                break;

            case 0x1C: //F280 RGB Core Fan Case Version (280mm)
            num_leds_in_device = 16;
            break;

            case 0x1D: //F360 RGB Core Fan Case Version (360mm)
                num_leds_in_device = 24;
                break;

            case 0x1E: //Kraken Elite Ring
                num_leds_in_device = 24;
                break;

            case 0x1F: //F420 RGB
                num_leds_in_device = 24;
                break;

            case 0x2A: //Kraken 2024 Plus fans (3x8)
                num_leds_in_device = 24;
                break;

            case 0x33: //Control Hub Lite fan (8 LEDs)
                if(pid == NZXT_CONTROL_HUB_LITE_PID)
                {
                    num_leds_in_device = 8;
                }
                break;

            case 0x3E: //Control Hub Lite fans (3x8)
                if(pid == NZXT_CONTROL_HUB_LITE_PID)
                {
                    num_leds_in_device = 24;
                }
                break;

            default:
                break;
            }

            channel_dev_ids[chan][dev] = usb_buf[start + dev];
            channel_dev_szs[chan][dev] = num_leds_in_device;

            LOG_DEBUG("[NZXT Hue 2] %d: Device ID: %02X LEDs: %d", dev, usb_buf[start + dev], num_leds_in_device);

            num_leds_on_channel += num_leds_in_device;
        }

        if((protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS) && (num_leds_on_channel == 0))
        {
            LOG_WARNING("[NZXT Hue 2] Unknown accessory ID %02X on channel %u, assuming 3x8 LEDs", channel_dev_ids[chan][0], chan);
            channel_dev_ids[chan][0] = 0x2A;
            channel_dev_szs[chan][0] = 24;
            num_leds_on_channel      = 24;
        }

        channel_leds[chan] = num_leds_on_channel;
    }
}

void NZXTHue2Controller::UpdateStatus()
{
    unsigned char usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];
    unsigned int  ret_val = 0;

    if(false)//num_fan_channels > 0)
    {
        /*-----------------------------------------------------*\
        | Zero out buffer                                       |
        \*-----------------------------------------------------*/
        memset(usb_buf, 0, sizeof(usb_buf));

        /*-----------------------------------------------------*\
        | Read packet                                           |
        \*-----------------------------------------------------*/
        do
        {
            ret_val = hid_read(dev, usb_buf, packet_size);
        } while( (ret_val != packet_size) || (usb_buf[0] != 0x67) || (usb_buf[1] != 0x02) );

        /*-----------------------------------------------------*\
        | Extract fan information                               |
        \*-----------------------------------------------------*/
        for(unsigned int fan_idx = 0; fan_idx < num_fan_channels; fan_idx++)
        {
            unsigned char  cmd;
            unsigned short rpm;

            cmd = usb_buf[40 + fan_idx];
            rpm = ( usb_buf[25 + (2 * fan_idx)] << 8 ) | usb_buf[24 + (2 * fan_idx)];

            fan_cmd[fan_idx] = cmd;
            fan_rpm[fan_idx] = rpm;
        }
    }
}

void NZXTHue2Controller::SetChannelEffect
    (
    unsigned char   channel,
    unsigned char   mode,
    unsigned char   speed,
    bool            direction,
    RGBColor *      colors,
    unsigned int    num_colors
    )
{
    unsigned char color_data[48];

    memset(color_data, 0x00, sizeof(color_data));

    if(num_colors > 16)
    {
        num_colors = 16;
    }

    /*-----------------------------------------------------*\
    | Fill in color data (up to 16 colors)                  |
    \*-----------------------------------------------------*/
    for (std::size_t idx = 0; idx < num_colors; idx++)
    {
        int pixel_idx = (int)idx * 3;
        RGBColor color = colors[idx];
        color_data[pixel_idx + 0x00] = RGBGetGValue(color);
        color_data[pixel_idx + 0x01] = RGBGetRValue(color);
        color_data[pixel_idx + 0x02] = RGBGetBValue(color);
    }

    /*-----------------------------------------------------*\
    | Send effect packet                                    |
    \*-----------------------------------------------------*/
    switch(protocol)
    {
    case NZXT_HUE_2_PROTOCOL_2024_PLUS:
        if((mode == HUE_2_MODE_FIXED) || (mode == HUE_2_MODE_MARQUEE))
        {
            unsigned char   buffer_data[120];
            unsigned int    led_count   = channel_leds[channel];
            unsigned char   animation   = 0x01;
            unsigned char   anim_speed  = 0x00;

            if(led_count > 40)
            {
                led_count = 40;
            }

            if(mode == HUE_2_MODE_MARQUEE)
            {
                led_count   = 4;
                animation   = 0x02;
                anim_speed  = 0x33;
            }

            for(unsigned int idx = 0; idx < led_count; idx++)
            {
                memcpy(&buffer_data[idx * 3], &color_data[0], 3);
            }

            SendBuffer2024Plus(channel, (unsigned char)led_count, &buffer_data[0]);
            SendApply2024Plus(channel, animation, anim_speed, direction);
        }
        else
        {
            SendEffect2023(channel, mode, speed, direction, num_colors, &color_data[0]);
        }
        break;

    case NZXT_HUE_2_PROTOCOL_2023:
        SendEffect2023(channel, mode, speed, direction, num_colors, &color_data[0]);
        break;

    case NZXT_HUE_2_PROTOCOL_LEGACY:
    default:
        SendEffect(channel, mode, speed, direction, num_colors, &color_data[0]);
        break;
    }
}

void NZXTHue2Controller::SetChannelLEDs
    (
    unsigned char   channel,
    RGBColor *      colors,
    unsigned int    num_colors
    )
{
    unsigned char color_data[120];

    if(num_colors > 40)
    {
        num_colors = 40;
    }

    /*-----------------------------------------------------*\
    | Fill in color data (up to 40 colors)                  |
    \*-----------------------------------------------------*/
    for (std::size_t idx = 0; idx < num_colors; idx++)
    {
        int pixel_idx = (int)idx * 3;
        RGBColor color = colors[idx];
        color_data[pixel_idx + 0x00] = RGBGetGValue(color);
        color_data[pixel_idx + 0x01] = RGBGetRValue(color);
        color_data[pixel_idx + 0x02] = RGBGetBValue(color);
    }

    if(protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS)
    {
        SendDirect2024Plus(channel, (unsigned char)num_colors, &color_data[0]);
        return;
    }

    /*-----------------------------------------------------*\
    | Send first group of color data                        |
    \*-----------------------------------------------------*/
    unsigned char first_color_count = (num_colors > 20) ? 20 : (unsigned char)num_colors;
    SendDirect(channel, 0, first_color_count, &color_data[0]);

    /*-----------------------------------------------------*\
    | Send second group of color data if necessary          |
    \*-----------------------------------------------------*/
    if(num_colors > 20)
    {
        SendDirect(channel, 1, (unsigned char)(num_colors - 20), &color_data[60]);
    }

    /*-----------------------------------------------------*\
    | Send apply packet                                     |
    \*-----------------------------------------------------*/
    SendApply(channel);
}

/*-------------------------------------------------------------------------------------------------*\
| Private packet sending functions.                                                                 |
\*-------------------------------------------------------------------------------------------------*/

void NZXTHue2Controller::SendApply
    (
    unsigned char   channel
    )
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Apply packet                                   |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x22;
    usb_buf[0x01]   = 0xA0;
    usb_buf[0x02]   = (unsigned char)(1 << channel);
    usb_buf[0x04]   = 0x01;
    usb_buf[0x07]   = 0x28;
    usb_buf[0x0A]   = 0x80;
    usb_buf[0x0C]   = 0x32;
    usb_buf[0x0F]   = 0x01;

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    SendPacket(usb_buf);
}

void NZXTHue2Controller::SendDirect
    (
    unsigned char   channel,
    unsigned char   group,
    unsigned char   color_count,
    unsigned char*  color_data
    )
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Direct packet                                  |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x22;
    usb_buf[0x01]   = 0x10 | group;
    usb_buf[0x02]   = (unsigned char)(1 << channel);
    usb_buf[0x03]   = 0x00;

    /*-----------------------------------------------------*\
    | Copy in color data bytes                              |
    \*-----------------------------------------------------*/
    memcpy(&usb_buf[0x04], color_data, color_count * 3);

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    SendPacket(usb_buf);
}

void NZXTHue2Controller::SendEffect
    (
    unsigned char   channel,
    unsigned char   mode,
    unsigned char   speed,
    bool            direction,
    unsigned char   color_count,
    unsigned char*  color_data
    )
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Effect packet                                  |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x28;
    usb_buf[0x01]   = 0x03;
    usb_buf[0x02]   = (unsigned char)(1 << channel);
    usb_buf[0x03]   = 0x28;

    /*-----------------------------------------------------*\
    | Set mode in USB packet                                |
    \*-----------------------------------------------------*/
    usb_buf[0x04]   = mode;

    /*-----------------------------------------------------*\
    | Set speed in USB packet                               |
    \*-----------------------------------------------------*/
    usb_buf[0x05]   = speed;

    /*-----------------------------------------------------*\
    | Set moving flag to true in USB packet                 |
    \*-----------------------------------------------------*/
    usb_buf[0x06]   = true;

    /*-----------------------------------------------------*\
    | Set direction in USB packet                           |
    \*-----------------------------------------------------*/
    usb_buf[0x07]   = direction ? 0x01 : 0x00;

    /*-----------------------------------------------------*\
    | Set color count in USB packet                         |
    \*-----------------------------------------------------*/
    usb_buf[0x08]   = color_count;

    /*-----------------------------------------------------*\
    | Copy in color data bytes                              |
    \*-----------------------------------------------------*/
    memcpy(&usb_buf[0x0A], color_data, color_count * 3);

    SendPacket(usb_buf);
}

void NZXTHue2Controller::SendEffect2023
    (
    unsigned char   channel,
    unsigned char   mode,
    unsigned char   speed,
    bool            direction,
    unsigned char   color_count,
    unsigned char*  color_data
    )
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];
    unsigned char   speed_data[2] = { 0x32, 0x00 };
    unsigned char   mode_modifier = 0x00;
    unsigned char   mode_size     = 0x03;
    unsigned char   dir_byte      = direction ? 0x02 : 0x00;

    memset(usb_buf, 0x00, sizeof(usb_buf));

    if(speed > HUE_2_SPEED_FASTEST)
    {
        speed = HUE_2_SPEED_NORMAL;
    }

    switch(mode)
    {
    case HUE_2_MODE_FADING:
        {
        const unsigned char values[5][2] = { {0x50, 0x00}, {0x3C, 0x00}, {0x28, 0x00}, {0x14, 0x00}, {0x0A, 0x00} };
        speed_data[0] = values[speed][0];
        speed_data[1] = values[speed][1];
        mode_modifier = 0x08;
        if(protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS)
        {
            dir_byte = 0x00;
        }
        }
        break;

    case HUE_2_MODE_SPECTRUM:
    case HUE_2_MODE_RAINBOW_FLOW:
    case HUE_2_MODE_RAINBOW_PULSE:
        {
        const unsigned char values[5][2] = { {0x5E, 0x01}, {0x2C, 0x01}, {0xFA, 0x00}, {0x96, 0x00}, {0x50, 0x00} };
        speed_data[0] = values[speed][0];
        speed_data[1] = values[speed][1];
        }
        break;

    case HUE_2_MODE_COVER_MARQUEE:
    case HUE_2_MODE_SUPER_RAINBOW:
        if(protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS)
        {
            const unsigned char values[5][2] = { {0xD2, 0x00}, {0xB4, 0x00}, {0x96, 0x00}, {0x5A, 0x00}, {0x30, 0x00} };
            speed_data[0] = values[speed][0];
            speed_data[1] = values[speed][1];
        }
        else if(mode == HUE_2_MODE_SUPER_RAINBOW)
        {
            const unsigned char values[5][2] = { {0x5E, 0x01}, {0x2C, 0x01}, {0xFA, 0x00}, {0x96, 0x00}, {0x50, 0x00} };
            speed_data[0] = values[speed][0];
            speed_data[1] = values[speed][1];
        }
        break;

    case HUE_2_MODE_ALTERNATING:
        if(protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS)
        {
            const unsigned char values[5][2] = { {0xBC, 0x02}, {0x58, 0x02}, {0xF4, 0x01}, {0x2C, 0x01}, {0xA0, 0x00} };
            speed_data[0] = values[speed][0];
            speed_data[1] = values[speed][1];
            mode_size     = 0x04;
            dir_byte      = 0x01;
        }
        else
        {
            const unsigned char values[5][2] = { {0x40, 0x06}, {0x14, 0x05}, {0xE8, 0x03}, {0x20, 0x03}, {0x58, 0x02} };
            speed_data[0] = values[speed][0];
            speed_data[1] = values[speed][1];
        }
        break;

    case HUE_2_MODE_PULSING:
    case HUE_2_MODE_STARRY_NIGHT:
        {
        const unsigned char values[5][2] = { {0x19, 0x00}, {0x14, 0x00}, {0x0F, 0x00}, {0x07, 0x00}, {0x04, 0x00} };
        speed_data[0] = values[speed][0];
        speed_data[1] = values[speed][1];
        mode_modifier = (mode == HUE_2_MODE_PULSING) ? 0x08 : 0x00;
        if(protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS)
        {
            dir_byte = (mode == HUE_2_MODE_STARRY_NIGHT) ? 0x01 : 0x00;
        }
        }
        break;

    case HUE_2_MODE_BREATHING:
        {
        const unsigned char values[5][2] = { {0x28, 0x00}, {0x1E, 0x00}, {0x14, 0x00}, {0x0A, 0x00}, {0x04, 0x00} };
        speed_data[0] = values[speed][0];
        speed_data[1] = values[speed][1];
        mode_modifier = 0x08;
        if(protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS)
        {
            dir_byte = 0x00;
        }
        }
        break;

    case HUE_2_MODE_CANDLE:
        if(protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS)
        {
            const unsigned char values[5][2] = { {0x46, 0x00}, {0x3C, 0x00}, {0x32, 0x00}, {0x1E, 0x00}, {0x10, 0x00} };
            speed_data[0] = values[speed][0];
            speed_data[1] = values[speed][1];
            dir_byte      = 0x00;
        }
        break;

    case HUE_2_MODE_TAI_CHI:
    case HUE_2_MODE_WATER_COOLER:
        {
        const unsigned char values[5][2] = { {0x2A, 0x00}, {0x24, 0x00}, {0x1E, 0x00}, {0x12, 0x00}, {0x0A, 0x00} };
        speed_data[0] = values[speed][0];
        speed_data[1] = values[speed][1];
        mode_modifier = 0x05;
        dir_byte      = 0x00;
        }
        break;

    case HUE_2_MODE_LOADING:
        {
        const unsigned char values[5][2] = { {0x0E, 0x00}, {0x0C, 0x00}, {0x0A, 0x00}, {0x06, 0x00}, {0x03, 0x00} };
        speed_data[0] = values[speed][0];
        speed_data[1] = values[speed][1];
        mode_modifier = 0x04;
        dir_byte      = 0x00;
        }
        break;

    default:
        break;
    }

    usb_buf[0x00]   = 0x2A;
    usb_buf[0x01]   = 0x04;
    usb_buf[0x02]   = (unsigned char)(1 << channel);
    usb_buf[0x03]   = usb_buf[0x02];
    usb_buf[0x04]   = mode;
    usb_buf[0x05]   = speed_data[0];
    usb_buf[0x06]   = speed_data[1];

    memcpy(&usb_buf[0x07], color_data, color_count * 3);

    usb_buf[0x37]   = dir_byte;
    usb_buf[0x38]   = color_count;
    usb_buf[0x39]   = mode_modifier;
    usb_buf[0x3A]   = (protocol == NZXT_HUE_2_PROTOCOL_2024_PLUS) ? (unsigned char)channel_leds[channel] : 0x08;
    usb_buf[0x3B]   = mode_size;

    SendPacket(usb_buf);
}

void NZXTHue2Controller::SendApply2024Plus
    (
    unsigned char   channel,
    unsigned char   animation,
    unsigned char   speed,
    bool            direction
    )
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Apply packet                                   |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x26;
    usb_buf[0x01]   = 0x06;
    usb_buf[0x02]   = (unsigned char)(1 << channel);
    usb_buf[0x04]   = animation;
    usb_buf[0x05]   = speed;
    usb_buf[0x07]   = (unsigned char)channel_leds[channel];
    usb_buf[0x08]   = direction ? 0x01 : 0x00;
    usb_buf[0x0A]   = 0x80;
    usb_buf[0x0C]   = 0x32;
    usb_buf[0x0F]   = 0x01;

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    SendPacket(usb_buf);
}

void NZXTHue2Controller::SendBuffer2024Plus
    (
    unsigned char   channel,
    unsigned char   color_count,
    unsigned char*  color_data
    )
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Buffer packet                                  |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x26;
    usb_buf[0x01]   = 0x04;
    usb_buf[0x02]   = (unsigned char)(1 << channel);
    usb_buf[0x03]   = 0x00;

    /*-----------------------------------------------------*\
    | Copy in color data bytes                              |
    \*-----------------------------------------------------*/
    memcpy(&usb_buf[0x04], color_data, color_count * 3);

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    SendPacket(usb_buf);
}

void NZXTHue2Controller::SendDirect2024Plus
    (
    unsigned char   channel,
    unsigned char   color_count,
    unsigned char*  color_data
    )
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Direct packet                                  |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x26;
    usb_buf[0x01]   = 0x14;
    usb_buf[0x02]   = (unsigned char)(1 << channel);
    usb_buf[0x03]   = (unsigned char)(1 << channel);

    /*-----------------------------------------------------*\
    | Copy in color data bytes                              |
    \*-----------------------------------------------------*/
    memcpy(&usb_buf[0x04], color_data, color_count * 3);

    /*-----------------------------------------------------*\
    | Send packet                                           |
    \*-----------------------------------------------------*/
    SendPacket(usb_buf);
}

void NZXTHue2Controller::SendFirmwareRequest()
{
    unsigned char   usb_buf[NZXT_HUE_2_MAX_PACKET_SIZE];
    unsigned int    ret_val = 0;

    /*-----------------------------------------------------*\
    | Zero out buffer                                       |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    /*-----------------------------------------------------*\
    | Set up Firmware Request packet                        |
    \*-----------------------------------------------------*/
    usb_buf[0x00]   = 0x10;
    usb_buf[0x01]   = 0x01;

    hid_write(dev, usb_buf, packet_size);

    /*-----------------------------------------------------*\
    | Receive packets until 0x11 0x01 is received           |
    \*-----------------------------------------------------*/
    do
    {
        ret_val = hid_read(dev, usb_buf, packet_size);
    } while( (ret_val != packet_size) || (usb_buf[0] != 0x11) || (usb_buf[1] != 0x01) );

    snprintf(firmware_version, 16, "%u.%u.%u", usb_buf[0x11], usb_buf[0x12], usb_buf[0x13]);
}

void NZXTHue2Controller::SendPacket
    (
    unsigned char*  usb_buf
    )
{
    hid_write(dev, usb_buf, packet_size);

    if(packet_size == NZXT_HUE_2_PACKET_SIZE_512)
    {
        unsigned char   cmd     = usb_buf[0x00];
        unsigned char   subcmd  = usb_buf[0x01];
        unsigned char   resp_buf[NZXT_HUE_2_MAX_PACKET_SIZE];

        for(int retries = 0; retries < 5; retries++)
        {
            int ret_val = hid_read_timeout(dev, resp_buf, packet_size, 100);

            if(ret_val <= 0)
            {
                break;
            }

            if((ret_val > 0x0F) && (resp_buf[0x00] == 0xFF) && (resp_buf[0x01] == 0x01) && (resp_buf[0x0E] == cmd) && (resp_buf[0x0F] == subcmd))
            {
                return;
            }
        }
    }
}
