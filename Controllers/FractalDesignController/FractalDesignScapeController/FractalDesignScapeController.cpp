/*---------------------------------------------------------*\
| FractalDesignScapeController.cpp                          |
|                                                           |
|   Driver for Fractal Design Scape headset                 |
|                                                           |
|   InterStella0                                16 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <algorithm>
#include <cstdio>
#include <cstring>
#include "FractalDesignScapeController.h"
#include "LogManager.h"
#include "StringUtils.h"

FractalDesignScapeController::FractalDesignScapeController(hid_device* dev_handle, const hid_device_info& info, std::string dev_name)
{
    dev                     = dev_handle;
    location                = info.path;
    name                    = dev_name;
    write_running           = true;
    write_pending           = false;
    write_queued            = false;
    write_thread            = std::thread(&FractalDesignScapeController::WriteThread, this);
    streaming_keep_alive    = false;
    memset(keep_alive_frame, 0, FRACTAL_SCAPE_FRAME_SIZE);
}

FractalDesignScapeController::~FractalDesignScapeController()
{
    if(write_thread.joinable())
    {
        write_mutex.lock();
        write_running = false;
        write_mutex.unlock();

        write_cv.notify_all();
        write_thread.join();
    }

    if(streaming_thread.joinable())
    {
        StopStream();
    }
    hid_close(dev);
}

std::string FractalDesignScapeController::GetDeviceLocation()
{
    return("HID: " + location);
}

std::string FractalDesignScapeController::GetNameString()
{
    return(name);
}

std::string FractalDesignScapeController::GetSerialString()
{
    wchar_t serial_string[128];
    int ret = hid_get_serial_number_string(dev, serial_string, 128);

    if(ret != 0)
    {
        return("");
    }

    return(StringUtils::wstring_to_string(serial_string));
}

std::string FractalDesignScapeController::GetFirmwareVersion()
{
    unsigned char request[FRACTAL_SCAPE_REPORT_SIZE]    =
    {
        FRACTAL_SCAPE_REPORT_ID,
        FRACTAL_SCAPE_CMD_HEADSET,
        FRACTAL_SCAPE_CMD_FIRMWARE
    };
    unsigned char response[FRACTAL_SCAPE_REPORT_SIZE]   = { 0 };

    bool responded = SendCommand(request, response);
    if(!responded)
    {
        return("");
    }

    /*-----------------------------------------------------*\
    | Version bytes are BCD, 03 30 00 is 03.30.00           |
    \*-----------------------------------------------------*/
    char version[9];
    snprintf(version, sizeof(version), "%02X.%02X.%02X", response[4], response[5], response[6]);

    return(std::string(version));
}

bool FractalDesignScapeController::WriteEffect(unsigned char slot, unsigned char* package, unsigned int length)
{
    unsigned char checksum = 0;
    for(unsigned int byte_idx = 0; byte_idx < length; byte_idx++)
    {
        checksum += package[byte_idx];
    }

    unsigned char response[FRACTAL_SCAPE_REPORT_SIZE]       = { 0 };
    unsigned char set_request[FRACTAL_SCAPE_REPORT_SIZE]    =
    {
        FRACTAL_SCAPE_REPORT_ID,
        FRACTAL_SCAPE_CMD_EFFECT,
        FRACTAL_SCAPE_CMD_SET_EFFECT,
        slot,
        checksum,
        (unsigned char)(length & 0xFF),
        (unsigned char)(length >> 8)
    };

    if(!SendCommand(set_request, response))
    {
        return(false);
    }

    /*-----------------------------------------------------*\
    | Send data chunks with specified concurrent chunks     |
    | for faster upload                                     |
    \*-----------------------------------------------------*/
    unsigned int chunk_count    = (length + FRACTAL_SCAPE_MAX_CHUNK - 1) / FRACTAL_SCAPE_MAX_CHUNK;
    unsigned int chunks_sent    = 0;
    unsigned int chunks_acked   = 0;

    while(chunks_acked < chunk_count)
    {
        while(chunks_sent < chunk_count && chunks_sent - chunks_acked < FRACTAL_SCAPE_CHUNKS_IN_FLIGHT)
        {
            unsigned int    offset  = chunks_sent * FRACTAL_SCAPE_MAX_CHUNK;
            unsigned int    chunk   = std::min(length - offset, (unsigned int)FRACTAL_SCAPE_MAX_CHUNK);
            unsigned char   chunk_request[FRACTAL_SCAPE_REPORT_SIZE] =
            {
                FRACTAL_SCAPE_REPORT_ID,
                FRACTAL_SCAPE_CMD_EFFECT,
                FRACTAL_SCAPE_CMD_SEND_EFFECT,
                (unsigned char)chunk
            };

            memcpy(&chunk_request[4], &package[offset], chunk);

            if(hid_write(dev, chunk_request, FRACTAL_SCAPE_REPORT_SIZE) < 0)
            {
                LOG_ERROR("[%s] Write failed for effect chunk %u", FRACTAL_SCAPE_NAME, chunks_sent);
                return(false);
            }

            chunks_sent++;
        }

        if(!ReadReply(FRACTAL_SCAPE_CMD_EFFECT, FRACTAL_SCAPE_CMD_SEND_EFFECT, response))
        {
            return(false);
        }

        chunks_acked++;
    }

    /*-----------------------------------------------------*\
    | Commit                                                |
    \*-----------------------------------------------------*/
    unsigned char commit_request[FRACTAL_SCAPE_REPORT_SIZE] =
    {
        FRACTAL_SCAPE_REPORT_ID,
        FRACTAL_SCAPE_CMD_EFFECT,
        FRACTAL_SCAPE_CMD_COMMIT_EFFECT
    };
    return(SendCommand(commit_request, response));
}

bool FractalDesignScapeController::SelectEffectSlot(unsigned char slot)
{
    unsigned char request[FRACTAL_SCAPE_REPORT_SIZE]    = { FRACTAL_SCAPE_REPORT_ID, FRACTAL_SCAPE_CMD_EFFECT, FRACTAL_SCAPE_CMD_SELECT_SLOT, slot };
    unsigned char response[FRACTAL_SCAPE_REPORT_SIZE]   = { 0 };

    return(SendCommand(request, response));
}

bool FractalDesignScapeController::SendFrame(const unsigned char* frame)
{
    write_keep_alive_mutex.lock();
    memcpy(keep_alive_frame, frame, FRACTAL_SCAPE_FRAME_SIZE);
    bool result = SendStream(FRACTAL_SCAPE_CMD_STREAM_FRAME, frame);
    write_keep_alive_mutex.unlock();

    return(result);
}

bool FractalDesignScapeController::SendStream(unsigned char command, const unsigned char* frame)
{
    unsigned char request[FRACTAL_SCAPE_REPORT_SIZE]    =
    {
        FRACTAL_SCAPE_REPORT_ID,
        FRACTAL_SCAPE_CMD_STREAM,
        command,
        0x00,
        FRACTAL_SCAPE_STREAM_BRIGHTNESS
    };

    if(frame != NULL)
    {
        memcpy(&request[5], frame, FRACTAL_SCAPE_FRAME_SIZE);
    }

    /*-----------------------------------------------------*\
    | Fire and forget                                       |
    \*-----------------------------------------------------*/
    return(hid_write(dev, request, FRACTAL_SCAPE_REPORT_SIZE) >= 0);
}

bool FractalDesignScapeController::SendCommand(unsigned char* payload, unsigned char* response)
{
    /*-----------------------------------------------------*\
    | Drop any stale replies from earlier requests          |
    \*-----------------------------------------------------*/
    while(hid_read_timeout(dev, response, FRACTAL_SCAPE_REPORT_SIZE, 0) > 0)
    {
    }

    if(hid_write(dev, payload, FRACTAL_SCAPE_REPORT_SIZE) < 0)
    {
        LOG_ERROR("[%s] Write failed for command %02X %02X", FRACTAL_SCAPE_NAME, payload[1], payload[2]);
        return(false);
    }

    return(ReadReply(payload[1], payload[2], response));
}

bool FractalDesignScapeController::ReadReply(unsigned char command, unsigned char subcommand, unsigned char* response)
{
    /*-----------------------------------------------------*\
    | Read until the reply echoes the command bytes         |
    \*-----------------------------------------------------*/
    for(int attempt = 0; attempt < FRACTAL_SCAPE_READ_ATTEMPTS; attempt++)
    {
        int bytes_read = hid_read_timeout(dev, response, FRACTAL_SCAPE_REPORT_SIZE, FRACTAL_SCAPE_TIMEOUT_MS);

        if(bytes_read < 0)
        {
            LOG_ERROR("[%s] Read failed for command %02X %02X", FRACTAL_SCAPE_NAME, command, subcommand);
            return(false);
        }

        if(bytes_read == 0)
        {
            LOG_WARNING("[%s] Timeout for command %02X %02X", FRACTAL_SCAPE_NAME, command, subcommand);
            return(false);
        }

        if(response[1] == command && response[2] == subcommand)
        {
            if(response[3] != 0)
            {
                LOG_ERROR("[%s] Rejected %02X %02X (status %02X)", FRACTAL_SCAPE_NAME, command, subcommand, response[3]);
                return(false);
            }

            return(true);
        }
    }

    LOG_WARNING("[%s] Too many attempts for command %02X %02X", FRACTAL_SCAPE_NAME, command, subcommand);
    return(false);
}

void FractalDesignScapeController::QueueEffect(std::vector<unsigned char> package, unsigned char slot)
{
    write_mutex.lock();
    pending_package = package;
    pending_slot    = slot;
    write_pending   = true;
    write_queued    = true;
    write_mutex.unlock();

    write_cv.notify_all();
}

/*---------------------------------------------------------*\
| "debounced" upload, where it sends the latest update      |
| 500 ms after it was queued. Inbetween are merged.         |
\*---------------------------------------------------------*/
void FractalDesignScapeController::WriteThread()
{
    std::unique_lock<std::mutex> lock(write_mutex);

    while(true)
    {
        write_cv.wait(lock, [this]{ return(write_pending || !write_running); });

        if(!write_pending)
        {
            break;
        }

        while(write_running && write_cv.wait_for(lock, std::chrono::milliseconds(FRACTAL_SCAPE_UPLOAD_DELAY_MS), [this]{ return(write_queued || !write_running); }))
        {
            write_queued = false;
        }

        if(!write_pending)
        {

            /*-----------------------------------------------------*\
            | Needed when changing to streaming, cancel ongoing     |
            | upload                                                |
            \*-----------------------------------------------------*/
            continue;
        }

        if(!write_running)
        {
            break;
        }

        std::vector<unsigned char>  package = pending_package;
        unsigned char               slot = pending_slot;
        write_pending = false;

        lock.unlock();

        bool result = true;
        if(package.size() > 0)
        {
            LOG_DEBUG("[%s] Uploading package %u, slot %u", FRACTAL_SCAPE_NAME, (unsigned int)package.size(), (unsigned int)slot);
            result = WriteEffect(slot, package.data(), (unsigned int)package.size());
        }

        if(result)
        {
            LOG_DEBUG("[%s] Selecting slot %u", FRACTAL_SCAPE_NAME, (unsigned int)slot);
            result = SelectEffectSlot(slot);
        }

        if(!result)
        {
            LOG_ERROR("[%s] Write Effect failed", FRACTAL_SCAPE_NAME);
        }

        lock.lock();
    }
}

bool FractalDesignScapeController::StartStream()
{
    if(streaming_thread.joinable())
    {
        return(true);
    }

    /*-----------------------------------------------------*\
    | Drop any stale uploads                                |
    \*-----------------------------------------------------*/
    write_mutex.lock();
    write_pending = false;
    write_mutex.unlock();

    /*-----------------------------------------------------*\
    | Direct mode needs effect slot                         |
    \*-----------------------------------------------------*/
    if(!SelectEffectSlot(FRACTAL_SCAPE_EFFECT_SLOT))
    {
        LOG_ERROR("[%s] Failed to select slot 1 for streaming.", FRACTAL_SCAPE_NAME);
        return(false);
    }

    if(!SendStream(FRACTAL_SCAPE_CMD_STREAM_START, NULL))
    {
        LOG_ERROR("[%s] Failed to start stream", FRACTAL_SCAPE_NAME);
        return(false);
    }

    streaming_keep_alive    = true;
    streaming_thread        = std::thread(&FractalDesignScapeController::StreamKeepAliveThread, this);

    return(true);
}

bool FractalDesignScapeController::StopStream()
{
    if(streaming_thread.joinable())
    {
        write_keep_alive_mutex.lock();
        streaming_keep_alive = false;
        write_keep_alive_mutex.unlock();

        keep_alive_condition.notify_all();
        streaming_thread.join();
    }

    if(!SendStream(FRACTAL_SCAPE_CMD_STREAM_STOP, NULL))
    {
        LOG_ERROR("[%s] Failed to stop stream, but keep alive is dead!", FRACTAL_SCAPE_NAME);
        return(false);
    }

    return(true);
}

void FractalDesignScapeController::StreamKeepAliveThread()
{
    std::unique_lock<std::mutex> lock(write_keep_alive_mutex);

    while(true)
    {
        bool result = keep_alive_condition.wait_for(lock, std::chrono::seconds(2), [this]{ return(!streaming_keep_alive); });

        if(result)
        {
            break;
        }

        if(!SendStream(FRACTAL_SCAPE_CMD_STREAM_FRAME, keep_alive_frame))
        {
            LOG_WARNING("[%s] Failed to send keep alive", FRACTAL_SCAPE_NAME);
        }
    }
}
