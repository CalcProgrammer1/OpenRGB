/*---------------------------------------------------------*\
| ColorfulGPUController.cpp                                 |
|                                                           |
|   Driver for Colorful GPU                                 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include <cstring>
#include "ColorfulGPUController.h"
#include "pci_ids.h"
#include "LogManager.h"

ColorfulGPUController::ColorfulGPUController(i2c_smbus_interface* bus, colorful_gpu_dev_id dev, std::string dev_name)
{
    this->bus   = bus;
    this->dev   = dev;
    this->name  = dev_name;
}

ColorfulGPUController::~ColorfulGPUController()
{

}

std::string ColorfulGPUController::GetDeviceLocation()
{
    std::string return_string(bus->info.device_name);
    char addr[5];
    snprintf(addr, 5, "0x%02X", dev);
    return_string.append(", address ");
    return_string.append(addr);
    return("I2C: " + return_string);
}

std::string ColorfulGPUController::GetDeviceName()
{
    return(name);
}

bool ColorfulGPUController::IsV2()
{
    switch(this->bus->info.pci_subsystem_device)
    {
        case COLORFUL_IGAME_RTX_4070_VULCAN_OCV:
        case COLORFUL_IGAME_RTX_4090_NEPTUNE_OCV:
            return(true);

        default:
            return(false);
    }
}

void ColorfulGPUController::SendPacket(uint8_t* data, uint8_t length)
{
    if(length < 2)
    {
        return;
    }

    uint16_t crc = 0;
    for(int i = 0; i < length - 2; ++i)
    {
        crc += data[i];
    }

    data[length - 2] = crc & 0xFF;
    data[length - 1] = crc >> 8;

    bus->i2c_write_block(dev, length, data);
}

void ColorfulGPUController::SetOff()
{
    if(IsV2())
    {
        return;
    }

    uint8_t data_pkt[COLORFUL_PACKET_LENGTH_OFF] = { 0xAA, 0xEF, 0x12, 0x03, COLORFUL_GPU_MODE_OFF, 0x00, 0x00 };
    SendPacket(data_pkt, COLORFUL_PACKET_LENGTH_OFF);
}

void ColorfulGPUController::SetDirect(RGBColor color, uint8_t brightness)
{
    uint8_t r = RGBGetRValue(color);
    uint8_t g = RGBGetGValue(color);
    uint8_t b = RGBGetBValue(color);

    if(IsV2())
    {
        uint8_t data_pkt[COLORFUL_PACKET_LENGTH_V2] = { 0xAA, 0xEF, 0x01, 0x04, 0x88, 0x26 };
        for(int i = 6; i < COLORFUL_PACKET_LENGTH_V2 - 2; i = i + 3)
        {
            data_pkt[i]     = r;
            data_pkt[i + 1] = g;
            data_pkt[i + 2] = b;
        }

        SendPacket(data_pkt, COLORFUL_PACKET_LENGTH_V2);
    }
    else
    {
        uint8_t data_pkt[COLORFUL_PACKET_LENGTH_V1] = { 0xAA, 0xEF, 0x12, 0x03, COLORFUL_GPU_MODE_DIRECT, brightness, r, g, b, 0x00, 0x00 };
        SendPacket(data_pkt, COLORFUL_PACKET_LENGTH_V1);
    }
}

void ColorfulGPUController::SetBreathing(RGBColor color, uint8_t speed)
{
    if(IsV2())
    {
        return;
    }

    static const uint8_t timing[5][4] =
    {
        { 0x02, 0x03, 0x02, 0x03 },
        { 0x01, 0x02, 0x01, 0x02 },
        { 0x01, 0x01, 0x01, 0x01 },
        { 0x03, 0x02, 0x03, 0x02 },
        { 0x02, 0x01, 0x02, 0x01 },
    };

    speed     = std::min<uint8_t>(speed, COLORFUL_GPU_SPEED_MAX);
    uint8_t r = RGBGetRValue(color);
    uint8_t g = RGBGetGValue(color);
    uint8_t b = RGBGetBValue(color);

    uint8_t data_pkt[COLORFUL_PACKET_LENGTH_BREATHING] =
    {
        0xAA, 0xEF, 0x12, 0x03, COLORFUL_GPU_MODE_BREATHING,
        r, g, b, 0x00, 0xFF, 0x78, 0x00, 0x78, 0x00,
        timing[speed][0], timing[speed][1], timing[speed][2], timing[speed][3],
        0x00, 0x00
    };

    SendPacket(data_pkt, COLORFUL_PACKET_LENGTH_BREATHING);
}

void ColorfulGPUController::SetSpectrumCycle(uint8_t speed, uint8_t direction, uint8_t brightness)
{
    if(IsV2())
    {
        return;
    }

    speed             = std::min<uint8_t>(speed, COLORFUL_GPU_SPEED_MAX);
    uint8_t speed_val = 7 - speed;
    uint8_t dir_val   = (direction == MODE_DIRECTION_RIGHT) ? 0x01 : 0x00;

    uint8_t data_pkt[COLORFUL_PACKET_LENGTH_SPECTRUM] =
    {
        0xAA, 0xEF, 0x12, 0x03, COLORFUL_GPU_MODE_SPECTRUM_CYCLE,
        0x00, 0x00, 0x68, 0x01, brightness, 0x01, speed_val, dir_val,
        0x00, 0x00
    };

    SendPacket(data_pkt, COLORFUL_PACKET_LENGTH_SPECTRUM);
}
