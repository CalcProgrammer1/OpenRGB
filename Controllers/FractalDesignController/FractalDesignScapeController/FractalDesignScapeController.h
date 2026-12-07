/*---------------------------------------------------------*\
| FractalDesignScapeController.h                            |
|                                                           |
|   Driver for Fractal Design Scape headset                 |
|                                                           |
|   InterStella0                                16 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <string>
#include <hidapi.h>
#include "RGBController.h"

#define FRACTAL_SCAPE_NAME                  "Fractal Design Scape"

/*---------------------------------------------------------*\
| Report format                                             |
\*---------------------------------------------------------*/
#define FRACTAL_SCAPE_REPORT_ID             0x02
#define FRACTAL_SCAPE_REPORT_SIZE           64      /* Including report ID      */
#define FRACTAL_SCAPE_MAX_CHUNK             60      /* Effect bytes per report  */
#define FRACTAL_SCAPE_CHUNKS_IN_FLIGHT      4       /* Measured to be the best with some headroom, 8 or higher it starts dropping.  */
#define FRACTAL_SCAPE_TIMEOUT_MS            2000
#define FRACTAL_SCAPE_READ_ATTEMPTS         10
#define FRACTAL_SCAPE_EFFECT_MAGIC_0        0xA5
#define FRACTAL_SCAPE_EFFECT_MAGIC_1        0x5A
#define FRACTAL_SCAPE_UPLOAD_DELAY_MS       500

/*---------------------------------------------------------*\
| Lighting layout                                           |
\*---------------------------------------------------------*/
#define FRACTAL_SCAPE_LEDS_PER_CUP          6
#define FRACTAL_SCAPE_LED_COUNT             12
#define FRACTAL_SCAPE_FRAME_RATE            20
#define FRACTAL_SCAPE_FRAME_SIZE            (FRACTAL_SCAPE_LED_COUNT * 3)
#define FRACTAL_SCAPE_HEADER_SIZE           48
#define FRACTAL_SCAPE_EFFECT_SLOT           1

/*---------------------------------------------------------*\
| Direct mode commands                                      |
\*---------------------------------------------------------*/
#define FRACTAL_SCAPE_CMD_STREAM            0xA5
#define FRACTAL_SCAPE_CMD_STREAM_FRAME      0x01
#define FRACTAL_SCAPE_CMD_STREAM_START      0xF0
#define FRACTAL_SCAPE_CMD_STREAM_STOP       0xF1
#define FRACTAL_SCAPE_STREAM_BRIGHTNESS     0xFF

/*---------------------------------------------------------*\
| Effect commands (family 0xA4)                             |
\*---------------------------------------------------------*/
#define FRACTAL_SCAPE_CMD_EFFECT            0xA4
#define FRACTAL_SCAPE_CMD_SET_EFFECT        0x01
#define FRACTAL_SCAPE_CMD_SEND_EFFECT       0x02
#define FRACTAL_SCAPE_CMD_COMMIT_EFFECT     0x03
#define FRACTAL_SCAPE_CMD_SELECT_SLOT       0x04
#define FRACTAL_SCAPE_CMD_READ_EFFECT       0x05

/*---------------------------------------------------------*\
| Headset queries (family 0xF1)                             |
\*---------------------------------------------------------*/
#define FRACTAL_SCAPE_CMD_HEADSET           0xF1
#define FRACTAL_SCAPE_CMD_FIRMWARE          0x01
#define FRACTAL_SCAPE_CMD_SERIAL            0x02
#define FRACTAL_SCAPE_CMD_STATUS            0x21

/*---------------------------------------------------------*\
| Effect types, as stored in the effect metadata            |
\*---------------------------------------------------------*/
enum
{
    FRACTAL_SCAPE_MODE_STILL                = 0x01,
    FRACTAL_SCAPE_MODE_OFF                  = 0x0A,

    /*-----------------------------------------------------*\
    | OpenRGB Only                                          |
    \*-----------------------------------------------------*/
    FRACTAL_SCAPE_MODE_DIRECT               = 0xFE,
    FRACTAL_SCAPE_MODE_CUSTOM               = 0xFF,
};

class FractalDesignScapeController
{
public:
    FractalDesignScapeController(hid_device* dev_handle, const hid_device_info& info, std::string dev_name);
    ~FractalDesignScapeController();

    std::string     GetDeviceLocation();
    std::string     GetNameString();
    std::string     GetSerialString();
    std::string     GetFirmwareVersion();

    bool            WriteEffect(unsigned char slot, unsigned char* package, unsigned int length);
    bool            SelectEffectSlot(unsigned char slot);
    void            QueueEffect(std::vector<unsigned char> package, unsigned char slot);

    bool            SendFrame(const unsigned char* frame);
    bool            StartStream();
    bool            StopStream();

private:
    hid_device*                 dev;
    std::string                 location;
    std::string                 name;

    std::thread                 write_thread;
    std::mutex                  write_mutex;
    bool                        write_running;
    bool                        write_pending;
    bool                        write_queued;
    std::condition_variable     write_cv;
    std::vector<unsigned char>  pending_package;
    unsigned char               pending_slot;

    std::condition_variable     keep_alive_condition;
    std::mutex                  write_keep_alive_mutex;
    std::thread                 streaming_thread;
    bool                        streaming_keep_alive;
    unsigned char               keep_alive_frame[FRACTAL_SCAPE_FRAME_SIZE];

    bool            SendCommand(unsigned char* payload, unsigned char* response);
    bool            SendStream(unsigned char command, const unsigned char* frame);
    bool            ReadReply(unsigned char command, unsigned char subcommand, unsigned char* response);

    void            WriteThread();
    void            StreamKeepAliveThread();
};
