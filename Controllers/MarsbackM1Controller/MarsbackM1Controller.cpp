/*---------------------------------------------------------*\
| MarsbackM1Controller.cpp                                  |
|                                                           |
|   Driver for Marsback M1 keyboard                         |
|                                                           |
|   Kasper24                                    08 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <string.h>
#include "LogManager.h"
#include "MarsbackM1Controller.h"
#include "StringUtils.h"

#define MARSBACK_M1_REPORT_ID                       0x04
#define MARSBACK_M1_REPORT_SIZE                     (MARSBACK_M1_PACKET_SIZE + 1)

/*---------------------------------------------------------*\
| Packet header bytes                                       |
\*---------------------------------------------------------*/
#define MARSBACK_M1_PACKET_HEADER                   0x08
#define MARSBACK_M1_PACKET_HEADER_ACK               0x04
#define MARSBACK_M1_COMMAND_READ                    0x00
#define MARSBACK_M1_COMMAND_SETTINGS                0x02
#define MARSBACK_M1_COMMAND_BACKLIGHT_MODE          0x05
#define MARSBACK_M1_COMMAND_KEY_COLOR               0x08
#define MARSBACK_M1_COMMAND_UNDERGLOW_MODE          0x0B
#define MARSBACK_M1_COMMAND_SAVE                    0xF2
#define MARSBACK_M1_REPLY_SAVE_DONE                 0xFE

/*---------------------------------------------------------*\
| Key color packet values                                   |
\*---------------------------------------------------------*/
#define MARSBACK_M1_KEY_REGION_SINGLE               0x01
#define MARSBACK_M1_KEY_ACTIVE                      0x01
#define MARSBACK_M1_KEY_MODE_STATIC                 0x01

/*---------------------------------------------------------*\
| Settings readback                                         |
|                                                           |
| A read request names a block; the device answers with     |
| numbered reply chunks and expects an acknowledgement      |
| after each one.  Reply layout (after XOR decoding):       |
|   2       Block                                           |
|   3       Total number of chunks                          |
|   5       Chunk number, starting at 1                     |
|   7       Data length of the last chunk                   |
|   8-19    Data                                            |
| The settings block is 16 bytes in two chunks, matching    |
| bytes 2-17 of the settings packet.                        |
\*---------------------------------------------------------*/
#define MARSBACK_M1_READ_BLOCK_SETTINGS             0x01
#define MARSBACK_M1_REPLY_BLOCK_OFFSET              2
#define MARSBACK_M1_REPLY_CHUNK_OFFSET              5
#define MARSBACK_M1_REPLY_DATA_OFFSET               8
#define MARSBACK_M1_REPLY_DATA_SIZE                 12
#define MARSBACK_M1_SETTINGS_READ_SIZE              16
#define MARSBACK_M1_SETTINGS_READ_OFFSET            2
#define MARSBACK_M1_READ_TIMEOUT_MS                 100
#define MARSBACK_M1_READ_ATTEMPTS                   4
#define MARSBACK_M1_SAVE_TIMEOUT_MS                 1000
#define MARSBACK_M1_MAX_QUEUED_REPORTS              64

/*---------------------------------------------------------*\
| Every packet is XORed with this mask before sending       |
\*---------------------------------------------------------*/
static const unsigned char xor_mask[MARSBACK_M1_PACKET_SIZE] =
{
    0x8E, 0x96, 0xCE, 0x6A, 0xF2, 0x72, 0x99, 0x48, 0x58, 0x61,
    0x27, 0x58, 0xE8, 0x9A, 0x7F, 0x01, 0x95, 0xEE, 0xED, 0x2F
};

/*---------------------------------------------------------*\
| Replies from the device use a different XOR mask          |
\*---------------------------------------------------------*/
static const unsigned char reply_xor_mask[MARSBACK_M1_PACKET_SIZE] =
{
    0x62, 0x6D, 0x64, 0x66, 0x3F, 0x2E, 0xF0, 0x43, 0x0A, 0x41,
    0xEA, 0x8F, 0x2B, 0xFC, 0xE0, 0xE7, 0xD5, 0x52, 0x7B, 0xA5
};

/*---------------------------------------------------------*\
| Settings packet layout.  The driver changes only the      |
| backlight brightness (4), underglow brightness (6) and    |
| lighting layer flags (8); the other bytes are read from   |
| the device before each write and sent back unchanged.     |
|   0-1     Packet header and settings command              |
|   2       Connection mode, 0x0F for USB                   |
|   3       Key memory slot                                 |
|   5       Unused                                          |
|   7       Backlink (underglow sync)                       |
|   9       Key delay                                       |
|   10-13   Key press effect ARGB and spread speeds         |
|   14-15   Custom Breathing and Gradient speeds            |
|   16      Sync mode                                       |
|   17      Unknown                                         |
|   18-19   Unused, always zero                             |
\*---------------------------------------------------------*/
#define MARSBACK_M1_SETTINGS_BRIGHTNESS_OFFSET      4
#define MARSBACK_M1_SETTINGS_UNDERGLOW_OFFSET       6
#define MARSBACK_M1_SETTINGS_LAYERS_OFFSET          8

MarsbackM1Controller::MarsbackM1Controller(hid_device* dev_handle, const hid_device_info& info, std::string dev_name)
{
    dev                 = dev_handle;
    location            = info.path;
    name                = dev_name;
    write_failed        = false;
}

MarsbackM1Controller::~MarsbackM1Controller()
{
    hid_close(dev);
}

std::string MarsbackM1Controller::GetDeviceLocation()
{
    return("HID: " + location);
}

std::string MarsbackM1Controller::GetNameString()
{
    return(name);
}

std::string MarsbackM1Controller::GetSerialString()
{
    wchar_t serial_string[128];
    int ret = hid_get_serial_number_string(dev, serial_string, 128);

    if(ret != 0)
    {
        return("");
    }

    return(StringUtils::wstring_to_string(serial_string));
}

bool MarsbackM1Controller::SetKeyColor(unsigned char row, unsigned char column, RGBColor color)
{
    unsigned char packet[MARSBACK_M1_PACKET_SIZE];

    memset(packet, 0x00, MARSBACK_M1_PACKET_SIZE);

    packet[0]           = MARSBACK_M1_PACKET_HEADER;
    packet[1]           = MARSBACK_M1_COMMAND_KEY_COLOR;
    packet[2]           = column;
    packet[3]           = row;
    packet[4]           = MARSBACK_M1_KEY_REGION_SINGLE;
    packet[5]           = MARSBACK_M1_KEY_ACTIVE;
    packet[6]           = MARSBACK_M1_KEY_MODE_STATIC;
    packet[7]           = RGBGetRValue(color);
    packet[8]           = RGBGetGValue(color);
    packet[9]           = RGBGetBValue(color);

    return(SendPacket(packet));
}

bool MarsbackM1Controller::SetBacklightMode(unsigned char mode, unsigned short speed, bool custom_color, RGBColor color)
{
    unsigned char packet[MARSBACK_M1_PACKET_SIZE];

    memset(packet, 0x00, MARSBACK_M1_PACKET_SIZE);

    packet[0]           = MARSBACK_M1_PACKET_HEADER;
    packet[1]           = MARSBACK_M1_COMMAND_BACKLIGHT_MODE;
    packet[2]           = mode;
    packet[3]           = speed & 0xFF;
    packet[4]           = (speed >> 8) & 0xFF;
    packet[7]           = custom_color ? 0x01 : 0x00;
    packet[8]           = RGBGetRValue(color);
    packet[9]           = RGBGetGValue(color);
    packet[10]          = RGBGetBValue(color);

    return(SendPacket(packet));
}

bool MarsbackM1Controller::SetUnderglowMode(unsigned char mode, unsigned int speed, bool custom_color, RGBColor color)
{
    unsigned char packet[MARSBACK_M1_PACKET_SIZE];

    memset(packet, 0x00, MARSBACK_M1_PACKET_SIZE);

    packet[0]           = MARSBACK_M1_PACKET_HEADER;
    packet[1]           = MARSBACK_M1_COMMAND_UNDERGLOW_MODE;
    packet[3]           = mode;
    packet[4]           = speed & 0xFF;
    packet[5]           = (speed >> 8) & 0xFF;
    packet[6]           = (speed >> 16) & 0xFF;
    packet[7]           = (speed >> 24) & 0xFF;
    packet[8]           = custom_color ? 0x01 : 0x00;
    packet[9]           = RGBGetRValue(color);
    packet[10]          = RGBGetGValue(color);
    packet[11]          = RGBGetBValue(color);

    return(SendPacket(packet));
}

/*---------------------------------------------------------*\
| Update the lighting layer flags selected by layer_mask    |
| and, unless MARSBACK_M1_BRIGHTNESS_UNCHANGED is passed,   |
| the backlight and underglow brightness.  The settings     |
| packet also holds settings unrelated to lighting, so the  |
| current settings are read first and nothing is written if |
| that fails.  Skips the write if nothing changed.          |
\*---------------------------------------------------------*/
bool MarsbackM1Controller::SetLightingSettings(unsigned char layer_mask, unsigned char layer_values, int backlight_brightness, int underglow_brightness)
{
    unsigned char settings[MARSBACK_M1_PACKET_SIZE];
    unsigned char packet[MARSBACK_M1_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Try the read twice in case a reply was lost           |
    \*-----------------------------------------------------*/
    if(!ReadSettings(settings) && !ReadSettings(settings))
    {
        LOG_WARNING("[%s] Could not read settings from the device, not changing them", name.c_str());
        return(false);
    }

    memcpy(packet, settings, MARSBACK_M1_PACKET_SIZE);

    packet[MARSBACK_M1_SETTINGS_LAYERS_OFFSET] = (packet[MARSBACK_M1_SETTINGS_LAYERS_OFFSET] & ~layer_mask) | (layer_values & layer_mask);

    if(backlight_brightness != MARSBACK_M1_BRIGHTNESS_UNCHANGED)
    {
        packet[MARSBACK_M1_SETTINGS_BRIGHTNESS_OFFSET] = backlight_brightness;
    }

    if(underglow_brightness != MARSBACK_M1_BRIGHTNESS_UNCHANGED)
    {
        /*-------------------------------------------------*\
        | The device divides the underglow brightness by    |
        | this value: 0 is off, 1 is full, 2 is half.  Off  |
        | is next to full, so the raw value can't be used   |
        | as a brightness range.  Convert to the nearest    |
        | divider instead.                                  |
        \*-------------------------------------------------*/
        if(underglow_brightness == 0)
        {
            packet[MARSBACK_M1_SETTINGS_UNDERGLOW_OFFSET] = 0;
        }
        else
        {
            packet[MARSBACK_M1_SETTINGS_UNDERGLOW_OFFSET] = (MARSBACK_M1_BRIGHTNESS_MAX + (underglow_brightness / 2)) / underglow_brightness;
        }
    }

    if(memcmp(packet, settings, MARSBACK_M1_PACKET_SIZE) == 0)
    {
        return(true);
    }

    return(SendPacket(packet));
}

/*---------------------------------------------------------*\
| Save the current lighting to the device.  The save packet |
| is a settings packet with a different command.  Saving    |
| takes about 0.2 seconds, wait until the device is done.   |
\*---------------------------------------------------------*/
bool MarsbackM1Controller::SaveLighting()
{
    unsigned char packet[MARSBACK_M1_PACKET_SIZE];

    /*-----------------------------------------------------*\
    | Try the read twice in case a reply was lost           |
    \*-----------------------------------------------------*/
    if(!ReadSettings(packet) && !ReadSettings(packet))
    {
        LOG_WARNING("[%s] Could not read settings from the device, not saving", name.c_str());
        return(false);
    }

    packet[1]           = MARSBACK_M1_COMMAND_SAVE;

    if(!SendPacket(packet))
    {
        return(false);
    }

    for(unsigned int attempt = 0; attempt < MARSBACK_M1_READ_ATTEMPTS; attempt++)
    {
        unsigned char report[MARSBACK_M1_REPORT_SIZE];

        int read = hid_read_timeout(dev, report, MARSBACK_M1_REPORT_SIZE, MARSBACK_M1_SAVE_TIMEOUT_MS);

        if(read <= 0)
        {
            break;
        }

        if(read == MARSBACK_M1_REPORT_SIZE
        && report[0] == MARSBACK_M1_REPORT_ID
        && (report[1] ^ reply_xor_mask[0]) == MARSBACK_M1_PACKET_HEADER
        && (report[2] ^ reply_xor_mask[1]) == MARSBACK_M1_REPLY_SAVE_DONE)
        {
            return(true);
        }
    }

    LOG_WARNING("[%s] The device did not confirm the save", name.c_str());

    return(false);
}

/*---------------------------------------------------------*\
| Read the current settings as a complete settings packet   |
\*---------------------------------------------------------*/
bool MarsbackM1Controller::ReadSettings(unsigned char* settings)
{
    unsigned char request[MARSBACK_M1_PACKET_SIZE];
    unsigned char ack[MARSBACK_M1_PACKET_SIZE];
    unsigned char report[MARSBACK_M1_REPORT_SIZE];
    unsigned char data[MARSBACK_M1_SETTINGS_READ_SIZE];
    unsigned int  data_size = 0;

    memset(request, 0x00, MARSBACK_M1_PACKET_SIZE);
    memset(ack, 0x00, MARSBACK_M1_PACKET_SIZE);

    request[0]          = MARSBACK_M1_PACKET_HEADER;
    request[1]          = MARSBACK_M1_COMMAND_READ;
    request[2]          = MARSBACK_M1_READ_BLOCK_SETTINGS;

    ack[0]              = MARSBACK_M1_PACKET_HEADER_ACK;

    /*-----------------------------------------------------*\
    | Discard reports that were queued before this request  |
    \*-----------------------------------------------------*/
    for(unsigned int i = 0; i < MARSBACK_M1_MAX_QUEUED_REPORTS; i++)
    {
        if(hid_read_timeout(dev, report, MARSBACK_M1_REPORT_SIZE, 0) <= 0)
        {
            break;
        }
    }

    if(!SendPacket(request))
    {
        return(false);
    }

    for(unsigned char chunk = 1; data_size < MARSBACK_M1_SETTINGS_READ_SIZE; chunk++)
    {
        unsigned char reply[MARSBACK_M1_PACKET_SIZE];

        if(!ReadReply(MARSBACK_M1_READ_BLOCK_SETTINGS, chunk, reply))
        {
            return(false);
        }

        unsigned int chunk_size = MARSBACK_M1_SETTINGS_READ_SIZE - data_size;

        if(chunk_size > MARSBACK_M1_REPLY_DATA_SIZE)
        {
            chunk_size = MARSBACK_M1_REPLY_DATA_SIZE;
        }

        memcpy(&data[data_size], &reply[MARSBACK_M1_REPLY_DATA_OFFSET], chunk_size);
        data_size += chunk_size;

        if(!SendPacket(ack))
        {
            return(false);
        }
    }

    memset(settings, 0x00, MARSBACK_M1_PACKET_SIZE);

    settings[0]         = MARSBACK_M1_PACKET_HEADER;
    settings[1]         = MARSBACK_M1_COMMAND_SETTINGS;

    memcpy(&settings[MARSBACK_M1_SETTINGS_READ_OFFSET], data, MARSBACK_M1_SETTINGS_READ_SIZE);

    return(true);
}

/*---------------------------------------------------------*\
| Wait for a reply chunk, skipping unrelated reports        |
\*---------------------------------------------------------*/
bool MarsbackM1Controller::ReadReply(unsigned char block, unsigned char chunk, unsigned char* reply)
{
    for(unsigned int attempt = 0; attempt < MARSBACK_M1_READ_ATTEMPTS; attempt++)
    {
        unsigned char report[MARSBACK_M1_REPORT_SIZE];

        int read = hid_read_timeout(dev, report, MARSBACK_M1_REPORT_SIZE, MARSBACK_M1_READ_TIMEOUT_MS);

        if(read <= 0)
        {
            return(false);
        }

        if(read != MARSBACK_M1_REPORT_SIZE || report[0] != MARSBACK_M1_REPORT_ID)
        {
            continue;
        }

        for(unsigned int i = 0; i < MARSBACK_M1_PACKET_SIZE; i++)
        {
            reply[i]    = report[i + 1] ^ reply_xor_mask[i];
        }

        if(reply[MARSBACK_M1_REPLY_BLOCK_OFFSET] == block && reply[MARSBACK_M1_REPLY_CHUNK_OFFSET] == chunk)
        {
            return(true);
        }
    }

    return(false);
}

/*---------------------------------------------------------*\
| Encode and send a packet.  After a failed write, further  |
| failures are not logged until a write succeeds, so an     |
| unplugged keyboard does not flood the log.                |
\*---------------------------------------------------------*/
bool MarsbackM1Controller::SendPacket(const unsigned char* packet)
{
    unsigned char report[MARSBACK_M1_REPORT_SIZE];

    report[0]           = MARSBACK_M1_REPORT_ID;

    for(unsigned int i = 0; i < MARSBACK_M1_PACKET_SIZE; i++)
    {
        report[i + 1]   = packet[i] ^ xor_mask[i];
    }

    int written = hid_write(dev, report, MARSBACK_M1_REPORT_SIZE);

    if(written != MARSBACK_M1_REPORT_SIZE)
    {
        if(!write_failed)
        {
            LOG_ERROR("[%s] HID write failed for command 0x%02X (%d/%d bytes)", name.c_str(), packet[1], written, MARSBACK_M1_REPORT_SIZE);
        }

        write_failed    = true;

        return(false);
    }

    write_failed        = false;

    return(true);
}
