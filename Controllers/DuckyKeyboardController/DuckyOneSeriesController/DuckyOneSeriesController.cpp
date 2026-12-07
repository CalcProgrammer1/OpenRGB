/*---------------------------------------------------------*\
| DuckyOneSeriesController.cpp                              |
|                                                           |
|   Low-level HID driver for the Ducky One Series RGB       |
|   keyboard (DKON1708ST, VID:PID 04D9:0245).               |
|                                                           |
|   stef.dev@free.fr                            13 Oct 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstring>
#include <thread>
#include "DuckyOneSeriesController.h"
#include "LogManager.h"
#include "StringUtils.h"

/*---------------------------------------------------------*\
| Read timeout for a normal request/response pair.          |
| The device answers in ~2 ms; 100 ms only bounds the       |
| worst case.                                               |
\*---------------------------------------------------------*/
#define DUCKY_READ_TIMEOUT_MS       100

/*---------------------------------------------------------*\
| Pauses between protocol reports, in milliseconds. The     |
| device acknowledges every report, but its dispatcher      |
| needs a gap before the next report of the same sequence:  |
| 5 ms between the chunks of one frame or upload, 10 ms per |
| config step, 20 ms when the animation or paint mode       |
| changes, and 50 ms before the Color Wave/Rain activation  |
| is repeated                                               |
\*---------------------------------------------------------*/
#define DUCKY_CHUNK_DELAY_MS            5
#define DUCKY_STEP_DELAY_MS             10
#define DUCKY_MODE_SWITCH_DELAY_MS      20
#define DUCKY_EFFECT_REPEAT_DELAY_MS    50

/*---------------------------------------------------------*\
| Color Cycle brightness levels (G channel of the           |
| bytes 8-10 triple; R=0xFF, B=0x00 fixed)                  |
\*---------------------------------------------------------*/
static const unsigned char DUCKY_COLOR_CYCLE_BRIGHTNESS[] = { 0x33, 0x46, 0x59, 0x6C, 0x7F };

/*---------------------------------------------------------*\
| Color Wave alternate speed table (vertical only:          |
| F->B flag 0x02 / B->F flag 0x06 -- NOT for R->L 0x04)     |
\*---------------------------------------------------------*/
static const unsigned char DUCKY_COLOR_WAVE_ALT_SPEED[] = { 0x33, 0x2F, 0x2B, 0x27, 0x23, 0x1F, 0x1B };

/*---------------------------------------------------------*\
| Effect default parameters (speed, flag, param). The       |
| device takes no defaults of its own, so every effect      |
| starts with the values below                              |
|                                                           |
| Rain's param is the drop-spawn modulus, INVERTED on       |
| the wire: smaller = more drops. 0x33 (51) is the          |
| medium default. OpenRGB has no dedicated coverage         |
| control, so the density stays at this default.            |
\*---------------------------------------------------------*/
typedef struct
{
    unsigned char speed;
    unsigned char flag;
    unsigned char param;
} ducky_effect_defaults;

static const ducky_effect_defaults effect_defaults[] =
{
    { 0x00, 0x00, 0x00 },   /* 0x00: Static (no entry - 0xFE marker only) */
    { 0x00, 0x80, 0xFF },   /* 0x01: Full Random (speed unused)           */
    { 0x31, 0x20, 0xFF },   /* 0x02: Breathing                            */
    { 0x31, 0x00, 0xFF },   /* 0x03: Color Cycle                          */
    { 0x38, 0x80, 0xFF },   /* 0x04: Reactive                             */
    { 0x3C, 0x02, 0x0A },   /* 0x05: Color Wave                           */
    { 0x78, 0x80, 0xFF },   /* 0x06: Aurora                               */
    { 0x6C, 0x80, 0xFF },   /* 0x07: Ripple                               */
    { 0x38, 0x80, 0x33 },   /* 0x08: Rain (medium coverage)               */
    { 0x2D, 0x80, 0x04 },   /* 0x09: Snake                                */
    { 0x00, 0x00, 0x00 },   /* 0x0A: unused (device rejects)              */
    { 0x00, 0x00, 0x00 },   /* 0x0B: unused (dead code)                   */
};

/*---------------------------------------------------------*\
| Speed tables: per-effect discrete timing values           |
|                                                           |
| OpenRGB speed (0-255) maps to a table index.              |
| Index 0 = slowest, last index = fastest.                  |
\*---------------------------------------------------------*/
typedef struct
{
    const unsigned char*    values;
    unsigned char           count;
} ducky_speed_table;

static const unsigned char speed_vals_breathing[]    = { 0x46, 0x3C, 0x37, 0x31, 0x2C, 0x26, 0x1C };
static const unsigned char speed_vals_color_cycle[]  = { 0x5A, 0x50, 0x3C, 0x31, 0x28, 0x1E, 0x14 };
static const unsigned char speed_vals_reactive[]     = { 0x50, 0x46, 0x41, 0x38, 0x2D, 0x14 };
static const unsigned char speed_vals_color_wave[]   = { 0x50, 0x48, 0x42, 0x3C, 0x36, 0x30, 0x2C };
static const unsigned char speed_vals_aurora[]       = { 0xB4, 0xB3, 0x96, 0x78, 0x6C, 0x66, 0x62 };
static const unsigned char speed_vals_ripple[]       = { 0xB3, 0x96, 0x78, 0x6C, 0x66, 0x62, 0x60 };
static const unsigned char speed_vals_rain[]         = { 0x46, 0x41, 0x3C, 0x38, 0x32, 0x28, 0x1E };
static const unsigned char speed_vals_snake[]        = { 0x41, 0x3B, 0x36, 0x31, 0x2D, 0x29, 0x25 };

static const ducky_speed_table speed_tables[] =
{
    { NULL,                   0 },   /* 0x00: Static       */
    { NULL,                   0 },   /* 0x01: Full Random  */
    { speed_vals_breathing,   7 },   /* 0x02: Breathing    */
    { speed_vals_color_cycle, 7 },   /* 0x03: Color Cycle  */
    { speed_vals_reactive,    6 },   /* 0x04: Reactive     */
    { speed_vals_color_wave,  7 },   /* 0x05: Color Wave   */
    { speed_vals_aurora,      7 },   /* 0x06: Aurora       */
    { speed_vals_ripple,      7 },   /* 0x07: Ripple       */
    { speed_vals_rain,        7 },   /* 0x08: Rain         */
    { speed_vals_snake,       7 },   /* 0x09: Snake        */
    { NULL,                   0 },   /* 0x0A: unused       */
    { NULL,                   0 },   /* 0x0B: unused       */
};

/*---------------------------------------------------------*\
| 0xB0 multi-layer upload: the layer numbers to send and    |
| the offset of each layer's 48-byte window in the          |
| 384-byte per-key buffer                                   |
\*---------------------------------------------------------*/
static const unsigned char layer_indices[]  = { 0, 2, 4, 6, 8, 10, 12, 13 };
static const unsigned int  buffer_offsets[] = { 0, 48, 96, 144, 192, 240, 288, 336 };

static unsigned char speed_to_timing(unsigned char effect_code, unsigned char openrgb_speed)
{
    if(effect_code >= sizeof(speed_tables) / sizeof(speed_tables[0]))
    {
        return(0x31);
    }

    const ducky_speed_table* table = &speed_tables[effect_code];

    if(table->count == 0 || table->values == NULL)
    {
        return(0x31);
    }

    int index = (int)openrgb_speed * (table->count - 1) / 255;

    if(index >= table->count)
    {
        index = table->count - 1;
    }

    return(table->values[index]);
}

DuckyOneSeriesController::DuckyOneSeriesController(hid_device* dev_handle, const char* path, const unsigned short pid, std::string dev_name)
{
    dev             = dev_handle;
    location        = path;
    name            = dev_name;
    usb_pid         = pid;
    paint_mode      = false;

    /*-----------------------------------------------------*\
    | Bring the device into a known state without switching |
    | the user's active profile: the profile select step of |
    | the init sequence is skipped on purpose.              |
    \*-----------------------------------------------------*/
    RunInitSequence();
}

DuckyOneSeriesController::~DuckyOneSeriesController()
{
    /*-----------------------------------------------------*\
    | Leave the session mode untouched on teardown:         |
    | clearing paint mode would re-render the active        |
    | profile's effect over a painted frame, and            |
    | clearing the config session reloads the profile       |
    | blob.                                                 |
    \*-----------------------------------------------------*/
    hid_close(dev);
}

/*---------------------------------------------------------*\
| Getters                                                   |
\*---------------------------------------------------------*/

std::string DuckyOneSeriesController::GetLocationString()
{
    return("HID: " + location);
}

std::string DuckyOneSeriesController::GetNameString()
{
    return(name);
}

unsigned short DuckyOneSeriesController::GetUSBPID()
{
    return(usb_pid);
}

std::string DuckyOneSeriesController::GetSerialString()
{
    wchar_t serial_string[128];
    int ret = hid_get_serial_number_string(dev, serial_string, 128);

    if(ret != 0)
    {
        return("");
    }

    return(StringUtils::wstring_to_string(serial_string));
}

std::string DuckyOneSeriesController::GetFirmwareVersion()
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];
    std::string   version;

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_DEVICE_QUERY;
    usb_buf[0x01]   = 0x20;

    if(!SendCommand(usb_buf))
    {
        return("");
    }

    /*-----------------------------------------------------*\
    | UTF-16LE version string starts at byte 8              |
    \*-----------------------------------------------------*/
    for(unsigned int idx = 8; (idx + 1) < DUCKY_ONE_SERIES_REPORT_SIZE; idx += 2)
    {
        if(usb_buf[idx] == 0x00 && usb_buf[idx + 1] == 0x00)
        {
            break;
        }

        version += (char)usb_buf[idx];
    }

    return(version);
}

/*---------------------------------------------------------*\
| Low-level I/O                                             |
|                                                           |
| Every report is exactly 64 bytes with the command byte    |
| at offset 0 - the interface's HID report descriptor has   |
| no Report ID items. Per the hidapi spec, hid_write        |
| always takes report size + 1 bytes with the report ID     |
| (0x00 for unnumbered reports) in byte 0, on every         |
| platform; the OS/kernel strips that byte before the       |
| report reaches the device.                                |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SendReport(const unsigned char* buf)
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE + 1];

    usb_buf[0x00]   = 0x00;
    memcpy(&usb_buf[1], buf, DUCKY_ONE_SERIES_REPORT_SIZE);

    int bytes_written = hid_write(dev, usb_buf, DUCKY_ONE_SERIES_REPORT_SIZE + 1);

    if(bytes_written < 0)
    {
        LOG_DEBUG("[Ducky One Series] hid_write failed: %ls", hid_error(dev));
    }
}

bool DuckyOneSeriesController::ReadResponse(unsigned char* buf, int timeout_ms)
{
    int bytes_read = hid_read_timeout(dev, buf, DUCKY_ONE_SERIES_REPORT_SIZE, timeout_ms);

    if(bytes_read < DUCKY_ONE_SERIES_REPORT_SIZE)
    {
        return(false);
    }

    /*-----------------------------------------------------*\
    | 0xFF 0xAA at bytes 0-1 = command rejected             |
    \*-----------------------------------------------------*/
    if(buf[0x00] == 0xFF && buf[0x01] == 0xAA)
    {
        LOG_DEBUG("[Ducky One Series] command rejected (FF AA)");
        return(false);
    }

    return(true);
}

bool DuckyOneSeriesController::SendCommand(unsigned char* buf)
{
    SendReport(buf);

    if(!ReadResponse(buf, DUCKY_READ_TIMEOUT_MS))
    {
        return(false);
    }

    return(true);
}

void DuckyOneSeriesController::SleepMs(int ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

/*---------------------------------------------------------*\
| Session modes (report 0x41)                               |
|                                                           |
| Bit 0 (0x01): config session - gates 0x50/0x51-family     |
| Bit 1 (0x02): paint mode - gates 0xC0 and silences the    |
|               0x50/0x51 family while set                  |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::LeaveAllModes()
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_MODE_SELECT;
    usb_buf[0x01]   = DUCKY_MODE_LEAVE_ALL;

    SendCommand(usb_buf);

    paint_mode = false;
}

void DuckyOneSeriesController::EnterConfigSession()
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_MODE_SELECT;
    usb_buf[0x01]   = DUCKY_MODE_CONFIG_SESSION;

    SendCommand(usb_buf);
}

void DuckyOneSeriesController::EnsureConfigSession()
{
    /*-----------------------------------------------------*\
    | Paint mode must be left before any 0x50/0x51          |
    | command: while it is set the dispatcher               |
    | silently ignores the whole config family.             |
    \*-----------------------------------------------------*/
    if(paint_mode)
    {
        LeaveAllModes();
        SleepMs(DUCKY_MODE_SWITCH_DELAY_MS);
    }

    EnterConfigSession();
}

/*---------------------------------------------------------*\
| Animation stop and effects                                |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::StopAnimation()
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    /*-----------------------------------------------------*\
    | Steps 1-2 of the live protocol with the 0xFE          |
    | marker: stop any running animation.                   |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_MODE_SELECT;
    usb_buf[0x01]   = DUCKY_MODE_CONFIG_SESSION;

    SendCommand(usb_buf);

    /*-----------------------------------------------------*\
    | Selecting the config session takes the device         |
    | out of paint mode - keep the local flag in            |
    | sync or a later EnterPaintMode() would skip           |
    | re-entering and the 0xC0 paint ops would be           |
    | ignored by the device.                                |
    \*-----------------------------------------------------*/
    paint_mode = false;

    SleepMs(DUCKY_STEP_DELAY_MS);

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0x28;
    usb_buf[0x04]   = 0xFE;

    SendCommand(usb_buf);
}

void DuckyOneSeriesController::SetOff()
{
    StopAnimation();
}

/*---------------------------------------------------------*\
| SetEffect - live 5-step protocol                          |
|                                                           |
| 1: 0x41 0x01                    enter config session      |
| 2: 0x51 0x28 00 00 [code]       set effect type           |
| 3: 0x51 0x2B 02 00 [entry]      effect entry (layer 2)    |
| 4: 0x52 0x28 00 00               read color data header   |
| 5: 0x51 0x28 00 00 E1 [code@17]  activate                 |
|                                                           |
| Color Wave (0x05) and Rain (0x08) repeat steps 3-5 once   |
| more ~50 ms later - without the repeat the device does    |
| not render the full animation.                            |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SetEffect
    (
    unsigned char   effect_code,
    unsigned char   speed,
    unsigned char   flag,
    unsigned char   param,
    RGBColor        fg,
    RGBColor        bg
    )
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    EnsureConfigSession();
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Step 2: set effect type                               |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0x28;
    usb_buf[0x04]   = effect_code;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Step 3: effect entry (0x2B)                           |
    \*-----------------------------------------------------*/
    SendEffectEntry(effect_code, speed, flag, param, fg, bg);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Step 4: read color data header                        |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_WRITE;
    usb_buf[0x01]   = 0x28;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Step 5: activate (0xE1 marker, code at byte 17)       |
    \*-----------------------------------------------------*/
    SendActivate(0xE1, effect_code);

    /*-----------------------------------------------------*\
    | Double activation for Color Wave and Rain             |
    \*-----------------------------------------------------*/
    if(effect_code == DUCKY_EFFECT_COLOR_WAVE || effect_code == DUCKY_EFFECT_RAIN)
    {
        SleepMs(DUCKY_EFFECT_REPEAT_DELAY_MS);

        SendEffectEntry(effect_code, speed, flag, param, fg, bg);
        SleepMs(DUCKY_STEP_DELAY_MS);

        memset(usb_buf, 0x00, sizeof(usb_buf));

        usb_buf[0x00]   = DUCKY_RPT_COLOR_WRITE;
        usb_buf[0x01]   = 0x28;

        SendCommand(usb_buf);
        SleepMs(DUCKY_STEP_DELAY_MS);

        SendActivate(0xE1, effect_code);
    }
}

/*---------------------------------------------------------*\
| SetModeEffect - map an OpenRGB mode to the effect         |
| parameters of the 0x51/0x52 protocol, then apply it       |
|                                                           |
| Direction flag bits are effect-specific:                  |
|   Color Wave (0x05): 0x00=L->R, 0x04=R->L, 0x02=F->B,     |
|                       0x06=B->F; F->B and B->F use the    |
|                       alternate speed table. The hardware |
|                       renders F->B (0x02) as downward and |
|                       B->F (0x06) as upward, so OpenRGB   |
|                       Up -> 0x06 and Down -> 0x02.        |
|   Snake (0x09):      0x00=top->bottom, 0x02=bottom->top   |
|                       (vertical movement; the UI shows    |
|                       Up/Down, not Left/Right)            |
|                                                           |
| Bit 7 of the flag byte is the random/rainbow switch.      |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SetModeEffect(const mode& active_mode)
{
    unsigned char effect_code = (unsigned char)active_mode.value;
    unsigned char speed;
    unsigned char flag;
    unsigned char param;
    RGBColor      fg;
    RGBColor      bg;

    /*-----------------------------------------------------*\
    | Effect default parameters                             |
    \*-----------------------------------------------------*/
    if(effect_code < (sizeof(effect_defaults) / sizeof(effect_defaults[0])))
    {
        speed   = effect_defaults[effect_code].speed;
        flag    = effect_defaults[effect_code].flag;
        param   = effect_defaults[effect_code].param;
    }
    else
    {
        speed   = 0x31;
        flag    = 0x00;
        param   = 0xFF;
    }

    /*-----------------------------------------------------*\
    | Map direction to flag bits (effect-specific)          |
    \*-----------------------------------------------------*/
    if(active_mode.flags & (MODE_FLAG_HAS_DIRECTION_LR | MODE_FLAG_HAS_DIRECTION_UD))
    {
        if(effect_code == DUCKY_EFFECT_COLOR_WAVE)
        {
            /*---------------------------------------------*\
            | Clear both direction bits, then set the one   |
            | the mode asked for; 0x00 (left to right)      |
            | is the device default.                        |
            \*---------------------------------------------*/
            flag &= ~0x06;

            if(active_mode.direction == MODE_DIRECTION_LEFT)
            {
                flag |= 0x04;
            }
            else if(active_mode.direction == MODE_DIRECTION_UP)
            {
                flag |= 0x06;
            }
            else if(active_mode.direction == MODE_DIRECTION_DOWN)
            {
                flag |= 0x02;
            }
        }
        else if(effect_code == DUCKY_EFFECT_SNAKE)
        {
            /*---------------------------------------------*\
            | Snake moves vertically: 0x02 is bottom to top |
            | 0x00 (top to bottom) is the default.          |
            \*---------------------------------------------*/
            flag &= ~0x02;

            if(active_mode.direction == MODE_DIRECTION_UP)
            {
                flag |= 0x02;
            }
        }
    }

    /*-----------------------------------------------------*\
    | Convert OpenRGB 0-255 speed to a device timing value  |
    |                                                       |
    | Color Wave vertical directions (F->B 0x02 / B->F      |
    | 0x06, i.e. flag bit 0x02 set) use the alternate       |
    | speed table; horizontal directions use the main one.  |
    \*-----------------------------------------------------*/
    if(active_mode.flags & MODE_FLAG_HAS_SPEED)
    {
        if(effect_code == DUCKY_EFFECT_COLOR_WAVE && (flag & 0x02) != 0x00)
        {
            int index = (int)active_mode.speed * 6 / 255;

            if(index > 6)
            {
                index = 6;
            }

            speed = DUCKY_COLOR_WAVE_ALT_SPEED[index];
        }
        else
        {
            speed = speed_to_timing(effect_code, (unsigned char)active_mode.speed);
        }
    }

    /*-----------------------------------------------------*\
    | Map random color flag to bit 7 of the flag byte       |
    \*-----------------------------------------------------*/
    if(active_mode.flags & MODE_FLAG_HAS_RANDOM_COLOR)
    {
        if(active_mode.color_mode == MODE_COLORS_RANDOM)
        {
            flag |= 0x80;
        }
        else
        {
            flag &= ~0x80;
        }
    }

    /*-----------------------------------------------------*\
    | Build color parameters                                |
    |                                                       |
    | Color Cycle (0x03): fg carries the 5-level brightness |
    | encoding (R=0xFF, G=level, B=0x00) from the mode's    |
    | brightness value.                                     |
    | Other effects: foreground from colors[0], background  |
    | from colors[1] (default black).                       |
    \*-----------------------------------------------------*/
    if(effect_code == DUCKY_EFFECT_COLOR_CYCLE)
    {
        unsigned char level = active_mode.brightness;

        if(level > 4)
        {
            level = 4;
        }

        fg = ToRGBColor(0xFF, DUCKY_COLOR_CYCLE_BRIGHTNESS[level], 0x00);
        bg = ToRGBColor(0x00, 0x00, 0x00);
    }
    else
    {
        if(active_mode.colors.size() > 0)
        {
            fg = active_mode.colors[0];
        }
        else
        {
            fg = ToRGBColor(0xFF, 0xFF, 0xFF);
        }

        if(active_mode.colors.size() > 1)
        {
            bg = active_mode.colors[1];
        }
        else
        {
            bg = ToRGBColor(0x00, 0x00, 0x00);
        }
    }

    SetEffect(effect_code, speed, flag, param, fg, bg);
}

/*---------------------------------------------------------*\
| 0x2B effect entry                                         |
|                                                           |
| Byte 2-3:   0x02 0x00 (layer 2 - the layer the 0xE1       |
|             activation points the renderer at)            |
| Byte 4:     effect code                                   |
| Byte 5:     speed (timing value)                          |
| Byte 6:     flag (bit 7 random, bits 0-5 direction)       |
| Byte 7:     per-effect PARAM (Wave color count, Rain      |
|             spawn modulus - smaller = denser)             |
| Bytes 8-9:  constants 0xFF 0xFF                           |
| Bytes 10-12: foreground RGB                               |
| Bytes 13-15: background RGB                               |
| Bytes 16+:  0xFF padding (zeroed in the device echo)      |
|                                                           |
| Color Cycle (0x03) special case: bytes 8-10 encode the    |
| 5-level brightness (R=0xFF, B=0x00 fixed, G = level) and  |
| bytes 10-15 are zeroed. The fg parameter carries the      |
| brightness triple.                                        |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SendEffectEntry
    (
    unsigned char   effect_code,
    unsigned char   speed,
    unsigned char   flag,
    unsigned char   param,
    RGBColor        fg,
    RGBColor        bg
    )
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0x2B;
    usb_buf[0x02]   = 0x02;
    usb_buf[0x03]   = 0x00;
    usb_buf[0x04]   = effect_code;
    usb_buf[0x05]   = speed;
    usb_buf[0x06]   = flag;
    usb_buf[0x07]   = param;

    /*-----------------------------------------------------*\
    | 0xFF padding from byte 8 to the end of the report     |
    \*-----------------------------------------------------*/
    memset(&usb_buf[0x08], 0xFF, DUCKY_ONE_SERIES_REPORT_SIZE - 0x08);

    if(effect_code == DUCKY_EFFECT_COLOR_CYCLE)
    {
        /*-------------------------------------------------*\
        | Brightness encoding in the bytes 8-10 triple;     |
        | the whole color area 10-15 is zeroed              |
        \*-------------------------------------------------*/
        usb_buf[0x08]   = RGBGetRValue(fg);
        usb_buf[0x09]   = RGBGetGValue(fg);
        usb_buf[0x0A]   = 0x00;
        usb_buf[0x0B]   = 0x00;
        usb_buf[0x0C]   = 0x00;
        usb_buf[0x0D]   = 0x00;
        usb_buf[0x0E]   = 0x00;
        usb_buf[0x0F]   = 0x00;
    }
    else
    {
        /*-------------------------------------------------*\
        | Constants at bytes 8-9, FG at 10-12, BG at 13-15  |
        \*-------------------------------------------------*/
        usb_buf[0x08]   = 0xFF;
        usb_buf[0x09]   = 0xFF;
        usb_buf[0x0A]   = RGBGetRValue(fg);
        usb_buf[0x0B]   = RGBGetGValue(fg);
        usb_buf[0x0C]   = RGBGetBValue(fg);
        usb_buf[0x0D]   = RGBGetRValue(bg);
        usb_buf[0x0E]   = RGBGetGValue(bg);
        usb_buf[0x0F]   = RGBGetBValue(bg);
    }

    SendCommand(usb_buf);
}

/*---------------------------------------------------------*\
| 0x51 0x28 activate packet: marker at byte 4, code at 17   |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SendActivate(unsigned char marker, unsigned char effect_code)
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0x28;
    usb_buf[0x04]   = marker;
    usb_buf[0x11]   = effect_code;

    SendCommand(usb_buf);
}

/*---------------------------------------------------------*\
| Live paint (0xC0) - Direct mode                           |
|                                                           |
| Paint mode blanks the LED frame on entry and gates the    |
| 0xC0 family; the auto-refresh commit makes every paint    |
| op update the matrix immediately. The frame survives      |
| leaving paint mode.                                       |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::EnterPaintMode()
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    if(paint_mode)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | 0xC0 paint ops require no animation running           |
    \*-----------------------------------------------------*/
    StopAnimation();
    SleepMs(DUCKY_MODE_SWITCH_DELAY_MS);

    /*-----------------------------------------------------*\
    | Enter paint mode (blanks the frame)                   |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_MODE_SELECT;
    usb_buf[0x01]   = DUCKY_MODE_PAINT;

    SendCommand(usb_buf);
    SleepMs(DUCKY_MODE_SWITCH_DELAY_MS);

    paint_mode = true;

    /*-----------------------------------------------------*\
    | Commit with auto-refresh enabled                      |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_LIVE_PAINT;
    usb_buf[0x01]   = 0xF0;
    usb_buf[0x04]   = 0x01;

    SendCommand(usb_buf);
}

void DuckyOneSeriesController::PaintFill(RGBColor color)
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_LIVE_PAINT;
    usb_buf[0x01]   = 0x00;
    usb_buf[0x04]   = RGBGetRValue(color);
    usb_buf[0x05]   = RGBGetGValue(color);
    usb_buf[0x06]   = RGBGetBValue(color);

    SendCommand(usb_buf);
}

void DuckyOneSeriesController::PaintKeys(const std::vector<std::pair<unsigned char, RGBColor>>& colors)
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    for(unsigned int offset = 0; offset < colors.size(); offset += DUCKY_PAINT_MAX_KEYS_PER_REPORT)
    {
        unsigned int count = colors.size() - offset;

        if(count > DUCKY_PAINT_MAX_KEYS_PER_REPORT)
        {
            count = DUCKY_PAINT_MAX_KEYS_PER_REPORT;
        }

        memset(usb_buf, 0x00, sizeof(usb_buf));

        usb_buf[0x00]   = DUCKY_RPT_LIVE_PAINT;
        usb_buf[0x01]   = 0x01;
        usb_buf[0x02]   = count;

        for(unsigned int idx = 0; idx < count; idx++)
        {
            const std::pair<unsigned char, RGBColor>& entry = colors[offset + idx];

            usb_buf[0x04 + (idx * 4)] = entry.first;
            usb_buf[0x05 + (idx * 4)] = RGBGetRValue(entry.second);
            usb_buf[0x06 + (idx * 4)] = RGBGetGValue(entry.second);
            usb_buf[0x07 + (idx * 4)] = RGBGetBValue(entry.second);
        }

        SendCommand(usb_buf);
        SleepMs(DUCKY_CHUNK_DELAY_MS);
    }
}

/*---------------------------------------------------------*\
| PaintColors - push per-LED colors through the 0xC0 live   |
| paint path. Fill-all fast path when every LED has the     |
| same color, otherwise per-key chunks. Unwired FWIndex     |
| slots (fwindex_wired[i] == false) are skipped.            |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::PaintColors(const std::vector<RGBColor>& colors, const bool* fwindex_wired)
{
    if(colors.empty())
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Fast path: all LEDs the same color = one fill packet  |
    \*-----------------------------------------------------*/
    bool same_color = true;

    for(std::size_t color_idx = 1; color_idx < colors.size(); color_idx++)
    {
        if(colors[color_idx] != colors[0])
        {
            same_color = false;
            break;
        }
    }

    if(same_color)
    {
        PaintFill(colors[0]);
        return;
    }

    /*-----------------------------------------------------*\
    | Per-key list (wired LEDs only); PaintKeys chunks it   |
    | into 15-entry reports                                 |
    \*-----------------------------------------------------*/
    std::vector<std::pair<unsigned char, RGBColor>> entries;

    for(std::size_t color_idx = 0; color_idx < colors.size() && color_idx < DUCKY_ONE_SERIES_LED_COUNT; color_idx++)
    {
        if(fwindex_wired != NULL && !fwindex_wired[color_idx])
        {
            continue;
        }

        entries.push_back(std::make_pair((unsigned char)color_idx, colors[color_idx]));
    }

    PaintKeys(entries);
}

/*---------------------------------------------------------*\
| SetStatic - solid color via the live paint path           |
|                                                           |
| Stop any animation and paint the whole frame with the     |
| mode color. The device is deliberately LEFT IN PAINT      |
| MODE: the frame only renders while paint mode is active,  |
| and clearing the mode bits would re-render the active     |
| profile's effect over the painted frame.                  |
| EnsureConfigSession() leaves paint mode before any        |
| 0x50/0x51-family command.                                 |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SetStatic(RGBColor color)
{
    EnterPaintMode();

    PaintFill(color);
}

/*---------------------------------------------------------*\
| Persistent per-key mode (0xB0) - multi-layer upload       |
|                                                           |
| The 384-byte buffer holds each key's RGB at FWIndex * 3   |
| and is sent as 8 layers of 48 bytes (layers 0, 2, 4, 6,   |
| 8, 10, 12, 13 - layer 13 carries a rearranged slice).     |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SendCommit(unsigned char slot)
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0x30;
    usb_buf[0x04]   = slot;

    SendCommand(usb_buf);
}

void DuckyOneSeriesController::SendMultiLayer(unsigned char layer, const unsigned char* data48)
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0xA8;
    usb_buf[0x02]   = layer;

    memcpy(&usb_buf[0x04], data48, 48);

    SendCommand(usb_buf);
}

void DuckyOneSeriesController::SendPerKeyColors(const unsigned char* color_buf_384)
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];
    unsigned char layer_data[48];

    EnsureConfigSession();
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Commit previous state                                 |
    \*-----------------------------------------------------*/
    SendCommit(0x00);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 8 multi-layer packets from the 384-byte buffer        |
    |                                                       |
    | Layer 13 carries a rearranged slice: bytes 0-23       |
    | are the second half of layer 12's range, bytes        |
    | 24-47 are the first half of layer 13's own range      |
    \*-----------------------------------------------------*/
    for(unsigned int idx = 0; idx < (sizeof(layer_indices) / sizeof(layer_indices[0])); idx++)
    {
        if(layer_indices[idx] == 13)
        {
            memset(layer_data, 0x00, sizeof(layer_data));

            memcpy(&layer_data[0x00],  &color_buf_384[312], 24);
            memcpy(&layer_data[24],    &color_buf_384[336], 24);
        }
        else
        {
            memcpy(layer_data, &color_buf_384[buffer_offsets[idx]], 48);
        }

        SendMultiLayer(layer_indices[idx], layer_data);
        SleepMs(DUCKY_CHUNK_DELAY_MS);
    }

    /*-----------------------------------------------------*\
    | Commit multi-layer data (slot select byte 2)          |
    \*-----------------------------------------------------*/
    SendCommit(0x01);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Config header with effect type 0xB0                   |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0x29;
    usb_buf[0x02]   = 0x01;
    usb_buf[0x03]   = 0x00;

    for(unsigned int idx = 4; idx < 22; idx++)
    {
        usb_buf[idx] = 0xFF;
    }

    usb_buf[0x04]   = DUCKY_EFFECT_CUSTOM_PER_KEY;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 0x2B effect entry with effect type 0xB0               |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_DATA;
    usb_buf[0x01]   = 0x2B;
    usb_buf[0x02]   = 0x02;
    usb_buf[0x03]   = 0x00;

    for(unsigned int idx = 4; idx < 22; idx++)
    {
        usb_buf[idx] = 0xFF;
    }

    usb_buf[0x04]   = DUCKY_EFFECT_CUSTOM_PER_KEY;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Read color data header                                |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_WRITE;
    usb_buf[0x01]   = 0x28;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Activate the 0xB0 custom per-key mode                 |
    \*-----------------------------------------------------*/
    SendActivate(0xE1, DUCKY_EFFECT_CUSTOM_PER_KEY);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | Effect status query - also drains pending             |
    | group-0 events                                        |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_EFFECT_QUERY;
    usb_buf[0x01]   = 0x63;

    SendCommand(usb_buf);
}

/*---------------------------------------------------------*\
| SendPerKeyColors - vector convenience overload. Packs the |
| colors into the 384-byte FWIndex buffer (unwired slots    |
| stay black) and forwards to the raw-buffer upload.        |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SendPerKeyColors(const std::vector<RGBColor>& colors, const bool* fwindex_wired)
{
    unsigned char color_buf_384[DUCKY_ONE_SERIES_COLOR_BUF_SIZE];

    memset(color_buf_384, 0x00, sizeof(color_buf_384));

    for(std::size_t color_idx = 0; color_idx < colors.size() && color_idx < DUCKY_ONE_SERIES_LED_COUNT; color_idx++)
    {
        /*-------------------------------------------------*\
        | Unwired FWIndex slots stay black                  |
        \*-------------------------------------------------*/
        if(fwindex_wired != NULL && !fwindex_wired[color_idx])
        {
            continue;
        }

        color_buf_384[(color_idx * 3) + 0] = RGBGetRValue(colors[color_idx]);
        color_buf_384[(color_idx * 3) + 1] = RGBGetGValue(colors[color_idx]);
        color_buf_384[(color_idx * 3) + 2] = RGBGetBValue(colors[color_idx]);
    }

    SendPerKeyColors(color_buf_384);
}

/*---------------------------------------------------------*\
| SendPerKeyFill - uniform color on every wired slot, sent  |
| through the same 0xB0 persistent path. Used when saving a |
| Static mode.                                              |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SendPerKeyFill(RGBColor color, const bool* fwindex_wired)
{
    unsigned char color_buf_384[DUCKY_ONE_SERIES_COLOR_BUF_SIZE];

    memset(color_buf_384, 0x00, sizeof(color_buf_384));

    for(unsigned int led_idx = 0; led_idx < DUCKY_ONE_SERIES_LED_COUNT; led_idx++)
    {
        /*-------------------------------------------------*\
        | Unwired FWIndex slots stay black                  |
        \*-------------------------------------------------*/
        if(fwindex_wired != NULL && !fwindex_wired[led_idx])
        {
            continue;
        }

        color_buf_384[(led_idx * 3) + 0] = RGBGetRValue(color);
        color_buf_384[(led_idx * 3) + 1] = RGBGetGValue(color);
        color_buf_384[(led_idx * 3) + 2] = RGBGetBValue(color);
    }

    SendPerKeyColors(color_buf_384);
}

/*---------------------------------------------------------*\
| Profiles (report 0x50 family)                             |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::SaveActiveProfile()
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    EnsureConfigSession();
    SleepMs(DUCKY_STEP_DELAY_MS);

    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_PROFILE_FAMILY;
    usb_buf[0x01]   = 0x55;

    SendCommand(usb_buf);
}

/*---------------------------------------------------------*\
| Init sequence                                             |
|                                                           |
| Advisory state-sync setup, run once at construction.      |
| Subscribes to group-0 device events (profile switched,    |
| effect changed, auto-persisted) and primes the config     |
| context. The profile select step is skipped on purpose:   |
| it would switch the user's active profile at startup.     |
\*---------------------------------------------------------*/

void DuckyOneSeriesController::RunInitSequence()
{
    unsigned char usb_buf[DUCKY_ONE_SERIES_REPORT_SIZE];

    /*-----------------------------------------------------*\
    | 1. Subscribe to group-0 events (bits 0, 3, 4)         |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_EVENT_SUB;
    usb_buf[0x01]   = 0x00;
    usb_buf[0x04]   = 0x01;
    usb_buf[0x05]   = 0x00;
    usb_buf[0x06]   = 0x00;
    usb_buf[0x07]   = 0x01;
    usb_buf[0x08]   = 0x01;
    usb_buf[0x09]   = 0x00;
    usb_buf[0x0A]   = 0x00;
    usb_buf[0x0B]   = 0x00;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 2. Effect status query (ACKs pending group-0 events)  |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_EFFECT_QUERY;
    usb_buf[0x01]   = 0x63;

    SendCommand(usb_buf);

    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 3. Enter config session                               |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_MODE_SELECT;
    usb_buf[0x01]   = DUCKY_MODE_CONFIG_SESSION;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 4. Color write init                                   |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_WRITE;
    usb_buf[0x01]   = 0x00;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 5. Color write init2                                  |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_WRITE;
    usb_buf[0x01]   = 0x01;
    usb_buf[0x02]   = 0x01;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 6. Config header read                                 |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_WRITE;
    usb_buf[0x01]   = 0x29;
    usb_buf[0x02]   = 0x01;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);

    /*-----------------------------------------------------*\
    | 7. Color data header read                             |
    \*-----------------------------------------------------*/
    memset(usb_buf, 0x00, sizeof(usb_buf));

    usb_buf[0x00]   = DUCKY_RPT_COLOR_WRITE;
    usb_buf[0x01]   = 0x28;

    SendCommand(usb_buf);
    SleepMs(DUCKY_STEP_DELAY_MS);
}
