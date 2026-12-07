/*---------------------------------------------------------*\
| MSIMysticLightSMBusController.h                           |
|                                                           |
|   MSI Mystic Light SMBus controller for the MS-7B78       |
|                                                           |
|   MegaBytesMe                                 19 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <cstdint>
#include <string>
#include "i2c_smbus.h"

enum msi_mystic_light_effect : unsigned char
{
    MSI_MYSTIC_LIGHT_EFFECT_DIRECT          = 0x00,
    MSI_MYSTIC_LIGHT_EFFECT_OFF             = 0x01,
    MSI_MYSTIC_LIGHT_EFFECT_DEFAULT         = 0x03,
    MSI_MYSTIC_LIGHT_EFFECT_BREATHING       = 0x90,
    MSI_MYSTIC_LIGHT_EFFECT_FLASHING        = 0x91,
    MSI_MYSTIC_LIGHT_EFFECT_MARQUEE         = 0x92,
    MSI_MYSTIC_LIGHT_EFFECT_METEOR          = 0x93,
    MSI_MYSTIC_LIGHT_EFFECT_STACK           = 0x94,
    MSI_MYSTIC_LIGHT_EFFECT_RAINBOW         = 0x95,
    MSI_MYSTIC_LIGHT_EFFECT_LIGHTNING       = 0x96,
    MSI_MYSTIC_LIGHT_EFFECT_DOUBLE_FLASHING = 0x99,
};

enum msi_mystic_light_jrainbow_mode : unsigned char
{
    MSI_MYSTIC_LIGHT_JRAINBOW_OFF,
    MSI_MYSTIC_LIGHT_JRAINBOW_STATIC,
    MSI_MYSTIC_LIGHT_JRAINBOW_RAINBOW_WAVE,
    MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_RING,
    MSI_MYSTIC_LIGHT_JRAINBOW_PLANETARY,
    MSI_MYSTIC_LIGHT_JRAINBOW_DOUBLE_METEOR,
    MSI_MYSTIC_LIGHT_JRAINBOW_ENERGY,
    MSI_MYSTIC_LIGHT_JRAINBOW_ADAGIO,
    MSI_MYSTIC_LIGHT_JRAINBOW_BLINK,
    MSI_MYSTIC_LIGHT_JRAINBOW_CLOCK,
    MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_PULSE,
    MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_SHIFT,
    MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_WAVE,
    MSI_MYSTIC_LIGHT_JRAINBOW_MARQUEE,
    MSI_MYSTIC_LIGHT_JRAINBOW_RAINBOW,
    MSI_MYSTIC_LIGHT_JRAINBOW_VISOR,
};

class MSIMysticLightSMBusController
{
public:
    MSIMysticLightSMBusController(i2c_smbus_interface* bus_ptr);
    ~MSIMysticLightSMBusController();

    static bool         IsSupported(i2c_smbus_interface* bus);
    static bool         IsZoneEffect(msi_mystic_light_effect effect);
    std::string         GetDeviceLocation();
    bool                SetEffect(msi_mystic_light_effect effect, unsigned char red, unsigned char green, unsigned char blue);
    bool                SetZoneColor(unsigned short mask, unsigned char red, unsigned char green, unsigned char blue);
    bool                SetZoneEffect(msi_mystic_light_effect effect, unsigned short mask, unsigned char red, unsigned char green, unsigned char blue);
    bool                SetJRainbowMode(msi_mystic_light_jrainbow_mode mode, unsigned char red, unsigned char green, unsigned char blue);

private:
    i2c_smbus_interface* bus;
    bool                static_control_initialized = false;

    bool                ResetAnalogEffect();
    bool                PrepareStaticControl();
    bool                SelectZones(uint32_t mask);
    bool                SetMode(unsigned short mask, unsigned char mode);
    bool                WriteColor(uint32_t mask, unsigned char red, unsigned char green, unsigned char blue);
    bool                WriteRegister(unsigned char reg, unsigned char value);
    bool                WriteCommand(unsigned char reg, unsigned char value);
    bool                WriteEffect(msi_mystic_light_effect effect, unsigned short mask, unsigned char red, unsigned char green, unsigned char blue);
};
