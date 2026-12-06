/*---------------------------------------------------------*\
| MSIFunctionLEDSuperIOController.cpp                       |
|                                                           |
|   Driver for MSI motherboard Super-IO function LEDs       |
|                                                           |
|   MegaBytesMe                                 06 Dec 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <cstdio>
#include "MSIFunctionLEDSuperIOController.h"
#include "super_io.h"

#define MSI_FUNCTION_LED_SIO_LDN    0x12
#define MSI_FUNCTION_LED_REG_MODE   0xE4

MSIFunctionLEDSuperIOController::MSIFunctionLEDSuperIOController(int sio_port, std::string device_name)
{
    sio_addr = sio_port;
    name     = device_name;
}

MSIFunctionLEDSuperIOController::~MSIFunctionLEDSuperIOController()
{
}

std::string MSIFunctionLEDSuperIOController::GetDeviceName()
{
    return(name);
}

std::string MSIFunctionLEDSuperIOController::GetDeviceLocation()
{
    char buf[32];
    snprintf(buf, sizeof(buf), "Super-IO: 0x%02X, LDN 0x%02X", sio_addr, MSI_FUNCTION_LED_SIO_LDN);
    return(std::string(buf));
}

bool MSIFunctionLEDSuperIOController::SetMode(msi_function_led_mode mode)
{
    if(mode != MSI_FUNCTION_LED_MODE_OFF
    && mode != MSI_FUNCTION_LED_MODE_STEADY
    && mode != MSI_FUNCTION_LED_MODE_BREATHING)
    {
        return(false);
    }

    superio_enter(sio_addr);

    const int id_high = superio_inb(sio_addr, SIO_REG_DEVID);
    const int id_low  = superio_inb(sio_addr, SIO_REG_DEVID + 1);
    if(id_high < 0 || id_low < 0 || (((id_high << 8) | id_low) & SIO_ID_MASK) != SIO_NCT6795_ID)
    {
        return(false);
    }

    const int previous_ldn = superio_inb(sio_addr, SIO_REG_LOGDEV);
    if(previous_ldn < 0)
    {
        return(false);
    }

    superio_outb(sio_addr, SIO_REG_LOGDEV, MSI_FUNCTION_LED_SIO_LDN);

    bool updated = false;
    if(superio_inb(sio_addr, SIO_REG_LOGDEV) == MSI_FUNCTION_LED_SIO_LDN)
    {
        const int current = superio_inb(sio_addr, MSI_FUNCTION_LED_REG_MODE);
        if(current >= 0)
        {
            const int value = (current & 0xF0) | mode;
            superio_outb(sio_addr, MSI_FUNCTION_LED_REG_MODE, value);
            updated = (superio_inb(sio_addr, MSI_FUNCTION_LED_REG_MODE) == value);
        }
    }

    superio_outb(sio_addr, SIO_REG_LOGDEV, previous_ldn);
    return(updated);
}
