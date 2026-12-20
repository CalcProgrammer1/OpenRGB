/*---------------------------------------------------------*\
| super_io_pawnio.cpp                                       |
|                                                           |
|   Functions for interfacing with Super-IO using PawnIO    |
|                                                           |
|   Stephen Horvath (Steve-Tech)                05 May 2025 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <Windows.h>
#include "i2c_smbus_pawnio.h"
#include "LogManager.h"
#include "PawnIOLib.h"
#include "super_io.h"

#define GLOBAL_ISABUS_MUTEX_NAME "Global\\Access_ISABUS.HTP.Method"

static HANDLE   pawnio_handle               = NULL;
static HANDLE   global_isabus_access_handle = NULL;
static bool     pawnio_superio_initialized  = false;

static bool lock_isabus_mutex()
{
    if(global_isabus_access_handle == NULL)
    {
        global_isabus_access_handle = CreateMutexA(NULL, FALSE, GLOBAL_ISABUS_MUTEX_NAME);
    }

    if(global_isabus_access_handle == NULL)
    {
        return false;
    }

    DWORD wait_status = WaitForSingleObject(global_isabus_access_handle, 5000);
    return (wait_status == WAIT_OBJECT_0 || wait_status == WAIT_ABANDONED);
}

static void unlock_isabus_mutex()
{
    if(global_isabus_access_handle != NULL)
    {
        ReleaseMutex(global_isabus_access_handle);
    }
}

static int addr_to_pawnio(int addr)
{
    switch (addr)
    {
        case 0x2E:
            return 0;
        case 0x4E:
            return 1;
        default:
            return -1;
    }
}

/******************************************************************************************\
*                                                                                          *
*   pawnio_superio_enter                                                                   *
*                                                                                          *
*   Put the Super IO chip into Extended Function Mode                                      *
*                                                                                          *
\******************************************************************************************/

void superio_enter(int ioreg)
{
    HRESULT status;
    SIZE_T return_size;

    if(pawnio_handle == NULL)
    {
        status = i2c_smbus_pawnio::start_pawnio("LpcIO.bin", &pawnio_handle);
        if(status != S_OK)
        {
            return;
        }
        else
        {
            LOG_TRACE("[superio] LpcIO loaded");
        }
    }

    int in_reg = addr_to_pawnio(ioreg);

    if(in_reg == -1)
    {
        return;
    }

    const SIZE_T    in_size         = 1;
    ULONG64         in[in_size]     = {(ULONG64)in_reg};
    const SIZE_T    out_size        = 0;

    if(!lock_isabus_mutex())
    {
        LOG_ERROR("[superio] Failed to acquire %s mutex", GLOBAL_ISABUS_MUTEX_NAME);
        return;
    }

    status = pawnio_execute(pawnio_handle, "ioctl_select_slot", in, in_size, nullptr, out_size, &return_size);

    if(status != S_OK)
    {
        unlock_isabus_mutex();
        LOG_ERROR("[superio] LpcIO ioctl_select_slot failed with status %d", status);
        return;
    }

    superio_inb(ioreg, 0x87);
    superio_inb(ioreg, 0x87);

    unlock_isabus_mutex();
}


/******************************************************************************************\
*                                                                                          *
*   pawnio_superio_outb                                                                    *
*                                                                                          *
*   Write a byte to the Super IO configuration register                                    *
*                                                                                          *
\******************************************************************************************/

void superio_outb([[maybe_unused]] int ioreg, int reg, int val)
{
    if(pawnio_handle == NULL)
    {
        return;
    }

    const SIZE_T    in_size     = 2;
    ULONG64         in[in_size] = {(ULONG64)reg, (ULONG64)val};
    SIZE_T          return_size;

    if(!lock_isabus_mutex())
    {
        LOG_ERROR("[superio] Failed to acquire %s mutex", GLOBAL_ISABUS_MUTEX_NAME);
        return;
    }

    HRESULT         status      = pawnio_execute(pawnio_handle, "ioctl_superio_outb", in, in_size, NULL, 0, &return_size);

    unlock_isabus_mutex();

    if(status != S_OK)
    {
        LOG_ERROR("[superio] LpcIO ioctl_superio_outb failed at reg %04X, value %02X with status %d", reg, val, status);
    }
}


/******************************************************************************************\
*                                                                                          *
*   pawnio_superio_inb                                                                     *
*                                                                                          *
*   Read a byte from the Super IO configuration register                                   *
*                                                                                          *
\******************************************************************************************/

int superio_inb([[maybe_unused]] int ioreg, int reg)
{
    if(pawnio_handle == NULL)
    {
        return -1;
    }

    const SIZE_T    in_size     = 1;
    ULONG64         in[in_size] = {(ULONG64)reg};
    const SIZE_T    out_size    = 1;
    ULONG64         out[out_size];
    SIZE_T          return_size;

    if(!lock_isabus_mutex())
    {
        LOG_ERROR("[superio] Failed to acquire %s mutex", GLOBAL_ISABUS_MUTEX_NAME);
        return -1;
    }

    HRESULT         status      = pawnio_execute(pawnio_handle, "ioctl_superio_inb", in, in_size, out, out_size, &return_size);

    unlock_isabus_mutex();

    if(status != S_OK)
    {
        LOG_ERROR("[superio] LpcIO ioctl_superio_inb failed at reg %04X with status %d", reg, status);
        return -1;
    }

    return((int)out[0]);
}
