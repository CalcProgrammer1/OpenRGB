/*---------------------------------------------------------*\
| NollieCDCController.cpp                                   |
|                                                           |
|   Driver for Nollie (NollieOS 3, USB CDC serial port)     |
|                                                           |
|   Name (cnn1236661)                           05 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include <cstring>
#include <thread>
#include "LogManager.h"
#include "NollieCDCController.h"

using namespace std::chrono_literals;

/*---------------------------------------------------------*\
| The serial port carries the same fixed size frames as the |
| HID interface, without the HID report ID.                 |
|                                                           |
| Full speed devices (Nollie 1, Nollie 8, Nollie 8 Plus),   |
| 64 byte frames:                                           |
|   [0]     block index, [1..63] 21 LEDs of GRB data        |
|           (the LEDs of all channels back to back,         |
|           leds_per_channel LEDs per channel)              |
|   [0]     0xFF = show the frame                           |
|   Nollie 1 outputs as many LEDs as the last block index   |
|   received covers.                                        |
|                                                           |
| High speed devices (Nollie 16, Nollie 32, Nollie 16 Plus),|
| 1024 byte frames (compact stream):                        |
|   [0x88, 0x01, count of each channel, u16 big endian]     |
|   [0x88, 0x02, first channel, last channel, flags,        |
|    GRB data of the channels back to back]                 |
|   A data frame holds up to 339 LEDs and is only split at  |
|   channel boundaries; flags bit 0 = show the frame. The   |
|   count table is session state on the device.             |
|   [0x88, 0x03] reads the count table back: reply          |
|   [0] = table valid, [1] = number of channels, [2..] =    |
|   counts at the same positions as in the 0x01 frame.      |
|                                                           |
| The device returns to its built-in effects 3 seconds      |
| after the last frame, so the RGBController keeps sending. |
\*---------------------------------------------------------*/
#define NOLLIE_CDC_FS_FRAME_SIZE            64
#define NOLLIE_CDC_FS_BLOCK_LEDS            21
#define NOLLIE_CDC_FS_BLOCK_BYTES           (NOLLIE_CDC_FS_BLOCK_LEDS * 3)
#define NOLLIE_CDC_FS_SHOW                  0xFF

#define NOLLIE_CDC_HS_FRAME_SIZE            1024
#define NOLLIE_CDC_HS_COMPACT_STREAM        0x88
#define NOLLIE_CDC_HS_SET_STREAM_MAP        0x01
#define NOLLIE_CDC_HS_SET_LED_COMPACT       0x02
#define NOLLIE_CDC_HS_GET_STREAM_MAP        0x03
#define NOLLIE_CDC_HS_HEADER_SIZE           5
#define NOLLIE_CDC_HS_MAX_LEDS              ((NOLLIE_CDC_HS_FRAME_SIZE - NOLLIE_CDC_HS_HEADER_SIZE) / 3)
#define NOLLIE_CDC_HS_FLAG_SHOW             0x01

/*---------------------------------------------------------*\
| How long to wait for the readback reply                   |
\*---------------------------------------------------------*/
#define NOLLIE_CDC_READBACK_TIMEOUT         100ms

/*---------------------------------------------------------*\
| When switching to direct mode the full speed devices drop |
| the frames that arrive during the switch, so the first    |
| frame after a pause is sent twice                         |
\*---------------------------------------------------------*/
#define NOLLIE_CDC_RESEND_AFTER             2000ms

NollieCDCController::NollieCDCController(serial_port* port_ptr, const std::string& port_name, const nollie_device* device_ptr, const std::string& dev_name)
{
    port        = port_ptr;
    location    = port_name;
    name        = dev_name;
    device      = device_ptr;

    high_speed  = (device->pid == NOLLIE16_OS2_1_PID)
               || (device->pid == NOLLIE32_OS2_1_PID)
               || (device->pid == NOLLIE16_PLUS_PID);

    frame_buf.assign((size_t)device->channels * device->leds_per_channel * 3, 0);
    led_counts.assign(device->channels, 0);
    map_counts.assign(device->channels, 0);

    next_frame_time = std::chrono::steady_clock::now();
    last_frame_time = next_frame_time;
    frame_sent      = false;
    map_sent        = false;
}

NollieCDCController::~NollieCDCController()
{
    delete port;
}

std::string NollieCDCController::GetLocationString()
{
    return(location);
}

std::string NollieCDCController::GetNameString()
{
    return(name);
}

unsigned short NollieCDCController::GetNumChannels()
{
    return(device->channels);
}

unsigned short NollieCDCController::GetLEDsPerChannel()
{
    return(device->leds_per_channel);
}

const int* NollieCDCController::GetChannelIndex()
{
    return(device->channel_index);
}

std::string NollieCDCController::GetChannelName(unsigned short channel)
{
    std::string channel_name;

    if(channel > 27)
    {
        channel_name = "Channel EXT " + std::to_string(channel + 1 - 28);
    }
    else if(channel > 21)
    {
        channel_name = "Channel GPU " + std::to_string(channel + 1 - 22);
    }
    else if(channel > 15)
    {
        channel_name = "Channel ATX " + std::to_string(channel + 1 - 16);
    }
    else
    {
        channel_name = "Channel " + std::to_string(channel + 1);
    }

    return(channel_name);
}

void NollieCDCController::SetChannelLEDs(unsigned char channel, RGBColor* colors, unsigned int num_colors)
{
    if(channel >= device->channels)
    {
        return;
    }

    num_colors = std::min(num_colors, (unsigned int)device->leds_per_channel);

    unsigned char* channel_buf = &frame_buf[(size_t)channel * device->leds_per_channel * 3];

    for(unsigned int color_idx = 0; color_idx < num_colors; color_idx++)
    {
        channel_buf[(color_idx * 3) + 0] = RGBGetGValue(colors[color_idx]);
        channel_buf[(color_idx * 3) + 1] = RGBGetRValue(colors[color_idx]);
        channel_buf[(color_idx * 3) + 2] = RGBGetBValue(colors[color_idx]);
    }

    /*-----------------------------------------------------*\
    | LEDs past the end of the zone are turned off          |
    \*-----------------------------------------------------*/
    memset(&channel_buf[num_colors * 3], 0x00, ((size_t)device->leds_per_channel - num_colors) * 3);

    led_counts[channel] = (unsigned short)num_colors;
}

void NollieCDCController::SendFrame()
{
    std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    int repeat = 1;

    if(!frame_sent || ((now - last_frame_time) > NOLLIE_CDC_RESEND_AFTER))
    {
        repeat = 2;
    }

    for(int i = 0; i < repeat; i++)
    {
        /*-------------------------------------------------*\
        | Do not start a frame before the device has        |
        | finished sending the previous one to the LEDs     |
        \*-------------------------------------------------*/
        if(std::chrono::steady_clock::now() < next_frame_time)
        {
            std::this_thread::sleep_until(next_frame_time);
        }

        now = std::chrono::steady_clock::now();

        std::chrono::microseconds wire_time = high_speed ? BuildCompactFrame() : BuildBlockFrame();

        if(!packet_buf.empty())
        {
            port->serial_write((char*)packet_buf.data(), (int)packet_buf.size());
        }

        next_frame_time = now + wire_time;
    }

    last_frame_time = std::chrono::steady_clock::now();
    frame_sent      = true;
}

std::chrono::microseconds NollieCDCController::BuildBlockFrame()
{
    unsigned int leds_per_channel = device->leds_per_channel;
    unsigned int num_leds         = device->channels * leds_per_channel;

    /*-----------------------------------------------------*\
    | Single channel: only send as many blocks as needed,   |
    | the device outputs up to the last block received      |
    \*-----------------------------------------------------*/
    if(device->channels == 1)
    {
        num_leds = std::max((unsigned int)NOLLIE_CDC_FS_BLOCK_LEDS, (unsigned int)led_counts[0]);
    }

    unsigned int num_blocks = (num_leds + NOLLIE_CDC_FS_BLOCK_LEDS - 1) / NOLLIE_CDC_FS_BLOCK_LEDS;

    packet_buf.assign((size_t)(num_blocks + 1) * NOLLIE_CDC_FS_FRAME_SIZE, 0x00);

    for(unsigned int block_idx = 0; block_idx < num_blocks; block_idx++)
    {
        size_t       src_offset = (size_t)block_idx * NOLLIE_CDC_FS_BLOCK_BYTES;
        size_t       src_size   = std::min((size_t)NOLLIE_CDC_FS_BLOCK_BYTES, frame_buf.size() - src_offset);
        unsigned char* packet   = &packet_buf[(size_t)block_idx * NOLLIE_CDC_FS_FRAME_SIZE];

        packet[0] = (unsigned char)block_idx;
        memcpy(&packet[1], &frame_buf[src_offset], src_size);
    }

    packet_buf[(size_t)num_blocks * NOLLIE_CDC_FS_FRAME_SIZE] = NOLLIE_CDC_FS_SHOW;

    /*-----------------------------------------------------*\
    | Time the device needs to send the frame to the LEDs:  |
    | Nollie 1 about 27.84us per LED, the others 30us per   |
    | LED plus reset                                        |
    \*-----------------------------------------------------*/
    if(device->channels == 1)
    {
        return(std::chrono::microseconds((num_blocks * NOLLIE_CDC_FS_BLOCK_LEDS * 2784) / 100 + 400));
    }

    return(std::chrono::microseconds(leds_per_channel * 30 + 1000));
}

std::chrono::microseconds NollieCDCController::BuildCompactFrame()
{
    unsigned int                            num_channels     = device->channels;
    unsigned int                            leds_per_channel = device->leds_per_channel;

    packet_buf.clear();

    /*-----------------------------------------------------*\
    | Count table first (sent / checked as needed)          |
    \*-----------------------------------------------------*/
    UpdateCountTable();

    /*-----------------------------------------------------*\
    | Split the channels into data frames of at most 339    |
    | LEDs, only at channel boundaries                      |
    \*-----------------------------------------------------*/
    std::vector<std::pair<unsigned int, unsigned int>> ranges;
    unsigned int range_start = 0;
    unsigned int range_leds  = 0;

    for(unsigned int channel = 0; channel <= num_channels; channel++)
    {
        if((channel == num_channels) || ((range_leds + led_counts[channel] > NOLLIE_CDC_HS_MAX_LEDS) && (range_leds > 0)))
        {
            if(range_leds > 0)
            {
                ranges.push_back(std::make_pair(range_start, channel - 1));
            }

            range_start = channel;
            range_leds  = 0;
        }

        if(channel < num_channels)
        {
            range_leds += led_counts[channel];
        }
    }

    for(std::size_t range_idx = 0; range_idx < ranges.size(); range_idx++)
    {
        size_t offset = packet_buf.size();
        packet_buf.resize(offset + NOLLIE_CDC_HS_FRAME_SIZE, 0x00);

        unsigned char* packet = &packet_buf[offset];

        packet[0] = NOLLIE_CDC_HS_COMPACT_STREAM;
        packet[1] = NOLLIE_CDC_HS_SET_LED_COMPACT;
        packet[2] = (unsigned char)ranges[range_idx].first;
        packet[3] = (unsigned char)ranges[range_idx].second;
        packet[4] = (range_idx == (ranges.size() - 1)) ? NOLLIE_CDC_HS_FLAG_SHOW : 0x00;

        size_t data_offset = NOLLIE_CDC_HS_HEADER_SIZE;

        for(unsigned int channel = ranges[range_idx].first; channel <= ranges[range_idx].second; channel++)
        {
            size_t size = (size_t)led_counts[channel] * 3;

            memcpy(&packet[data_offset], &frame_buf[(size_t)channel * leds_per_channel * 3], size);
            data_offset += size;
        }
    }

    /*-----------------------------------------------------*\
    | The device always sends leds_per_channel LEDs plus 10 |
    | reset slots per channel, 30us each                    |
    \*-----------------------------------------------------*/
    return(std::chrono::microseconds((leds_per_channel + 10) * 30));
}

void NollieCDCController::UpdateCountTable()
{
    /*-----------------------------------------------------*\
    | Sent on the first frame and when the counts change;   |
    | a reset device re-enumerates and is detected again    |
    \*-----------------------------------------------------*/
    if(!map_sent || (led_counts != map_counts))
    {
        SendCountTable();
    }
}

void NollieCDCController::SendCountTable()
{
    map_packet.assign(NOLLIE_CDC_HS_FRAME_SIZE, 0x00);
    map_packet[0] = NOLLIE_CDC_HS_COMPACT_STREAM;
    map_packet[1] = NOLLIE_CDC_HS_SET_STREAM_MAP;

    for(unsigned int channel = 0; channel < device->channels; channel++)
    {
        map_packet[2 + (channel * 2)] = (unsigned char)(led_counts[channel] >> 8);
        map_packet[3 + (channel * 2)] = (unsigned char)(led_counts[channel] & 0xFF);
    }

    port->serial_write((char*)map_packet.data(), (int)map_packet.size());

    map_counts    = led_counts;
    map_sent      = true;

    if(ReadBackCountTable() != 1)
    {
        LOG_WARNING("[%s] LED count table not confirmed by the device, sending it again", name.c_str());
        port->serial_write((char*)map_packet.data(), (int)map_packet.size());
    }
}

/*---------------------------------------------------------*\
| Returns 1 = the device's table equals map_packet and is   |
| valid, 0 = it differs or was rejected, -1 = no answer     |
\*---------------------------------------------------------*/
int NollieCDCController::ReadBackCountTable()
{
    unsigned char                           request[NOLLIE_CDC_HS_FRAME_SIZE] = { 0 };
    unsigned char                           reply[NOLLIE_CDC_HS_FRAME_SIZE];
    int                                     received = 0;
    std::chrono::steady_clock::time_point   deadline;

    request[0] = NOLLIE_CDC_HS_COMPACT_STREAM;
    request[1] = NOLLIE_CDC_HS_GET_STREAM_MAP;

    port->serial_flush_rx();
    port->serial_write((char*)request, NOLLIE_CDC_HS_FRAME_SIZE);

    deadline = std::chrono::steady_clock::now() + NOLLIE_CDC_READBACK_TIMEOUT;

    /*-----------------------------------------------------*\
    | Wait for the first byte one byte at a time, so that a |
    | device that does not answer costs at most about the   |
    | timeout, then read the rest of the reply              |
    \*-----------------------------------------------------*/
    while((received < 1) && (std::chrono::steady_clock::now() < deadline))
    {
        if(port->serial_read((char*)reply, 1) == 1)
        {
            received = 1;
        }
        else
        {
            std::this_thread::sleep_for(1ms);
        }
    }

    deadline = std::chrono::steady_clock::now() + NOLLIE_CDC_READBACK_TIMEOUT;

    while((received > 0) && (received < NOLLIE_CDC_HS_FRAME_SIZE) && (std::chrono::steady_clock::now() < deadline))
    {
        int bytes = port->serial_read((char*)&reply[received], NOLLIE_CDC_HS_FRAME_SIZE - received);

        if(bytes > 0)
        {
            received += bytes;
        }
        else
        {
            std::this_thread::sleep_for(1ms);
        }
    }

    if((received < NOLLIE_CDC_HS_FRAME_SIZE) || (reply[1] != device->channels))
    {
        port->serial_flush_rx();
        return(-1);
    }

    if(reply[0] != 1)
    {
        return(0);
    }

    if(memcmp(&reply[2], &map_packet[2], (size_t)device->channels * 2) != 0)
    {
        return(0);
    }

    return(1);
}
