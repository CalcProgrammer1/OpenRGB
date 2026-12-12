/*---------------------------------------------------------*\
| NollieCDCController.h                                     |
|                                                           |
|   Driver for Nollie (NollieOS 3, USB CDC serial port)     |
|                                                           |
|   Name (cnn1236661)                           05 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <chrono>
#include <string>
#include <vector>
#include "NollieDevices.h"
#include "RGBController.h"
#include "serial_port.h"

class NollieCDCController
{
public:
    NollieCDCController(serial_port* port_ptr, const std::string& port_name, const nollie_device* device_ptr, const std::string& dev_name);
    ~NollieCDCController();

    std::string     GetLocationString();
    std::string     GetNameString();

    unsigned short  GetNumChannels();
    unsigned short  GetLEDsPerChannel();

    const int*      GetChannelIndex();
    std::string     GetChannelName(unsigned short channel);

    void            SetChannelLEDs(unsigned char channel, RGBColor* colors, unsigned int num_colors);
    void            SendFrame();

private:
    serial_port*                                        port;
    std::string                                         location;
    std::string                                         name;
    const nollie_device*                                device;
    bool                                                high_speed;

    std::vector<unsigned char>                          frame_buf;
    std::vector<unsigned short>                         led_counts;
    std::vector<unsigned short>                         map_counts;
    std::vector<unsigned char>                          packet_buf;

    std::vector<unsigned char>                          map_packet;

    std::chrono::steady_clock::time_point               next_frame_time;
    std::chrono::steady_clock::time_point               last_frame_time;
    bool                                                frame_sent;
    bool                                                map_sent;

    std::chrono::microseconds                           BuildBlockFrame();
    std::chrono::microseconds                           BuildCompactFrame();
    void                                                UpdateCountTable();
    void                                                SendCountTable();
    int                                                 ReadBackCountTable();
};
