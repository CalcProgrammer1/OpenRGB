/*---------------------------------------------------------*\
| MSIMysticLightSMBusControllerDetect.cpp                   |
|                                                           |
|   Detector for MSI Mystic Light SMBus motherboards        |
|                                                           |
|   MegaBytesMe                                 19 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "DetectionManager.h"
#include "dmiinfo.h"
#include "pci_ids.h"
#include "RGBController_MSIMysticLightSMBus.h"

typedef struct
{
    const char*     mainboard;
    unsigned short  pci_vendor;
    unsigned short  pci_device;
    unsigned short  pci_subsystem_vendor;
    unsigned short  pci_subsystem_device;
} msi_mystic_light_smbus_device;

static const msi_mystic_light_smbus_device device_list[] =
{
    { "X470 GAMING PRO CARBON (MS-7B78)", AMD_VEN, AMD_FCH_SMBUS_DEV, MSI_SUB_VEN, 0x7B78 },
};

DetectedControllers DetectMSIMysticLightSMBusControllers(std::vector<i2c_smbus_interface*>& buses)
{
    DetectedControllers detected_controllers;
    DMIInfo             board;
    std::string         mainboard = board.getMainboard();

    for(unsigned int dev_idx = 0; dev_idx < sizeof(device_list) / sizeof(device_list[0]); dev_idx++)
    {
        if(mainboard != device_list[dev_idx].mainboard)
        {
            continue;
        }

        for(unsigned int bus_idx = 0; bus_idx < buses.size(); bus_idx++)
        {
            i2c_smbus_interface* bus = buses[bus_idx];
            if(bus->info.pci_vendor           == device_list[dev_idx].pci_vendor
            && bus->info.pci_device           == device_list[dev_idx].pci_device
            && bus->info.pci_subsystem_vendor == device_list[dev_idx].pci_subsystem_vendor
            && bus->info.pci_subsystem_device == device_list[dev_idx].pci_subsystem_device
            && MSIMysticLightSMBusController::IsSupported(bus))
            {
                detected_controllers.push_back(new RGBController_MSIMysticLightSMBus(bus));
                return(detected_controllers);
            }
        }
    }

    return(detected_controllers);
}

REGISTER_I2C_DETECTOR("MSI Mystic Light SMBus", DetectMSIMysticLightSMBusControllers);
