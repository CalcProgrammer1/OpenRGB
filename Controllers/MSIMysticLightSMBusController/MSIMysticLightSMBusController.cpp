/*---------------------------------------------------------*\
| MSIMysticLightSMBusController.cpp                         |
|                                                           |
|   MSI Mystic Light SMBus controller for the MS-7B78       |
|                                                           |
|   MegaBytesMe                                 19 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <thread>
#include "LogManager.h"
#include "MSIMysticLightSMBusController.h"

#define MSI_MYSTIC_LIGHT_ADDRESS             0x29
#define MSI_MYSTIC_LIGHT_REG_ZONE_LOW        0x80
#define MSI_MYSTIC_LIGHT_REG_ZONE_HIGH       0x81
#define MSI_MYSTIC_LIGHT_REG_ZONE_EXT_LOW    0x82
#define MSI_MYSTIC_LIGHT_REG_ZONE_EXT_HIGH   0x83
#define MSI_MYSTIC_LIGHT_REG_RED             0x88
#define MSI_MYSTIC_LIGHT_REG_GREEN           0x89
#define MSI_MYSTIC_LIGHT_CMD_COLOR           0x8A
#define MSI_MYSTIC_LIGHT_CMD_MODE            0x9F
#define MSI_MYSTIC_LIGHT_REG_BOARD_ID        0xF1
#define MSI_MYSTIC_LIGHT_REG_SIGNATURE       0xF2
#define MSI_MYSTIC_LIGHT_BOARD_7B78          0x78
#define MSI_MYSTIC_LIGHT_SIGNATURE           0x0A
#define MSI_MYSTIC_LIGHT_MODE_GLOBAL_RESET   0x00
#define MSI_MYSTIC_LIGHT_MODE_STATIC         0x02
#define MSI_MYSTIC_LIGHT_ALL_ANALOG_ZONES    0x07FF
#define MSI_MYSTIC_LIGHT_SUPPORTED_ZONES     0x047F
#define MSI_MYSTIC_LIGHT_DIGITAL_ZONES       0xFFFFF800
#define MSI_MYSTIC_LIGHT_CMD_DIGITAL_ENABLE  0x9D
#define MSI_MYSTIC_LIGHT_CMD_DIGITAL_PRESET  0x9B
#define MSI_MYSTIC_LIGHT_CMD_DIGITAL_STATIC  0x8F
#define MSI_MYSTIC_LIGHT_COMMAND_DELAY       std::chrono::milliseconds(30)

struct msi_mystic_light_effect_parameter
{
    unsigned char reg;
    unsigned char value;
};

struct msi_mystic_light_effect_command
{
    msi_mystic_light_effect effect;
    unsigned char value;
    msi_mystic_light_effect_parameter parameters[5];
};

static const msi_mystic_light_effect_command effect_commands[] =
{
    { MSI_MYSTIC_LIGHT_EFFECT_BREATHING,       0x02, {{0xE0, 0x00}, {0xE1, 0x0D}} },
    { MSI_MYSTIC_LIGHT_EFFECT_FLASHING,        0x02, {{0xE0, 0x00}, {0xE1, 0x32}, {0xE2, 0x64}} },
    { MSI_MYSTIC_LIGHT_EFFECT_DOUBLE_FLASHING, 0x02, {{0xE0, 0x02}, {0xE1, 0x32}, {0xE2, 0x19}, {0xE3, 0x00}, {0xE5, 0x64}} },
    { MSI_MYSTIC_LIGHT_EFFECT_MARQUEE,         0x00, {} },
    { MSI_MYSTIC_LIGHT_EFFECT_METEOR,          0x00, {} },
    { MSI_MYSTIC_LIGHT_EFFECT_STACK,           0x00, {{0xE0, 0x00}, {0xE1, 0x00}} },
    { MSI_MYSTIC_LIGHT_EFFECT_RAINBOW,         0x00, {{0xE1, 0x03}} },
    { MSI_MYSTIC_LIGHT_EFFECT_LIGHTNING,       0x02, {} },
};

struct msi_mystic_light_jrainbow_command
{
    msi_mystic_light_jrainbow_mode mode;
    unsigned char command;
    unsigned char value;
    uint32_t color_mask;
};

static const msi_mystic_light_jrainbow_command jrainbow_commands[] =
{
    { MSI_MYSTIC_LIGHT_JRAINBOW_RAINBOW_WAVE,   0xA8,                                0x08, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_RING,     0xA6,                                0x08, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_PLANETARY,      MSI_MYSTIC_LIGHT_CMD_DIGITAL_PRESET, 0x02, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_DOUBLE_METEOR,  MSI_MYSTIC_LIGHT_CMD_DIGITAL_PRESET, 0x03, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_ENERGY,         MSI_MYSTIC_LIGHT_CMD_DIGITAL_PRESET, 0x04, 0x00001000 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_ADAGIO,         MSI_MYSTIC_LIGHT_CMD_DIGITAL_PRESET, 0x05, 0x0003F000 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_BLINK,          0xA0,                                0x08, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_CLOCK,          0xA1,                                0x08, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_PULSE,    0xA2,                                0x09, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_SHIFT,    0xA3,                                0x09, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_WAVE,     0xA5,                                0x09, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_MARQUEE,        0xA6,                                0x08, MSI_MYSTIC_LIGHT_DIGITAL_ZONES },
    { MSI_MYSTIC_LIGHT_JRAINBOW_RAINBOW,        0xA7,                                0x08, 0 },
    { MSI_MYSTIC_LIGHT_JRAINBOW_VISOR,          0xAA,                                0x09, 0 },
};

MSIMysticLightSMBusController::MSIMysticLightSMBusController(i2c_smbus_interface* bus_ptr)
{
    bus = bus_ptr;
}

MSIMysticLightSMBusController::~MSIMysticLightSMBusController()
{
}

bool MSIMysticLightSMBusController::IsSupported(i2c_smbus_interface* bus)
{
    return(bus->i2c_smbus_read_byte_data(MSI_MYSTIC_LIGHT_ADDRESS, MSI_MYSTIC_LIGHT_REG_BOARD_ID) == MSI_MYSTIC_LIGHT_BOARD_7B78
        && bus->i2c_smbus_read_byte_data(MSI_MYSTIC_LIGHT_ADDRESS, MSI_MYSTIC_LIGHT_REG_SIGNATURE) == MSI_MYSTIC_LIGHT_SIGNATURE);
}

std::string MSIMysticLightSMBusController::GetDeviceLocation()
{
    return(std::string("I2C: ") + bus->info.device_name + ", address 0x29");
}

bool MSIMysticLightSMBusController::WriteRegister(unsigned char reg, unsigned char value)
{
    if(bus->i2c_smbus_write_byte_data(MSI_MYSTIC_LIGHT_ADDRESS, reg, value) != 0)
    {
        LOG_WARNING("[MSI Mystic Light SMBus] Write failed at register 0x%02X", reg);
        return(false);
    }

    return(true);
}

bool MSIMysticLightSMBusController::SelectZones(uint32_t mask)
{
    return(WriteRegister(MSI_MYSTIC_LIGHT_REG_ZONE_LOW,       mask & 0xFF)
        && WriteRegister(MSI_MYSTIC_LIGHT_REG_ZONE_HIGH,     (mask >> 8) & 0xFF)
        && WriteRegister(MSI_MYSTIC_LIGHT_REG_ZONE_EXT_LOW,  (mask >> 16) & 0xFF)
        && WriteRegister(MSI_MYSTIC_LIGHT_REG_ZONE_EXT_HIGH,  mask >> 24));
}

bool MSIMysticLightSMBusController::WriteCommand(unsigned char reg, unsigned char value)
{
    /*-----------------------------------------------------*\
    | Mystic Light sends each command three times at 30 ms  |
    | intervals. Color commits when the blue byte is sent.  |
    \*-----------------------------------------------------*/
    for(unsigned int attempt = 0; attempt < 3; attempt++)
    {
        if(!WriteRegister(reg, value))
        {
            return(false);
        }

        std::this_thread::sleep_for(MSI_MYSTIC_LIGHT_COMMAND_DELAY);
    }

    return(true);
}

bool MSIMysticLightSMBusController::SetMode(unsigned short mask, unsigned char mode)
{
    if(!SelectZones(mask)
    || !WriteRegister(MSI_MYSTIC_LIGHT_REG_RED,   0)
    || !WriteRegister(MSI_MYSTIC_LIGHT_REG_GREEN, 0)
    || !WriteRegister(MSI_MYSTIC_LIGHT_CMD_COLOR, 0))
    {
        return(false);
    }

    std::this_thread::sleep_for(MSI_MYSTIC_LIGHT_COMMAND_DELAY);

    return(WriteCommand(MSI_MYSTIC_LIGHT_CMD_MODE, mode));
}

bool MSIMysticLightSMBusController::WriteColor(uint32_t mask, unsigned char red, unsigned char green, unsigned char blue)
{
    return(SelectZones(mask)
        && WriteRegister(MSI_MYSTIC_LIGHT_REG_RED, red)
        && WriteRegister(MSI_MYSTIC_LIGHT_REG_GREEN, green)
        && WriteRegister(MSI_MYSTIC_LIGHT_CMD_COLOR, blue));
}

bool MSIMysticLightSMBusController::ResetAnalogEffect()
{
    /*-----------------------------------------------------*\
    | A global effect keeps control of the analog outputs   |
    | until both the mode and color are reset for its mask. |
    \*-----------------------------------------------------*/
    return(SetMode(MSI_MYSTIC_LIGHT_ALL_ANALOG_ZONES, MSI_MYSTIC_LIGHT_MODE_GLOBAL_RESET)
        && WriteColor(MSI_MYSTIC_LIGHT_ALL_ANALOG_ZONES, 0, 0, 0));
}

bool MSIMysticLightSMBusController::PrepareStaticControl()
{
    return(ResetAnalogEffect()
        && SetMode(MSI_MYSTIC_LIGHT_SUPPORTED_ZONES, MSI_MYSTIC_LIGHT_MODE_STATIC)
        && WriteColor(MSI_MYSTIC_LIGHT_SUPPORTED_ZONES, 0, 0, 0));
}

bool MSIMysticLightSMBusController::IsZoneEffect(msi_mystic_light_effect effect)
{
    switch(effect)
    {
        case MSI_MYSTIC_LIGHT_EFFECT_DIRECT:
        case MSI_MYSTIC_LIGHT_EFFECT_OFF:
        case MSI_MYSTIC_LIGHT_EFFECT_BREATHING:
        case MSI_MYSTIC_LIGHT_EFFECT_FLASHING:
        case MSI_MYSTIC_LIGHT_EFFECT_DOUBLE_FLASHING:
        case MSI_MYSTIC_LIGHT_EFFECT_LIGHTNING:
            return(true);
        default:
            return(false);
    }
}

bool MSIMysticLightSMBusController::SetEffect(msi_mystic_light_effect effect, unsigned char red, unsigned char green, unsigned char blue)
{
    static_control_initialized = false;
    if(effect == MSI_MYSTIC_LIGHT_EFFECT_DEFAULT)
    {
        effect = MSI_MYSTIC_LIGHT_EFFECT_RAINBOW;
    }

    if(IsZoneEffect(effect))
    {
        static_control_initialized = PrepareStaticControl();
        return(static_control_initialized && (effect == MSI_MYSTIC_LIGHT_EFFECT_OFF
            || WriteEffect(effect, MSI_MYSTIC_LIGHT_SUPPORTED_ZONES, red, green, blue)));
    }

    return(ResetAnalogEffect() && WriteEffect(effect, MSI_MYSTIC_LIGHT_ALL_ANALOG_ZONES, red, green, blue));
}

bool MSIMysticLightSMBusController::WriteEffect(msi_mystic_light_effect effect, unsigned short mask, unsigned char red, unsigned char green, unsigned char blue)
{
    for(const msi_mystic_light_effect_command& command : effect_commands)
    {
        if(command.effect != effect)
        {
            continue;
        }

        /*-------------------------------------------------*\
        | Lightning uses a fixed red base color.            |
        \*-------------------------------------------------*/
        if(effect == MSI_MYSTIC_LIGHT_EFFECT_LIGHTNING)
        {
            if(!WriteColor(mask, 0xFF, 0x00, 0x00))
            {
                return(false);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        else if(!WriteColor(mask, red, green, blue))
        {
            return(false);
        }

        if(!SelectZones(mask))
        {
            return(false);
        }

        for(unsigned int j = 0; j < sizeof(command.parameters) / sizeof(command.parameters[0]); j++)
        {
            if(command.parameters[j].reg == 0)
            {
                break;
            }
            if(!WriteRegister(command.parameters[j].reg, command.parameters[j].value))
            {
                return(false);
            }
        }

        return(WriteCommand(effect, command.value));
    }

    return(false);
}

bool MSIMysticLightSMBusController::SetZoneEffect(msi_mystic_light_effect effect, unsigned short mask, unsigned char red, unsigned char green, unsigned char blue)
{
    if(!IsZoneEffect(effect))
    {
        return(false);
    }

    if(!static_control_initialized)
    {
        static_control_initialized = PrepareStaticControl();
        if(!static_control_initialized)
        {
            return(false);
        }
    }

    if(!SetMode(mask, MSI_MYSTIC_LIGHT_MODE_STATIC))
    {
        return(false);
    }

    if(effect == MSI_MYSTIC_LIGHT_EFFECT_OFF)
    {
        return(WriteColor(mask, 0, 0, 0));
    }
    if(effect == MSI_MYSTIC_LIGHT_EFFECT_DIRECT)
    {
        return(WriteColor(mask, red, green, blue));
    }

    return(WriteEffect(effect, mask, red, green, blue));
}

bool MSIMysticLightSMBusController::SetZoneColor(unsigned short mask, unsigned char red, unsigned char green, unsigned char blue)
{
    if(!static_control_initialized)
    {
        static_control_initialized = PrepareStaticControl();
        if(!static_control_initialized)
        {
            return(false);
        }
    }

    if(!WriteColor(mask, red, green, blue))
    {
        static_control_initialized = false;
        return(false);
    }

    return(true);
}

bool MSIMysticLightSMBusController::SetJRainbowMode(msi_mystic_light_jrainbow_mode mode, unsigned char red, unsigned char green, unsigned char blue)
{
    if(!SelectZones(0))
    {
        return(false);
    }

    if(mode == MSI_MYSTIC_LIGHT_JRAINBOW_OFF)
    {
        return(WriteCommand(MSI_MYSTIC_LIGHT_CMD_DIGITAL_ENABLE, 0)
            && SelectZones(MSI_MYSTIC_LIGHT_DIGITAL_ZONES)
            && WriteCommand(MSI_MYSTIC_LIGHT_CMD_DIGITAL_PRESET, 0));
    }

    /*-----------------------------------------------------*\
    | The firmware uses the same digital effect engine for  |
    | JRAINBOW1 and JCORSAIR.                               |
    \*-----------------------------------------------------*/
    if(!WriteCommand(MSI_MYSTIC_LIGHT_CMD_DIGITAL_ENABLE, 1)
    || !WriteCommand(0x84, 0xFE)
    || !WriteCommand(0x85, 0)
    || !WriteCommand(0xC1, 0)
    || !WriteCommand(0xC3, 0))
    {
        return(false);
    }

    for(const msi_mystic_light_jrainbow_command& effect : jrainbow_commands)
    {
        if(effect.mode != mode)
        {
            continue;
        }

        const bool preset = effect.command == MSI_MYSTIC_LIGHT_CMD_DIGITAL_PRESET;
        const bool prepared = preset ? WriteCommand(MSI_MYSTIC_LIGHT_CMD_DIGITAL_ENABLE, 0) : WriteCommand(0xAF, 0);
        return(prepared && WriteCommand(effect.command, effect.value)
            && (effect.color_mask == 0 || WriteColor(effect.color_mask, red, green, blue)));
    }

    if(mode != MSI_MYSTIC_LIGHT_JRAINBOW_STATIC || !WriteCommand(0xAF, 0)
    || !WriteColor(MSI_MYSTIC_LIGHT_DIGITAL_ZONES, red, green, blue) || !SelectZones(0))
    {
        return(false);
    }

    /*-----------------------------------------------------*\
    | Use only the digital mask during the color transfer   |
    | to preserve the analog zones' colors.                 |
    \*-----------------------------------------------------*/
    const bool colored = WriteCommand(MSI_MYSTIC_LIGHT_CMD_DIGITAL_STATIC, 0xFE)
                      && WriteColor(MSI_MYSTIC_LIGHT_DIGITAL_ZONES, red, green, blue);
    const bool committed = SelectZones(0) && WriteCommand(MSI_MYSTIC_LIGHT_CMD_DIGITAL_STATIC, 1);
    return(colored && committed);
}
