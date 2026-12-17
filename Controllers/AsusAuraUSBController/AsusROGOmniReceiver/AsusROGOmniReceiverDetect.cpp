/*---------------------------------------------------------*\
| AsusROGOmniReceiverDetect.cpp                             |
|                                                           |
|   Detector for ASUS ROG Omni Receiver LampArray devices   |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <cstring>
#include <cwchar>
#include <hidapi.h>
#include "DetectionManager.h"
#include "HIDLampArrayController.h"
#include "LogManager.h"
#include "RGBController_HIDLampArray.h"

/*---------------------------------------------------------*\
| ASUS ROG Omni Receiver USB IDs and HID endpoints          |
\*---------------------------------------------------------*/
#define AURA_USB_VID                        0x0B05
#define AURA_ROG_OMNI_RECEIVER_PID          0x1ACE

#define OMNI_CONTROL_INTERFACE              2
#define OMNI_CONTROL_USAGE_PAGE             0xFF00
#define OMNI_LAMPARRAY_USAGE_PAGE           0x0059
#define OMNI_LAMPARRAY_USAGE                0x0001

/*---------------------------------------------------------*\
| ASUS ROG Omni Receiver WDL gate protocol constants        |
\*---------------------------------------------------------*/
#define OMNI_REPORT_SIZE                    64
#define OMNI_REPORT_ID                      0x02
#define OMNI_CMD_QUERY                      0x12
#define OMNI_SUBCMD_GET_WDL_STATE           0x16
#define OMNI_CMD_SWITCH_WDL                 0x73
#define OMNI_SUBCMD_NONE                    0x00
#define OMNI_ERR_HIGH                       0xFF
#define OMNI_ERR_LOW                        0xAA
#define OMNI_STATE_OFFSET                   5
#define OMNI_MIN_REPLY_SIZE                 6
#define OMNI_WDL_ENABLED                    0x01
#define OMNI_MAX_FLUSH_READS                16
#define OMNI_MAX_REPLY_READS                8
#define OMNI_READ_TIMEOUT_MS                200

static bool SerialMatches(const wchar_t* a, const wchar_t* b)
{
    if(!a || !b || a[0] == L'\0' || b[0] == L'\0')
    {
        return true;
    }

    return(wcscmp(a, b) == 0);
}

static bool IsOmniControlInterface(const hid_device_info* candidate, const wchar_t* target_serial)
{
    if(!candidate || !candidate->path)
    {
        return false;
    }

    if(candidate->interface_number != OMNI_CONTROL_INTERFACE)
    {
        return false;
    }

    if(candidate->usage_page != OMNI_CONTROL_USAGE_PAGE && candidate->usage_page != 0)
    {
        return false;
    }

    return SerialMatches(candidate->serial_number, target_serial);
}

static void FlushOmniInput(hid_device* dev)
{
    unsigned char discard[OMNI_REPORT_SIZE];

    for(int attempt = 0; attempt < OMNI_MAX_FLUSH_READS; attempt++)
    {
        if(hid_read_timeout(dev, discard, sizeof(discard), 0) <= 0)
        {
            break;
        }
    }
}

static bool ExchangeOmniCommand
    (
    hid_device*             dev,
    const unsigned char*    request,
    unsigned char           expected_cmd,
    unsigned char           expected_sub,
    unsigned char*          reply
    )
{
    FlushOmniInput(dev);

    if(hid_write(dev, request, OMNI_REPORT_SIZE) < 0)
    {
        return false;
    }

    for(int attempt = 0; attempt < OMNI_MAX_REPLY_READS; attempt++)
    {
        int bytes_read = hid_read_timeout(dev, reply, OMNI_REPORT_SIZE, OMNI_READ_TIMEOUT_MS);

        if(bytes_read <= 0)
        {
            return false;
        }

        if(bytes_read < OMNI_MIN_REPLY_SIZE || reply[0] != OMNI_REPORT_ID)
        {
            continue;
        }

        if(reply[1] == OMNI_ERR_HIGH && reply[2] == OMNI_ERR_LOW)
        {
            return false;
        }

        if(reply[1] == expected_cmd && reply[2] == expected_sub)
        {
            return true;
        }
    }

    return false;
}

static bool EnsureOmniLampArrayEnabled(hid_device* ctrl_dev)
{
    unsigned char query_pkt[OMNI_REPORT_SIZE];
    unsigned char switch_pkt[OMNI_REPORT_SIZE];
    unsigned char reply[OMNI_REPORT_SIZE];

    memset(query_pkt, 0x00, sizeof(query_pkt));
    query_pkt[0] = OMNI_REPORT_ID;
    query_pkt[1] = OMNI_CMD_QUERY;
    query_pkt[2] = OMNI_SUBCMD_GET_WDL_STATE;

    if(ExchangeOmniCommand(ctrl_dev, query_pkt, OMNI_CMD_QUERY, OMNI_SUBCMD_GET_WDL_STATE, reply))
    {
        if(reply[OMNI_STATE_OFFSET] == OMNI_WDL_ENABLED)
        {
            return true;
        }
    }

    memset(switch_pkt, 0x00, sizeof(switch_pkt));
    switch_pkt[0]                   = OMNI_REPORT_ID;
    switch_pkt[1]                   = OMNI_CMD_SWITCH_WDL;
    switch_pkt[OMNI_STATE_OFFSET]   = OMNI_WDL_ENABLED;

    if(!ExchangeOmniCommand(ctrl_dev, switch_pkt, OMNI_CMD_SWITCH_WDL, OMNI_SUBCMD_NONE, reply))
    {
        return false;
    }

    return(reply[OMNI_STATE_OFFSET] == OMNI_WDL_ENABLED);
}

static void UnlockOmniReceiver(const wchar_t* serial_number)
{
    hid_device_info* devs = hid_enumerate(AURA_USB_VID, AURA_ROG_OMNI_RECEIVER_PID);

    for(hid_device_info* cur = devs; cur != NULL; cur = cur->next)
    {
        if(IsOmniControlInterface(cur, serial_number))
        {
            hid_device* ctrl_dev = hid_open_path(cur->path);

            if(ctrl_dev)
            {
                bool enabled = EnsureOmniLampArrayEnabled(ctrl_dev);

                LOG_DEBUG("[ASUS ROG Omni Receiver] HID LampArray unlock %s", enabled ? "succeeded" : "failed");
                hid_close(ctrl_dev);
            }

            break;
        }
    }

    hid_free_enumeration(devs);
}

DetectedControllers DetectAsusROGOmniReceiver(hid_device_info* info, const std::string& /*name*/)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    /*-----------------------------------------------------*\
    | Unlock HID LampArray forwarding on the receiver       |
    | before opening the LampArray interface.               |
    \*-----------------------------------------------------*/
    UnlockOmniReceiver(info->serial_number);

    dev = hid_open_path(info->path);

    if(dev)
    {
        HIDLampArrayController* controller = new HIDLampArrayController(dev, info->path);

        if(controller->GetLampCount() > 0)
        {
            /*---------------------------------------------*\
            | Switch out of Autonomous mode so Direct mode  |
            | updates take effect immediately.              |
            \*---------------------------------------------*/
            controller->SetLampArrayControlReport(0);

            RGBController_HIDLampArray* rgb_controller = new RGBController_HIDLampArray(controller);

            detected_controllers.push_back(rgb_controller);
        }
        else
        {
            delete controller;
        }
    }

    return(detected_controllers);
}

/*---------------------------------------------------------*\
| ASUS ROG Omni Receiver Detector                           |
\*---------------------------------------------------------*/
REGISTER_HID_DETECTOR_PU("ASUS ROG Omni Receiver", DetectAsusROGOmniReceiver, AURA_USB_VID, AURA_ROG_OMNI_RECEIVER_PID, OMNI_LAMPARRAY_USAGE_PAGE, OMNI_LAMPARRAY_USAGE);
