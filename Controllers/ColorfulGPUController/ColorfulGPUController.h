/*---------------------------------------------------------*\
| ColorfulGPUController.h                                   |
|                                                           |
|   Driver for Colorful GPU                                 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include "i2c_smbus.h"
#include "RGBController.h"

typedef unsigned char colorful_gpu_dev_id;

#define COLORFUL_PACKET_LENGTH_V1           11
#define COLORFUL_PACKET_LENGTH_V2           122
#define COLORFUL_PACKET_LENGTH_OFF          7
#define COLORFUL_PACKET_LENGTH_BREATHING    20
#define COLORFUL_PACKET_LENGTH_SPECTRUM     15

enum
{
    COLORFUL_GPU_MODE_OFF               = 0x00,
    COLORFUL_GPU_MODE_DIRECT            = 0x01,
    COLORFUL_GPU_MODE_BREATHING         = 0x02,
    COLORFUL_GPU_MODE_SPECTRUM_CYCLE    = 0x03,
};

enum
{
    COLORFUL_GPU_SPEED_MIN              = 0x00,
    COLORFUL_GPU_SPEED_MAX              = 0x04,
    COLORFUL_GPU_SPEED_DEFAULT          = 0x02,
    COLORFUL_GPU_BRIGHTNESS_MIN         = 0x00,
    COLORFUL_GPU_BRIGHTNESS_MAX         = 0xFF,
    COLORFUL_GPU_BRIGHTNESS_DEFAULT     = 0xFF,
};

class ColorfulGPUController
{
public:
    ColorfulGPUController(i2c_smbus_interface* bus, colorful_gpu_dev_id dev, std::string dev_name);
    ~ColorfulGPUController();

    std::string GetDeviceLocation();
    std::string GetDeviceName();

    bool        IsV2();
    void        SetOff();
    void        SetDirect(RGBColor color, uint8_t brightness = COLORFUL_GPU_BRIGHTNESS_DEFAULT);
    void        SetBreathing(RGBColor color, uint8_t speed);
    void        SetSpectrumCycle(uint8_t speed, uint8_t direction, uint8_t brightness);

private:
    i2c_smbus_interface *   bus;
    colorful_gpu_dev_id     dev;
    std::string             name;

    void        SendPacket(uint8_t* data, uint8_t length);
};
