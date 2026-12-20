/*---------------------------------------------------------*\
| RGBController_MarsbackM1.cpp                              |
|                                                           |
|   RGBController for Marsback M1 keyboard                  |
|                                                           |
|   Kasper24                                    08 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBControllerKeyNames.h"
#include "RGBController_MarsbackM1.h"

#define NA                                          0xFFFFFFFF

#define MARSBACK_M1_MATRIX_WIDTH                    16
#define MARSBACK_M1_MATRIX_HEIGHT                   6
#define MARSBACK_M1_ADDRESS_WIDTH                   15
#define MARSBACK_M1_KEY_COUNT                       86

#define MARSBACK_M1_ZONE_BACKLIGHT                  0
#define MARSBACK_M1_ZONE_UNDERGLOW                  1

/*---------------------------------------------------------*\
| Mode values that are not sent to the device               |
\*---------------------------------------------------------*/
#define MARSBACK_M1_MODE_DIRECT                     0
#define MARSBACK_M1_MODE_UNDERGLOW_OFF              10

/**------------------------------------------------------------------*\
    @name Marsback M1
    @category Keyboard
    @type USB
    @save :white_check_mark:
    @direct :white_check_mark:
    @effects :white_check_mark:
    @detectors DetectMarsbackM1Controllers
    @comment Per-key Direct mode with separate Backlight and Underglow modes
\*-------------------------------------------------------------------*/

/*---------------------------------------------------------*\
| Visual layout: values index into key_names.  The two      |
| extra LEDs on either side of Space are 84 and 85.         |
\*---------------------------------------------------------*/
static constexpr unsigned int matrix_map[MARSBACK_M1_MATRIX_HEIGHT][MARSBACK_M1_MATRIX_WIDTH] =
{
    {   0,   6,   9,  15,  20,  25,  30,  36,  41,  46,  51,  57,  63,  69,  73,  78 },
    {   1,   7,  10,  16,  21,  26,  31,  37,  42,  47,  52,  58,  64,  70,  NA,  79 },
    {   2,  NA,  11,  17,  22,  27,  32,  38,  43,  48,  53,  59,  65,  71,  74,  80 },
    {   3,  NA,  12,  18,  23,  28,  33,  39,  44,  49,  54,  60,  66,  NA,  75,  81 },
    {   4,  NA,  13,  19,  24,  29,  34,  40,  45,  50,  55,  61,  67,  NA,  76,  82 },
    {   5,   8,  14,  NA,  84,  NA,  35,  NA,  85,  NA,  56,  62,  68,  72,  77,  83 }
};

/*---------------------------------------------------------*\
| Hardware addresses: the row and column of each key in     |
| this table are the row and column sent in the key color   |
| packet.  Values index into key_names.                     |
\*---------------------------------------------------------*/
static constexpr unsigned int address_map[MARSBACK_M1_MATRIX_HEIGHT][MARSBACK_M1_ADDRESS_WIDTH] =
{
    {   0,   6,   9,  15,  20,  25,  30,  36,  41,  46,  51,  57,  63,  69,  78 },
    {   1,   7,  10,  16,  21,  26,  31,  37,  42,  47,  52,  58,  64,  70,  79 },
    {   2,  11,  17,  22,  27,  32,  38,  43,  48,  53,  59,  65,  71,  74,  80 },
    {   3,  12,  18,  23,  28,  33,  39,  44,  49,  54,  60,  66,  73,  75,  81 },
    {   4,  13,  19,  24,  29,  34,  40,  45,  50,  55,  61,  NA,  67,  76,  82 },
    {   5,   8,  14,  NA,  84,  35,  85,  NA,  NA,  56,  62,  68,  72,  77,  83 }
};

static const char* key_names[MARSBACK_M1_KEY_COUNT] =
{
    KEY_EN_ESCAPE,              KEY_EN_BACK_TICK,           KEY_EN_TAB,                 KEY_EN_CAPS_LOCK,
    KEY_EN_LEFT_SHIFT,          KEY_EN_LEFT_CONTROL,        KEY_EN_F1,                  KEY_EN_1,
    KEY_EN_LEFT_WINDOWS,        KEY_EN_F2,                  KEY_EN_2,                   KEY_EN_Q,
    KEY_EN_A,                   KEY_EN_Z,                   KEY_EN_LEFT_ALT,            KEY_EN_F3,
    KEY_EN_3,                   KEY_EN_W,                   KEY_EN_S,                   KEY_EN_X,
    KEY_EN_F4,                  KEY_EN_4,                   KEY_EN_E,                   KEY_EN_D,
    KEY_EN_C,                   KEY_EN_F5,                  KEY_EN_5,                   KEY_EN_R,
    KEY_EN_F,                   KEY_EN_V,                   KEY_EN_F6,                  KEY_EN_6,
    KEY_EN_T,                   KEY_EN_G,                   KEY_EN_B,                   KEY_EN_SPACE,
    KEY_EN_F7,                  KEY_EN_7,                   KEY_EN_Y,                   KEY_EN_H,
    KEY_EN_N,                   KEY_EN_F8,                  KEY_EN_8,                   KEY_EN_U,
    KEY_EN_J,                   KEY_EN_M,                   KEY_EN_F9,                  KEY_EN_9,
    KEY_EN_I,                   KEY_EN_K,                   KEY_EN_COMMA,               KEY_EN_F10,
    KEY_EN_0,                   KEY_EN_O,                   KEY_EN_L,                   KEY_EN_PERIOD,
    KEY_EN_RIGHT_ALT,           KEY_EN_F11,                 KEY_EN_MINUS,               KEY_EN_P,
    KEY_EN_SEMICOLON,           KEY_EN_FORWARD_SLASH,       KEY_EN_RIGHT_FUNCTION,      KEY_EN_F12,
    KEY_EN_EQUALS,              KEY_EN_LEFT_BRACKET,        KEY_EN_QUOTE,               KEY_EN_RIGHT_SHIFT,
    KEY_EN_RIGHT_CONTROL,       KEY_EN_PRINT_SCREEN,        KEY_EN_BACKSPACE,           KEY_EN_RIGHT_BRACKET,
    KEY_EN_LEFT_ARROW,          KEY_EN_PAUSE_BREAK,         KEY_EN_ANSI_BACK_SLASH,     KEY_EN_ANSI_ENTER,
    KEY_EN_UP_ARROW,            KEY_EN_DOWN_ARROW,          KEY_EN_DELETE,              KEY_EN_HOME,
    KEY_EN_PAGE_UP,             KEY_EN_PAGE_DOWN,           KEY_EN_END,                 KEY_EN_RIGHT_ARROW,
    "Space Left LED",           "Space Right LED"
};

/*---------------------------------------------------------*\
| Check at compile time that a map contains every key       |
| exactly once                                              |
\*---------------------------------------------------------*/
template<unsigned int WIDTH>
static constexpr bool IsValidKeyMap(const unsigned int (&map)[MARSBACK_M1_MATRIX_HEIGHT][WIDTH])
{
    bool seen[MARSBACK_M1_KEY_COUNT] = {};

    for(unsigned int row = 0; row < MARSBACK_M1_MATRIX_HEIGHT; row++)
    {
        for(unsigned int col = 0; col < WIDTH; col++)
        {
            unsigned int key = map[row][col];

            if(key == NA)
            {
                continue;
            }

            if(key >= MARSBACK_M1_KEY_COUNT || seen[key])
            {
                return(false);
            }

            seen[key] = true;
        }
    }

    for(unsigned int key = 0; key < MARSBACK_M1_KEY_COUNT; key++)
    {
        if(!seen[key])
        {
            return(false);
        }
    }

    return(true);
}

static_assert(IsValidKeyMap(matrix_map),  "Marsback M1 matrix_map must contain every key exactly once");
static_assert(IsValidKeyMap(address_map), "Marsback M1 address_map must contain every key exactly once");

/*---------------------------------------------------------*\
| Return the hardware address of a key, packed as           |
| (row << 8) | column                                       |
\*---------------------------------------------------------*/
static unsigned int GetKeyAddress(unsigned int key)
{
    for(unsigned int row = 0; row < MARSBACK_M1_MATRIX_HEIGHT; row++)
    {
        for(unsigned int col = 0; col < MARSBACK_M1_ADDRESS_WIDTH; col++)
        {
            if(address_map[row][col] == key)
            {
                return((row << 8) | col);
            }
        }
    }

    return(0);
}

static unsigned int GetSelectedBrightness(const mode* selected_mode)
{
    if(selected_mode != NULL && (selected_mode->flags & MODE_FLAG_HAS_BRIGHTNESS))
    {
        return(selected_mode->brightness);
    }

    return(MARSBACK_M1_BRIGHTNESS_MAX);
}

RGBController_MarsbackM1::RGBController_MarsbackM1(MarsbackM1Controller* controller_ptr)
{
    controller              = controller_ptr;

    name                    = controller->GetNameString();
    vendor                  = "Marsback";
    type                    = DEVICE_TYPE_KEYBOARD;
    description             = "Marsback M1 Keyboard Device";
    location                = controller->GetDeviceLocation();
    serial                  = controller->GetSerialString();

    SetupZones();
    SetupModes();
}

RGBController_MarsbackM1::~RGBController_MarsbackM1()
{
    Shutdown();

    delete controller;
}

void RGBController_MarsbackM1::SetupZones()
{
    /*-----------------------------------------------------*\
    | Keyboard (backlight) zone                             |
    \*-----------------------------------------------------*/
    zone keyboard_zone;

    keyboard_zone.name              = ZONE_EN_KEYBOARD;
    keyboard_zone.type              = ZONE_TYPE_MATRIX;
    keyboard_zone.matrix_map.width  = MARSBACK_M1_MATRIX_WIDTH;
    keyboard_zone.matrix_map.height = MARSBACK_M1_MATRIX_HEIGHT;
    keyboard_zone.matrix_map.map.assign(MARSBACK_M1_MATRIX_WIDTH * MARSBACK_M1_MATRIX_HEIGHT, NA);

    for(unsigned int row = 0; row < MARSBACK_M1_MATRIX_HEIGHT; row++)
    {
        for(unsigned int col = 0; col < MARSBACK_M1_MATRIX_WIDTH; col++)
        {
            unsigned int key = matrix_map[row][col];

            if(key == NA)
            {
                continue;
            }

            led new_led;

            new_led.name    = key_names[key];
            new_led.value   = GetKeyAddress(key);

            keyboard_zone.matrix_map.map[row * MARSBACK_M1_MATRIX_WIDTH + col] = (unsigned int)leds.size();
            leds.push_back(new_led);
        }
    }

    keyboard_zone.leds_count        = (unsigned int)leds.size();
    keyboard_zone.leds_min          = keyboard_zone.leds_count;
    keyboard_zone.leds_max          = keyboard_zone.leds_count;

    zones.push_back(keyboard_zone);

    /*-----------------------------------------------------*\
    | Underglow zone                                        |
    \*-----------------------------------------------------*/
    zone underglow_zone;

    underglow_zone.name             = "Underglow";
    underglow_zone.type             = ZONE_TYPE_SINGLE;
    underglow_zone.leds_count       = 1;
    underglow_zone.leds_min         = 1;
    underglow_zone.leds_max         = 1;

    zones.push_back(underglow_zone);

    led underglow_led;

    underglow_led.name              = "Underglow";

    leds.push_back(underglow_led);

    SetupColors();

    ForgetSentColors();
}

void RGBController_MarsbackM1::SetupModes()
{
    /*-----------------------------------------------------*\
    | Device modes                                          |
    \*-----------------------------------------------------*/
    mode Direct;

    Direct.name                         = "Direct";
    Direct.value                        = MARSBACK_M1_MODE_DIRECT;
    Direct.flags                        = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    Direct.color_mode                   = MODE_COLORS_PER_LED;
    Direct.brightness_min               = MARSBACK_M1_BRIGHTNESS_MIN;
    Direct.brightness_max               = MARSBACK_M1_BRIGHTNESS_MAX;
    Direct.brightness                   = MARSBACK_M1_BRIGHTNESS_MAX;

    modes.push_back(Direct);

    /*-----------------------------------------------------*\
    | Keyboard (backlight) zone modes                       |
    \*-----------------------------------------------------*/
    mode BacklightDirect;

    BacklightDirect.name                = "Direct";
    BacklightDirect.value               = MARSBACK_M1_MODE_DIRECT;
    BacklightDirect.flags               = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightDirect.color_mode          = MODE_COLORS_PER_LED;
    BacklightDirect.brightness_min      = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightDirect.brightness_max      = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightDirect.brightness          = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightDirect);

    mode BacklightStatic;

    BacklightStatic.name                = "Static";
    BacklightStatic.value               = MARSBACK_M1_BACKLIGHT_MODE_NORMAL;
    BacklightStatic.flags               = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightStatic.color_mode          = MODE_COLORS_MODE_SPECIFIC;
    BacklightStatic.brightness_min      = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightStatic.brightness_max      = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightStatic.brightness          = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightStatic.colors_min          = 1;
    BacklightStatic.colors_max          = 1;
    BacklightStatic.colors.resize(1);
    BacklightStatic.colors[0]           = ToRGBColor(255, 0, 0);

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightStatic);

    mode BacklightBreathing;

    BacklightBreathing.name             = "Breathing";
    BacklightBreathing.value            = MARSBACK_M1_BACKLIGHT_MODE_BREATHING;
    BacklightBreathing.flags            = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_MODE_SPECIFIC_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightBreathing.color_mode       = MODE_COLORS_MODE_SPECIFIC;
    BacklightBreathing.speed_min        = MARSBACK_M1_BACKLIGHT_SPEED_BREATHING_SLOWEST;
    BacklightBreathing.speed_max        = MARSBACK_M1_BACKLIGHT_SPEED_BREATHING_FASTEST;
    BacklightBreathing.speed            = (MARSBACK_M1_BACKLIGHT_SPEED_BREATHING_SLOWEST + MARSBACK_M1_BACKLIGHT_SPEED_BREATHING_FASTEST) / 2;
    BacklightBreathing.brightness_min   = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightBreathing.brightness_max   = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightBreathing.brightness       = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightBreathing.colors_min       = 1;
    BacklightBreathing.colors_max       = 1;
    BacklightBreathing.colors.resize(1);
    BacklightBreathing.colors[0]        = ToRGBColor(255, 0, 0);

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightBreathing);

    mode BacklightGradient;

    BacklightGradient.name              = "Gradient";
    BacklightGradient.value             = MARSBACK_M1_BACKLIGHT_MODE_GRADIENT;
    BacklightGradient.flags             = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightGradient.color_mode        = MODE_COLORS_NONE;
    BacklightGradient.speed_min         = MARSBACK_M1_BACKLIGHT_SPEED_GRADIENT_SLOWEST;
    BacklightGradient.speed_max         = MARSBACK_M1_BACKLIGHT_SPEED_GRADIENT_FASTEST;
    BacklightGradient.speed             = (MARSBACK_M1_BACKLIGHT_SPEED_GRADIENT_SLOWEST + MARSBACK_M1_BACKLIGHT_SPEED_GRADIENT_FASTEST) / 2;
    BacklightGradient.brightness_min    = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightGradient.brightness_max    = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightGradient.brightness        = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightGradient);

    mode BacklightStream;

    BacklightStream.name                = "Stream";
    BacklightStream.value               = MARSBACK_M1_BACKLIGHT_MODE_STREAM;
    BacklightStream.flags               = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightStream.color_mode          = MODE_COLORS_NONE;
    BacklightStream.speed_min           = MARSBACK_M1_BACKLIGHT_SPEED_STREAM_SLOWEST;
    BacklightStream.speed_max           = MARSBACK_M1_BACKLIGHT_SPEED_STREAM_FASTEST;
    BacklightStream.speed               = (MARSBACK_M1_BACKLIGHT_SPEED_STREAM_SLOWEST + MARSBACK_M1_BACKLIGHT_SPEED_STREAM_FASTEST) / 2;
    BacklightStream.brightness_min      = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightStream.brightness_max      = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightStream.brightness          = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightStream);

    mode BacklightStar;

    BacklightStar.name                  = "Star";
    BacklightStar.value                 = MARSBACK_M1_BACKLIGHT_MODE_STAR;
    BacklightStar.flags                 = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightStar.color_mode            = MODE_COLORS_NONE;
    BacklightStar.speed_min             = MARSBACK_M1_BACKLIGHT_SPEED_STAR_SLOWEST;
    BacklightStar.speed_max             = MARSBACK_M1_BACKLIGHT_SPEED_STAR_FASTEST;
    BacklightStar.speed                 = (MARSBACK_M1_BACKLIGHT_SPEED_STAR_SLOWEST + MARSBACK_M1_BACKLIGHT_SPEED_STAR_FASTEST) / 2;
    BacklightStar.brightness_min        = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightStar.brightness_max        = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightStar.brightness            = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightStar);

    mode BacklightRoll;

    BacklightRoll.name                  = "Roll";
    BacklightRoll.value                 = MARSBACK_M1_BACKLIGHT_MODE_ROLL;
    BacklightRoll.flags                 = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightRoll.color_mode            = MODE_COLORS_NONE;
    BacklightRoll.speed_min             = MARSBACK_M1_BACKLIGHT_SPEED_ROLL_SLOWEST;
    BacklightRoll.speed_max             = MARSBACK_M1_BACKLIGHT_SPEED_ROLL_FASTEST;
    BacklightRoll.speed                 = (MARSBACK_M1_BACKLIGHT_SPEED_ROLL_SLOWEST + MARSBACK_M1_BACKLIGHT_SPEED_ROLL_FASTEST) / 2;
    BacklightRoll.brightness_min        = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightRoll.brightness_max        = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightRoll.brightness            = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightRoll);

    mode BacklightRipple;

    BacklightRipple.name                = "Ripple";
    BacklightRipple.value               = MARSBACK_M1_BACKLIGHT_MODE_RIPPLE;
    BacklightRipple.flags               = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightRipple.color_mode          = MODE_COLORS_NONE;
    BacklightRipple.speed_min           = MARSBACK_M1_BACKLIGHT_SPEED_RIPPLE_SLOWEST;
    BacklightRipple.speed_max           = MARSBACK_M1_BACKLIGHT_SPEED_RIPPLE_FASTEST;
    BacklightRipple.speed               = (MARSBACK_M1_BACKLIGHT_SPEED_RIPPLE_SLOWEST + MARSBACK_M1_BACKLIGHT_SPEED_RIPPLE_FASTEST) / 2;
    BacklightRipple.brightness_min      = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightRipple.brightness_max      = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightRipple.brightness          = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightRipple);

    mode BacklightWind;

    BacklightWind.name                  = "Wind";
    BacklightWind.value                 = MARSBACK_M1_BACKLIGHT_MODE_WIND;
    BacklightWind.flags                 = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    BacklightWind.color_mode            = MODE_COLORS_NONE;
    BacklightWind.speed_min             = MARSBACK_M1_BACKLIGHT_SPEED_WIND_SLOWEST;
    BacklightWind.speed_max             = MARSBACK_M1_BACKLIGHT_SPEED_WIND_FASTEST;
    BacklightWind.speed                 = (MARSBACK_M1_BACKLIGHT_SPEED_WIND_SLOWEST + MARSBACK_M1_BACKLIGHT_SPEED_WIND_FASTEST) / 2;
    BacklightWind.brightness_min        = MARSBACK_M1_BRIGHTNESS_MIN;
    BacklightWind.brightness_max        = MARSBACK_M1_BRIGHTNESS_MAX;
    BacklightWind.brightness            = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_BACKLIGHT].modes.push_back(BacklightWind);

    /*-----------------------------------------------------*\
    | Underglow zone modes                                  |
    \*-----------------------------------------------------*/
    mode UnderglowDirect;

    UnderglowDirect.name                = "Direct";
    UnderglowDirect.value               = MARSBACK_M1_MODE_DIRECT;
    UnderglowDirect.flags               = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    UnderglowDirect.color_mode          = MODE_COLORS_PER_LED;
    UnderglowDirect.brightness_min      = MARSBACK_M1_BRIGHTNESS_MIN;
    UnderglowDirect.brightness_max      = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowDirect.brightness          = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_UNDERGLOW].modes.push_back(UnderglowDirect);

    mode UnderglowBreathing;

    UnderglowBreathing.name             = "Breathing";
    UnderglowBreathing.value            = MARSBACK_M1_UNDERGLOW_MODE_BREATHING;
    UnderglowBreathing.flags            = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_MODE_SPECIFIC_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    UnderglowBreathing.color_mode       = MODE_COLORS_MODE_SPECIFIC;
    UnderglowBreathing.speed_min        = MARSBACK_M1_UNDERGLOW_SPEED_BREATHING_SLOWEST;
    UnderglowBreathing.speed_max        = MARSBACK_M1_UNDERGLOW_SPEED_BREATHING_FASTEST;
    UnderglowBreathing.speed            = (MARSBACK_M1_UNDERGLOW_SPEED_BREATHING_SLOWEST + MARSBACK_M1_UNDERGLOW_SPEED_BREATHING_FASTEST) / 2;
    UnderglowBreathing.brightness_min   = MARSBACK_M1_BRIGHTNESS_MIN;
    UnderglowBreathing.brightness_max   = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowBreathing.brightness       = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowBreathing.colors_min       = 1;
    UnderglowBreathing.colors_max       = 1;
    UnderglowBreathing.colors.resize(1);
    UnderglowBreathing.colors[0]        = ToRGBColor(255, 0, 0);

    zones[MARSBACK_M1_ZONE_UNDERGLOW].modes.push_back(UnderglowBreathing);

    mode UnderglowGradient;

    UnderglowGradient.name              = "Gradient";
    UnderglowGradient.value             = MARSBACK_M1_UNDERGLOW_MODE_GRADIENT;
    UnderglowGradient.flags             = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    UnderglowGradient.color_mode        = MODE_COLORS_NONE;
    UnderglowGradient.speed_min         = MARSBACK_M1_UNDERGLOW_SPEED_GRADIENT_SLOWEST;
    UnderglowGradient.speed_max         = MARSBACK_M1_UNDERGLOW_SPEED_GRADIENT_FASTEST;
    UnderglowGradient.speed             = (MARSBACK_M1_UNDERGLOW_SPEED_GRADIENT_SLOWEST + MARSBACK_M1_UNDERGLOW_SPEED_GRADIENT_FASTEST) / 2;
    UnderglowGradient.brightness_min    = MARSBACK_M1_BRIGHTNESS_MIN;
    UnderglowGradient.brightness_max    = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowGradient.brightness        = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_UNDERGLOW].modes.push_back(UnderglowGradient);

    mode UnderglowStream;

    UnderglowStream.name                = "Stream";
    UnderglowStream.value               = MARSBACK_M1_UNDERGLOW_MODE_STREAM;
    UnderglowStream.flags               = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    UnderglowStream.color_mode          = MODE_COLORS_NONE;
    UnderglowStream.speed_min           = MARSBACK_M1_UNDERGLOW_SPEED_STREAM_SLOWEST;
    UnderglowStream.speed_max           = MARSBACK_M1_UNDERGLOW_SPEED_STREAM_FASTEST;
    UnderglowStream.speed               = (MARSBACK_M1_UNDERGLOW_SPEED_STREAM_SLOWEST + MARSBACK_M1_UNDERGLOW_SPEED_STREAM_FASTEST) / 2;
    UnderglowStream.brightness_min      = MARSBACK_M1_BRIGHTNESS_MIN;
    UnderglowStream.brightness_max      = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowStream.brightness          = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_UNDERGLOW].modes.push_back(UnderglowStream);

    mode UnderglowStar;

    UnderglowStar.name                  = "Star";
    UnderglowStar.value                 = MARSBACK_M1_UNDERGLOW_MODE_STAR;
    UnderglowStar.flags                 = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    UnderglowStar.color_mode            = MODE_COLORS_NONE;
    UnderglowStar.speed_min             = MARSBACK_M1_UNDERGLOW_SPEED_STAR_SLOWEST;
    UnderglowStar.speed_max             = MARSBACK_M1_UNDERGLOW_SPEED_STAR_FASTEST;
    UnderglowStar.speed                 = (MARSBACK_M1_UNDERGLOW_SPEED_STAR_SLOWEST + MARSBACK_M1_UNDERGLOW_SPEED_STAR_FASTEST) / 2;
    UnderglowStar.brightness_min        = MARSBACK_M1_BRIGHTNESS_MIN;
    UnderglowStar.brightness_max        = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowStar.brightness            = MARSBACK_M1_BRIGHTNESS_MAX;

    zones[MARSBACK_M1_ZONE_UNDERGLOW].modes.push_back(UnderglowStar);

    mode UnderglowBlink;

    UnderglowBlink.name                 = "Blink";
    UnderglowBlink.value                = MARSBACK_M1_UNDERGLOW_MODE_BLINK;
    UnderglowBlink.flags                = MODE_FLAG_HAS_SPEED | MODE_FLAG_HAS_MODE_SPECIFIC_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    UnderglowBlink.color_mode           = MODE_COLORS_MODE_SPECIFIC;
    UnderglowBlink.speed_min            = MARSBACK_M1_UNDERGLOW_SPEED_BLINK_SLOWEST;
    UnderglowBlink.speed_max            = MARSBACK_M1_UNDERGLOW_SPEED_BLINK_FASTEST;
    UnderglowBlink.speed                = (MARSBACK_M1_UNDERGLOW_SPEED_BLINK_SLOWEST + MARSBACK_M1_UNDERGLOW_SPEED_BLINK_FASTEST) / 2;
    UnderglowBlink.brightness_min       = MARSBACK_M1_BRIGHTNESS_MIN;
    UnderglowBlink.brightness_max       = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowBlink.brightness           = MARSBACK_M1_BRIGHTNESS_MAX;
    UnderglowBlink.colors_min           = 1;
    UnderglowBlink.colors_max           = 1;
    UnderglowBlink.colors.resize(1);
    UnderglowBlink.colors[0]            = ToRGBColor(255, 0, 0);

    zones[MARSBACK_M1_ZONE_UNDERGLOW].modes.push_back(UnderglowBlink);

    mode UnderglowOff;

    UnderglowOff.name                   = "Off";
    UnderglowOff.value                  = MARSBACK_M1_MODE_UNDERGLOW_OFF;
    UnderglowOff.flags                  = MODE_FLAG_MANUAL_SAVE;
    UnderglowOff.color_mode             = MODE_COLORS_NONE;

    zones[MARSBACK_M1_ZONE_UNDERGLOW].modes.push_back(UnderglowOff);
}

/*---------------------------------------------------------*\
| A zone follows the device mode when no zone mode is       |
| selected                                                  |
\*---------------------------------------------------------*/
bool RGBController_MarsbackM1::ZoneUsesDeviceMode(unsigned int zone_idx)
{
    return(zones[zone_idx].active_mode < 0 || zones[zone_idx].active_mode >= (int)zones[zone_idx].modes.size());
}

const mode* RGBController_MarsbackM1::GetEffectiveMode(unsigned int zone_idx)
{
    if(!ZoneUsesDeviceMode(zone_idx))
    {
        return(&zones[zone_idx].modes[zones[zone_idx].active_mode]);
    }

    if(active_mode >= 0 && active_mode < (int)modes.size())
    {
        return(&modes[active_mode]);
    }

    return(NULL);
}

/*---------------------------------------------------------*\
| Make the next update send every key again                 |
\*---------------------------------------------------------*/
void RGBController_MarsbackM1::ForgetSentColors()
{
    sent_colors.assign(leds.size(), 0);
    sent_colors_valid.assign(leds.size(), false);
}

void RGBController_MarsbackM1::DeviceUpdateLEDs()
{
    for(unsigned int led_idx = 0; led_idx < leds.size(); led_idx++)
    {
        DeviceUpdateSingleLED(led_idx);
    }
}

void RGBController_MarsbackM1::DeviceUpdateZoneLEDs(int zone)
{
    if(zone < 0 || zone >= (int)zones.size())
    {
        return;
    }

    for(unsigned int led_idx = zones[zone].start_idx; led_idx < zones[zone].start_idx + zones[zone].leds_count; led_idx++)
    {
        DeviceUpdateSingleLED(led_idx);
    }
}

void RGBController_MarsbackM1::DeviceUpdateSingleLED(int led)
{
    if(led < 0 || led >= (int)leds.size())
    {
        return;
    }

    bool            is_underglow    = (unsigned int)led >= zones[MARSBACK_M1_ZONE_UNDERGLOW].start_idx;
    unsigned int    zone_idx        = is_underglow ? MARSBACK_M1_ZONE_UNDERGLOW : MARSBACK_M1_ZONE_BACKLIGHT;
    const mode*     selected_mode   = GetEffectiveMode(zone_idx);

    if(selected_mode == NULL || selected_mode->value != MARSBACK_M1_MODE_DIRECT)
    {
        return;
    }

    if(is_underglow)
    {
        controller->SetUnderglowMode(MARSBACK_M1_UNDERGLOW_MODE_STATIC, 0, false, colors[led]);
    }
    else
    {
        /*-------------------------------------------------*\
        | Each key needs its own packet, so skip keys that  |
        | already have the right color.  A key that failed  |
        | to send is tried again on the next update.        |
        \*-------------------------------------------------*/
        if(sent_colors_valid[led] && sent_colors[led] == colors[led])
        {
            return;
        }

        unsigned int address    = leds[led].value;

        sent_colors[led]        = colors[led];
        sent_colors_valid[led]  = controller->SetKeyColor((address >> 8) & 0xFF, address & 0xFF, colors[led]);
    }
}

void RGBController_MarsbackM1::DeviceUpdateMode()
{
    if(active_mode < 0 || active_mode >= (int)modes.size() || modes[active_mode].value != MARSBACK_M1_MODE_DIRECT)
    {
        return;
    }

    ForgetSentColors();

    const mode*     backlight_mode          = GetEffectiveMode(MARSBACK_M1_ZONE_BACKLIGHT);
    const mode*     underglow_mode          = GetEffectiveMode(MARSBACK_M1_ZONE_UNDERGLOW);
    unsigned char   layers                  = 0;
    int             underglow_brightness    = MARSBACK_M1_BRIGHTNESS_UNCHANGED;

    if(backlight_mode != NULL && backlight_mode->value != MARSBACK_M1_MODE_DIRECT)
    {
        layers |= MARSBACK_M1_LAYER_BACKLIGHT;
    }
    else
    {
        layers |= MARSBACK_M1_LAYER_CUSTOM;
    }

    if(underglow_mode == NULL || underglow_mode->value != MARSBACK_M1_MODE_UNDERGLOW_OFF)
    {
        layers                 |= MARSBACK_M1_LAYER_UNDERGLOW;
        underglow_brightness    = GetSelectedBrightness(underglow_mode);
    }

    if(!controller->SetLightingSettings(MARSBACK_M1_LAYER_BACKLIGHT | MARSBACK_M1_LAYER_CUSTOM | MARSBACK_M1_LAYER_UNDERGLOW,
                                        layers,
                                        GetSelectedBrightness(backlight_mode),
                                        underglow_brightness))
    {
        return;
    }

    DeviceUpdateLEDs();
}

void RGBController_MarsbackM1::DeviceUpdateZoneMode(int zone)
{
    if(zone < 0 || zone >= (int)zones.size())
    {
        return;
    }

    const mode* selected_mode = GetEffectiveMode(zone);

    if(selected_mode == NULL)
    {
        return;
    }

    bool            has_color   = selected_mode->color_mode == MODE_COLORS_MODE_SPECIFIC && !selected_mode->colors.empty();
    RGBColor        color       = has_color ? selected_mode->colors[0] : ToRGBColor(0, 0, 0);
    unsigned int    brightness  = GetSelectedBrightness(selected_mode);

    if(zone == MARSBACK_M1_ZONE_BACKLIGHT)
    {
        ForgetSentColors();

        if(selected_mode->value == MARSBACK_M1_MODE_DIRECT)
        {
            if(controller->SetLightingSettings(MARSBACK_M1_LAYER_BACKLIGHT | MARSBACK_M1_LAYER_CUSTOM, MARSBACK_M1_LAYER_CUSTOM, brightness, MARSBACK_M1_BRIGHTNESS_UNCHANGED))
            {
                DeviceUpdateZoneLEDs(zone);
            }
        }
        else
        {
            if(controller->SetLightingSettings(MARSBACK_M1_LAYER_BACKLIGHT | MARSBACK_M1_LAYER_CUSTOM, MARSBACK_M1_LAYER_BACKLIGHT, brightness, MARSBACK_M1_BRIGHTNESS_UNCHANGED))
            {
                controller->SetBacklightMode(selected_mode->value, selected_mode->speed, has_color, color);
            }
        }
    }
    else
    {
        if(selected_mode->value == MARSBACK_M1_MODE_UNDERGLOW_OFF)
        {
            controller->SetLightingSettings(MARSBACK_M1_LAYER_UNDERGLOW, 0, MARSBACK_M1_BRIGHTNESS_UNCHANGED, MARSBACK_M1_BRIGHTNESS_UNCHANGED);
        }
        else if(selected_mode->value == MARSBACK_M1_MODE_DIRECT)
        {
            if(controller->SetLightingSettings(MARSBACK_M1_LAYER_UNDERGLOW, MARSBACK_M1_LAYER_UNDERGLOW, MARSBACK_M1_BRIGHTNESS_UNCHANGED, brightness))
            {
                DeviceUpdateZoneLEDs(zone);
            }
        }
        else
        {
            if(controller->SetLightingSettings(MARSBACK_M1_LAYER_UNDERGLOW, MARSBACK_M1_LAYER_UNDERGLOW, MARSBACK_M1_BRIGHTNESS_UNCHANGED, brightness))
            {
                controller->SetUnderglowMode(selected_mode->value, selected_mode->speed, has_color, color);
            }
        }
    }
}

void RGBController_MarsbackM1::DeviceSaveMode()
{
    controller->SaveLighting();
}
