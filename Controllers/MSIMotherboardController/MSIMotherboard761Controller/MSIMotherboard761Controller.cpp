/*---------------------------------------------------------*\
| MSIMotherboard761Controller.cpp                           |
|                                                           |
|   Driver for MSI Mystic Light 761-byte motherboard        |
|                                                           |
|   Direct mode functionality has been implemented based on |
|   the SignalRGB project                                   |
|   (https://signalrgb.com/)                                |
|                                                           |
|   rom4ster                                    11 Jun 2025 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstring>
#include <thread>
#include <vector>
#include "LogManager.h"
#include "MSIMotherboard761Controller.h"
#include "StringUtils.h"

#define NUM_CONFS sizeof(board_configs) / sizeof(mystic_light_761_config)
#define NUM_SELECT_ALL_ZONES sizeof(select_all_zones) / sizeof(MSI_ZONE)
#define COLOR_BLACK {0, 0, 0}
#define IS_JARGB(X) (X == MSI_ZONE_JARGB_1 || X == MSI_ZONE_JARGB_2 || X == MSI_ZONE_JARGB_3)
#define GET_CHAR_PTR_REF(X) (unsigned char *) &(X)
#define ARRAY_ROW(X, Y) (get_zone_setup_index(X) * 16 + (Y))
#define ARRAY_ROW_RAW(X, Y) ((X) * 16 + (Y))
#define SETUP_ARRAY_SIZE 290

struct mystic_light_761_config
{
    const std::string *                      name;                  // Name of the board
    int                                      numof_onboard_leds;    // number of onboard leds
    int                                      numof_pipe1_leds;      // number of pipe 1 leds (used in per LED mode only)
    int                                      numof_pipe3_leds;      // number of pipe 3 leds (used in per LED mode only)
    int                                      numof_JRGBs;           // number of supported JRGB headers (used in per LED mode only)
    const std::vector<MSI_ZONE>*             supported_zones;       // pointer to vector of supported zones
    MSIMotherboard761Controller::DIRECT_MODE per_led_mode;          // type of direct mode support
};

static const std::vector<MSI_ZONE> zone_set1 =
{
        MSI_ZONE_JAF,
        MSI_ZONE_JARGB_1,
        MSI_ZONE_JARGB_2,
        MSI_ZONE_JARGB_3,
};

static const std::vector<MSI_ZONE> zone_set2 =
{
    MSI_ZONE_JAF,
    MSI_ZONE_JARGB_1,
    MSI_ZONE_JARGB_2,
    MSI_ZONE_JARGB_3,
    MSI_ZONE_J_PIPE_1,
};

static const std::vector<MSI_ZONE> zone_set3 =
{
    MSI_ZONE_JAF,
    MSI_ZONE_JARGB_1,
    MSI_ZONE_JARGB_2,
    MSI_ZONE_JARGB_3,
    MSI_ZONE_J_PIPE_1,
    MSI_ZONE_J_PIPE_3,
};

static const std::vector<MSI_ZONE> zone_set_jrgb1 =
{
    MSI_ZONE_JAF,
    MSI_ZONE_JARGB_1,
    MSI_ZONE_JARGB_2,
    MSI_ZONE_JARGB_3,
    MSI_ZONE_J_RGB_1,
};

static const std::string board_names[] =
{
    "MSI MAG X870 TOMAHAWK WIFI (MS-7E51)",
    "MSI MAG B850M MORTAR WIFI (MS-7E61)",
    "MSI MPG B850I EDGE TI WIFI (MS-7E79)",
    "MSI X870 GAMING PLUS WIFI (MS-7E47)",
    "MSI B850 GAMING PLUS WIFI6E (MS-7E80)",
    "MSI B850M GAMING PLUS WIFI6E (MS-7E81)",
    "MSI MPG X870E CARBON WIFI (MS-7E49)",
    "MSI Z890 GAMING PLUS WIFI (MS-7E34)",
    "MSI Z890 GAMING PLUS WIFI6E (MS-7E34)",
    "MSI X870E GAMING PLUS WIFI (MS-7E70)",
    "MSI MAG X870E TOMAHAWK WIFI (MS-7E59)",
    "MSI PRO B850-P WIFI (MS-7E56)",
    "MSI B850M GAMING PLUS WIFI (MS-7E66)",
    "MSI PRO X870E-P WIFI (MS-7E70)",
    "MSI MPG X870I EDGE TI EVO WIFI (MS-7E50)",
    "MSI B850 GAMING PLUS WIFI (MS-7E56)",
    "MSI PRO X870-P WIFI (MS-7E47)",
    "MSI MPG X870E EDGE TI WIFI (MS-7E59)",
    "MSI MAG B850 TOMAHAWK MAX WIFI (MS-7E62)",
    "MSI PRO B850M-P WIFI (MS-7E71)",
    "MSI MAG Z890 TOMAHAWK WIFI (MS-7E32)",
    "MSI MPG B850 EDGE TI WIFI (MS-7E62)",
    "MSI PRO B850M-VC WIFI6E (MS-7E71)",
    "MSI MAG B850 TOMAHAWK WIFI (MS-7E53)",
    "MSI MEG Z890 UNIFY-X (MS-7E20)",
    "MSI PRO X870E-S EVO WIFI (MS-7E86)",
    "MSI MAG X870E GAMING MAX WIFI (MS-7E86)",
    "MSI PRO Z890-P WIFI (MS-7E34)",
    "MSI B850 GAMING PLUS WIFI PZ (MS-7E75)",
    "MSI MAG X870E TOMAHAWK MAX WIFI PZ (MS-7E84)",
    "MSI PRO B850M-A WIFI PZ (MS-7E78)",
    "MSI B850MPOWER (MS-7E83)",
    "MSI B840M GAMING WIFI6E (MS-7E76)",
    "MSI PRO B850M-A WIFI (MS-7E66)",
    "MSI PRO B850-S WIFI6E (MS-7E80)",
    "MSI B850M GAMING WIFI (MS-7E82)",
    "MSI PRO B850-S EVO WIFI (MS-7E97)",
    "MSI B850M GAMING WIFI6E (MS-7E87)",
    "MSI PRO B840-P WIFI (MS-7E57)",
    "MSI MEG X870E ACE MAX (MS-7E85)",
    "MSI B850 GAMING PRO WIFI6E (MS-7E89)",
    "MSI PRO B860-P WIFI (MS-7E41)",
    "MSI MAG X870E TOMAHAWK MAX WIFI (MS-7E59)",
    "MSI MAG B550 TOMAHAWK WIFI (MS-7C91)",
    "MSI MAG B850 TOMAHAWK MAX WIFI II (MS-7E62)",
    "MSI PRO Z890-A WIFI (MS-7E32)"
};

static const mystic_light_761_config board_configs[] =
{
    { &(board_names[0]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI X870 TOMAHAWK WIFI
    { &(board_names[1]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI MAG B850M MORTAR WIFI
    { &(board_names[2]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI MPG B850I EDGE TI WIFI
    { &(board_names[3]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI X870 GAMING PLUS WIFI
    { &(board_names[4]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI B850 GAMING PLUS WIFI6E
    { &(board_names[5]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI B850M GAMING PLUS WIFI6E
    { &(board_names[6]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI MPG X870E CARBON WIFI
    { &(board_names[7]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI Z890 GAMING PLUS WIFI
    { &(board_names[8]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI Z890 GAMING PLUS WIFI 6E
    { &(board_names[9]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI X870E GAMING PLUS WIFI
    { &(board_names[10]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },      // MSI MAG X870E TOMAHAWK WIFI
    { &(board_names[11]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B850-P WIFI (MS-7E56)
    { &(board_names[12]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI B850M GAMING PLUS WIFI
    { &(board_names[13]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO X870E-P WIFI
    { &(board_names[14]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MPG X870I EDGE TI EVO WIFI (MS-7E50)
    { &(board_names[15]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI B850 GAMING PLUS WIFI (MS-7E56)
    { &(board_names[16]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO X870-P WIFI
    { &(board_names[17]), 0,  10, 0, 1, &zone_set2,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MPG X870E EDGE TI WIFI
    { &(board_names[18]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG B850 TOMAHAWK MAX WIFI
    { &(board_names[19]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B850M-P WIFI (MS-7E71)
    { &(board_names[20]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG Z890 TOMAHAWK WIFI (MS-7E32)
    { &(board_names[21]), 0,  10, 0, 1, &zone_set2,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MPG B850 EDGE TI WIFI (MS-7E62)
    { &(board_names[22]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B850M-VC WIFI6E (MS-7E71)
    { &(board_names[23]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG B850 TOMAHAWK WIFI (MS-7E53)
    { &(board_names[24]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MEG Z890 UNIFY-X (MS-7E20)
    { &(board_names[25]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO X870E-S EVO WIFI (MS-7E86)
    { &(board_names[26]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG X870E GAMING MAX WIFI (MS-7E86)
    { &(board_names[27]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO Z890-P WIFI (MS-7E34)
    { &(board_names[28]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI B850 GAMING PLUS WIFI PZ (MS-7E75)
    { &(board_names[29]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG X870E TOMAHAWK MAX WIFI PZ (MS-7E84)
    { &(board_names[30]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B850M-A WIFI PZ (MS-7E78)
    { &(board_names[31]), 0,  0,  0, 1, &zone_set_jrgb1, MSIMotherboard761Controller::DIRECT_MODE_PER_LED },     // MSI B850MPOWER (MS-7E83)
    { &(board_names[32]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI B840M GAMING WIFI6E (MS-7E76)
    { &(board_names[33]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B850M-A WIFI (MS-7E66)
    { &(board_names[34]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B850-S WIFI6E (MS-7E80)
    { &(board_names[35]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI B850M GAMING WIFI (MS-7E82)
    { &(board_names[36]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B850-S EVO WIFI (MS-7E97)
    { &(board_names[37]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI B850M GAMING WIFI6E (MS-7E87)
    { &(board_names[38]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B840-P WIFI (MS-7E57)
    { &(board_names[39]), 0,  6,  2, 1, &zone_set3,  MSIMotherboard761Controller::DIRECT_MODE_SELECT_ALL },     // MSI MEG X870E ACE MAX (MS-7E85)
    { &(board_names[40]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI B850 GAMING PRO WIFI6E (MS-7E89)
    { &(board_names[41]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO B860-P WIFI (MS-7E41)
    { &(board_names[42]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG X870E TOMAHAWK MAX WIFI (MS-7E59)
    { &(board_names[43]), 0,  0,  0, 1, &zone_set1, MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG B550 TOMAHAWK WIFI (MS-7C91)
    { &(board_names[44]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI MAG B850 TOMAHAWK MAX WIFI II (MS-7E62)
    { &(board_names[45]), 0,  0,  0, 1, &zone_set1,  MSIMotherboard761Controller::DIRECT_MODE_ZONE_BASED },     // MSI PRO Z890-A WIFI (MS-7E32)
};

enum MSI_ZONE setup_map [] =
    {
        MSI_ZONE_JARGB_1,
        MSI_ZONE_JARGB_2,
        MSI_ZONE_JARGB_3,
        MSI_ZONE_JAF,
        MSI_ZONE_J_PIPE_1,
        MSI_ZONE_J_PIPE_2,
        MSI_ZONE_J_PIPE_3,
        MSI_ZONE_J_PIPE_4,
        MSI_ZONE_J_PIPE_5,
        MSI_ZONE_J_RGB_1,
        MSI_ZONE_J_RGB_2,
        MSI_ZONE_ON_BOARD_LED_0,
        MSI_ZONE_ON_BOARD_LED_1,
        MSI_ZONE_ON_BOARD_LED_2,
        MSI_ZONE_ON_BOARD_LED_3,
        MSI_ZONE_ON_BOARD_LED_4,
        MSI_ZONE_ON_BOARD_LED_5,

};

/*---------------------------------------------------------*\
| Zones driven by one select all report.  The board reads   |
| them in this order, not in setup row order.               |
\*---------------------------------------------------------*/
static const MSI_ZONE select_all_zones[] =
{
    MSI_ZONE_J_PIPE_1,
    MSI_ZONE_J_PIPE_3,
    MSI_ZONE_JARGB_1,
    MSI_ZONE_JARGB_2,
    MSI_ZONE_JARGB_3,
};

int get_zone_setup_index(MSI_ZONE index)
{
    int size = sizeof(setup_map) / sizeof(setup_map[0]);
    for(int i = 0; i < size; i++)
    {
        if(setup_map[i] == index)
        {
            return i;
        }
    }
    return -1;
}

/*---------------------------------------------------------*\
| Option byte of a zone's config row in Direct mode.        |
| JPIPE3 ignores the data in its own per-LED area while the |
| select all bit (0x80) is set.                             |
\*---------------------------------------------------------*/
static unsigned char get_direct_mode_option(MSI_ZONE zone)
{
    if((get_zone_setup_index(zone) <= 3) || (zone == MSI_ZONE_J_PIPE_3))
    {
        return 0x15;
    }

    return 0x95;
}

static unsigned char msi_mode_to_761_hw_mode(MSI_MODE mode)
{
    switch(mode)
    {
        case MSI_MODE_DISABLE:
            return 0x00;
        case MSI_MODE_COLOR_WAVE:
            return 0x01;
        case MSI_MODE_STATIC:
            return 0x02;
        case MSI_MODE_FIRE:
            return 0x03;
        case MSI_MODE_BREATHING:
            return 0x04;
        case MSI_MODE_COLOR_RING:
            return 0x05;
        case MSI_MODE_LIGHTNING:
            return 0x06;
        /* 0x07 (Recreation) requires host-driven EP2 audio level frames and is not exposed. */
        case MSI_MODE_METEOR:
            return 0x08;
        case MSI_MODE_DIRECT_DUMMY:
            return 0x09;
        default:
            return 0x02;
    }
}

// Copying from signal plugin
// DO NOT MODIFY THIS ARRAY DIRECTLY, MAKE COPY
unsigned char initial_setup_array[] =
{
    0x50,
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x15, 0x78, //JARGB 1
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x15, 0x78, //JARGB 2
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x15, 0x78, //JARGB 3
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x15, 0x78, //JAF //Fans go here with the weird connector
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x95, 0x1E, //JPIPE1
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //JPIPE2 //95 for active zones 94 for inactive
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x95, 0x1E, //JPIPE3
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //JPIPE4
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //JPIPE5
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x95, 0x1E, //JRGB1
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //JRGB2
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //Onboard1
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //Onboard2
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //Onboard3
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //Onboard4
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //Onboard5
    0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x1E, //Onboard6
    0x09, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x95, 0x1E, //Select all?
    0x00
};

unsigned char * initializer_array()
{
    unsigned char * arr = (unsigned char *) malloc(SETUP_ARRAY_SIZE);
    for(int i = 0; i < SETUP_ARRAY_SIZE; i++)
    {
        arr[i] = initial_setup_array[i];
    }
    return arr;
}

void init_packet(FeaturePacket_Zone_761 * packet)
{
    packet->dirty         = false;
    packet->packet.fixed1 = 0x09;
    packet->packet.fixed2 = 0x00;
    packet->packet.fixed3 = 0x00;
    packet->packet.hdr2   = 240;

    for(int i = 0; i < NUM_LEDS_761; i++)
    {
        packet->packet.colors[i] = 0x0;
    }

}

MSIMotherboard761Controller::MSIMotherboard761Controller(hid_device* handle, const char* path, std::string dev_name)
{
    dev                                             = handle;
    location                                        = path;
    name                                            = dev_name;

    const mystic_light_761_config * board_config    = nullptr;
    for(std::size_t i = 0; i < NUM_CONFS; i++)
    {
        if(*(board_configs[i].name) == name)
        {
            board_config = &board_configs[i];
            break;
        }
    }

    if(board_config != nullptr)
    {
        supported_zones     = (std::vector<MSI_ZONE>*) board_config->supported_zones;
        direct_mode             = true;
        global_switch_checked   = false;
        memset(gen1_initialized, 0, sizeof(gen1_initialized));
        memset(gen1_pending, 0, sizeof(gen1_pending));
        current_mode            = MSI_MODE_DIRECT_DUMMY;
        numof_pipe1_leds    = board_config->numof_pipe1_leds;
        numof_pipe3_leds    = board_config->numof_pipe3_leds;
        per_led_mode        = board_config->per_led_mode;
        select_all_active   = false;
        unsigned int max    = 0;

        for(std::size_t i = 0; i < board_config->supported_zones[0].size(); i++)
        {
            unsigned int curr_val = (unsigned int) (board_config->supported_zones[0][i]);

            if(curr_val > max)
            {
                max = curr_val;
            }
        }

        /*-------------------------------------------------*\
        | Need to send configuration to board               |
        \*-------------------------------------------------*/
        unsigned char * conf_arr = initializer_array();

        /*-------------------------------------------------*\
        | First set everything off                          |
        \*-------------------------------------------------*/
        for(int i = 4; i < 17; i++)
        {
            conf_arr[ARRAY_ROW_RAW(i, 1)]  = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 2)]  = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 6)]  = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 10)] = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 11)] = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 12)] = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 13)] = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 14)] = 0x00;
            conf_arr[ARRAY_ROW_RAW(i, 15)] = 0x00;
        }

        for(std::size_t i = 0; i < supported_zones->size(); i++)
        {
            MSI_ZONE supp_zone = (*supported_zones)[i];
            ZoneConfig conf;
            conf.msi_zone = supp_zone;
            /*---------------------------------------------*\
            | Turn on relevant zones (0-3 are always        |
            | active)                                       |
            \*---------------------------------------------*/
            if(get_zone_setup_index(supp_zone) > 3)
            {
                conf_arr[ARRAY_ROW(supp_zone,1 )] = 0x09;
                conf_arr[ARRAY_ROW(supp_zone,2 )] = 0xFF;
                conf_arr[ARRAY_ROW(supp_zone,6 )] = 0xFF;
                conf_arr[ARRAY_ROW(supp_zone,10)] = 0xFF;
                conf_arr[ARRAY_ROW(supp_zone,11)] = 0xFF;
                conf_arr[ARRAY_ROW(supp_zone,12)] = 0xFF;
                conf_arr[ARRAY_ROW(supp_zone,13)] = 0xFF;
                conf_arr[ARRAY_ROW(supp_zone,14)] = 0x03;
                conf_arr[ARRAY_ROW(supp_zone,15)] = get_direct_mode_option(supp_zone);
            }
            ZoneData * dat = new ZoneData;
            conf.zone_data = dat;
            zone_configs.push_back(conf);
        }

        if(dev)
        {
            ReadName();
            ReadFwVersion();
            ReadSettings();

            /*---------------------------------------------*\
            | Push config so setting colors works           |
            \*---------------------------------------------*/
            int res = hid_send_feature_report(dev, conf_arr, SETUP_ARRAY_SIZE);
            LOG_INFO("Sending configuration resulted in %i\n", res);

            data                        = new FeaturePacket_761;

            data->jaf.zone              = MSI_ZONE_JAF;
            data->jargb1.zone           = MSI_ZONE_JARGB_1;
            data->jargb2.zone           = MSI_ZONE_JARGB_2;
            data->jargb3.zone           = MSI_ZONE_JARGB_3;
            data->jpipe1.zone           = MSI_ZONE_J_PIPE_1;
            data->jpipe3.zone           = MSI_ZONE_J_PIPE_3;
            data->jrgb1.zone            = MSI_ZONE_J_RGB_1;

            data->jaf.packet.hdr0       = 0x08;
            data->jargb1.packet.hdr0    = 0x04;
            data->jargb2.packet.hdr0    = 0x04;
            data->jargb3.packet.hdr0    = 0x04;
            data->jpipe1.packet.hdr0    = 0x06;
            data->jpipe3.packet.hdr0    = 0x03;
            data->jrgb1.packet.hdr0     = 0x02;

            data->jaf.packet.hdr1       = 0x00;
            data->jargb1.packet.hdr1    = 0x00;
            data->jargb2.packet.hdr1    = 0x01;
            data->jargb3.packet.hdr1    = 0x02;
            data->jpipe1.packet.hdr1    = 0x00;
            data->jpipe3.packet.hdr1    = 0x02;
            data->jrgb1.packet.hdr1     = 0x00;

            init_packet(&data->jaf);
            init_packet(&data->jargb1);
            init_packet(&data->jargb2);
            init_packet(&data->jargb3);
            init_packet(&data->jpipe1);
            init_packet(&data->jpipe3);
            init_packet(&data->jrgb1);
            data->jpipe1.packet.hdr2    = numof_pipe1_leds;
            data->jpipe3.packet.hdr2    = numof_pipe3_leds;
            data->jrgb1.packet.hdr2     = 1;
        }

        /*-------------------------------------------------*\
        | Sent again when a zone is resized                 |
        \*-------------------------------------------------*/
        setup_data  = conf_arr;
        setup_dirty = false;
    }
    else
    {
        throw std::runtime_error(BOARD_UNSUPPORTED_ERROR);
    }

}

MSIMotherboard761Controller::~MSIMotherboard761Controller()
{
    hid_close(dev);

    if(data)
    {
        delete data;
        data = nullptr;
    }

    if(setup_data)
    {
        free(setup_data);
        setup_data = nullptr;
    }

    for(ZoneConfig& zone : zone_configs)
    {
        if(zone.zone_data)
        {
            delete zone.zone_data;
            zone.zone_data = nullptr;
        }
    }
    zone_configs.clear();
}

bool MSIMotherboard761Controller::HasZone(MSI_ZONE zone)
{
    if(!supported_zones)
    {
        return false;
    }

    for(std::size_t i = 0; i < supported_zones->size(); i++)
    {
        if((*supported_zones)[i] == zone)
        {
            return true;
        }
    }

    return false;
}

bool MSIMotherboard761Controller::EnsureGlobalSwitch()
{
    if(!dev)
    {
        return false;
    }

    unsigned char buf[64];
    memset(buf, 0, sizeof(buf));
    buf[0] = 0x01;
    buf[1] = 0xBA;

    if(hid_write(dev, buf, sizeof(buf)) < 0)
    {
        LOG_WARNING("[%s]: failed to query global RGB switch", name.c_str());
        return false;
    }

    memset(buf, 0, sizeof(buf));
    if(hid_read_timeout(dev, buf, sizeof(buf), 50) > 0 && buf[1] == 0x5A && buf[6] == 0)
    {
        memset(buf, 0, sizeof(buf));
        buf[0] = 0x01;
        buf[1] = 0xBB;
        buf[6] = 0x01;

        if(hid_write(dev, buf, sizeof(buf)) < 0)
        {
            LOG_WARNING("[%s]: failed to enable global RGB switch", name.c_str());
            return false;
        }

        hid_read_timeout(dev, buf, sizeof(buf), 50);
    }

    return true;
}

bool MSIMotherboard761Controller::DisableGen2OnPort(unsigned char port)
{
    if(!dev || port >= 4)
    {
        return false;
    }

    unsigned char buf[64];
    memset(buf, 0, sizeof(buf));
    buf[0] = 0x01;
    buf[1] = 0x84;
    buf[6] = port;
    buf[7] = 0x00;

    if(hid_write(dev, buf, sizeof(buf)) < 0)
    {
        LOG_WARNING("[%s]: failed to switch port %u to Gen1 mode", name.c_str(), port);
        return false;
    }

    hid_read_timeout(dev, buf, sizeof(buf), 50);
    LOG_DEBUG("[%s]: switched port %u to Gen1 mode", name.c_str(), port);
    return true;
}

void MSIMotherboard761Controller::MarkPortPending(MSI_ZONE zone)
{
    int idx = get_zone_setup_index(zone);
    if(idx >= 0 && idx < 4 && !gen1_initialized[idx])
    {
        gen1_pending[idx] = true;
    }
}

bool MSIMotherboard761Controller::EnsureGen1PortsReady()
{
    if(!dev)
    {
        return false;
    }

    if(!global_switch_checked)
    {
        global_switch_checked = EnsureGlobalSwitch();
    }

    bool switched = false;

    for(unsigned char port = 0; port < 4; port++)
    {
        if(gen1_pending[port] && !gen1_initialized[port])
        {
            if(DisableGen2OnPort(port))
            {
                gen1_initialized[port] = true;
                gen1_pending[port]     = false;
                setup_dirty            = true;
                switched               = true;
            }
        }
    }

    return switched;
}

void MSIMotherboard761Controller::SetMode
    (
    MSI_ZONE        zone,
    MSI_MODE        mode,
    MSI_SPEED       speed,
    MSI_BRIGHTNESS  brightness,
    bool            rainbow_color,
    bool            direction
    )
{
    int idx = get_zone_setup_index(zone);
    if(idx < 0 || !setup_data)
    {
        return;
    }

    unsigned char hw_mode   = msi_mode_to_761_hw_mode(mode);
    current_mode            = mode;

    unsigned char bri = (unsigned char)((brightness + 1) / 2);
    if(bri > 5)
    {
        bri = 5;
    }
    unsigned char spd       = (unsigned char)(speed & 0x03);
    unsigned char user_flag = rainbow_color ? 0x00 : 0x20;
    unsigned char dir_flag  = direction ? 0x40 : 0x00;
    unsigned char opt2      = (unsigned char)(dir_flag | user_flag | ((bri & 0x07) << 2) | spd);

    setup_data[ARRAY_ROW_RAW(idx, 1)]  = hw_mode;
    setup_data[ARRAY_ROW_RAW(idx, 14)] = 0x00; /* Option1: ColorCount = 1 */
    setup_data[ARRAY_ROW_RAW(idx, 15)] = opt2;
    setup_dirty = true;
    MarkPortPending(zone);
}

std::string MSIMotherboard761Controller::GetDeviceName()
{
    return name;
}

std::string MSIMotherboard761Controller::GetFWVersion()
{
    return std::string("AP/LD ").append(version_aprom).append(" / ").append(version_ldrom);
}

std::string MSIMotherboard761Controller::GetDeviceLocation()
{
    return("HID: " + location);
}

std::string MSIMotherboard761Controller::GetSerial()
{
    wchar_t serial_string[128];
    int ret = hid_get_serial_number_string(dev, serial_string, 128);

    if(ret != 0)
    {
        return("");
    }

    return(StringUtils::wstring_to_string(serial_string));
}

bool MSIMotherboard761Controller::ReadSettings()
{
    /*-----------------------------------------------------*\
    | Read packet from hardware, return true if successful  |
    \*-----------------------------------------------------*/
    unsigned char buffer [500];
    buffer[0] = 0x51;
    return (hid_get_feature_report(dev, buffer, 500)) > 0 ;
}

bool MSIMotherboard761Controller::Update
    (
    bool save
    )
{
    bool flag             = true;
    bool just_initialized = EnsureGen1PortsReady();
    FeaturePacket_Zone_761* packets[] = { &data->jaf, &data->jargb1, &data->jargb2, &data->jargb3, &data->jrgb1, &data->jpipe1, &data->jpipe3 };

    if(setup_data)
    {
        setup_data[SETUP_ARRAY_SIZE - 1] = save ? 0x01 : 0x00;
        if(save)
        {
            setup_dirty = true;
        }
    }

    SendConfiguration();

    if(save && setup_data)
    {
        setup_data[SETUP_ARRAY_SIZE - 1] = 0x00;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    if(just_initialized && direct_mode)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    if(!direct_mode)
    {
        return flag;
    }

    /*-----------------------------------------------------*\
    | The board takes around 90ms for each report, so send  |
    | all select all zones in one report when possible      |
    \*-----------------------------------------------------*/
    if(select_all_active)
    {
        FeaturePacket_PerLED_761    select_all;
        unsigned int                offset      = 0;
        bool                        dirty       = false;

        select_all.hdr0 = 0x06;
        select_all.hdr1 = 0x00;
        memset(select_all.colors, 0, sizeof(select_all.colors));

        for(unsigned int i = 0; i < NUM_SELECT_ALL_ZONES; i++)
        {
            FeaturePacket_Zone_761* packet = GetZonePacket(select_all_zones[i]);

            memcpy(&select_all.colors[offset * 3], packet->packet.colors, packet->packet.hdr2 * 3);
            offset += packet->packet.hdr2;

            if(packet->dirty)
            {
                dirty = true;
            }
        }

        select_all.hdr2 = (unsigned char)offset;

        if(dirty)
        {
            if(hid_send_feature_report(dev, GET_CHAR_PTR_REF(select_all), sizeof(FeaturePacket_PerLED_761)) < 0)
            {
                flag = false;
            }
            else
            {
                for(unsigned int i = 0; i < NUM_SELECT_ALL_ZONES; i++)
                {
                    GetZonePacket(select_all_zones[i])->dirty = false;
                }
            }
        }

        if(data->jaf.dirty)
        {
            if(hid_send_feature_report(dev, GET_CHAR_PTR_REF(data->jaf.packet), sizeof(FeaturePacket_PerLED_761)) < 0)
            {
                flag = false;
            }
            else
            {
                data->jaf.dirty = false;
            }
        }

        return flag;
    }

    /*-----------------------------------------------------*\
    | Only send changed zones on boards with JPIPE1 so     |
    | updating onboard LEDs does not clear the headers.    |
    \*-----------------------------------------------------*/
    for(unsigned int i = 0; i < sizeof(packets) / sizeof(packets[0]); i++)
    {
        FeaturePacket_Zone_761* packet = packets[i];

        if(!HasZone(packet->zone))
        {
            continue;
        }

        if(packet->packet.hdr2 == 0)
        {
            continue;
        }

        if((packet->zone == MSI_ZONE_J_PIPE_1) && (numof_pipe1_leds == 0))
        {
            continue;
        }

        if((numof_pipe1_leds > 0) && !packet->dirty)
        {
            continue;
        }

        if(hid_send_feature_report(dev, GET_CHAR_PTR_REF(packet->packet), sizeof(FeaturePacket_PerLED_761)) < 0)
        {
            flag = false;
        }
        else
        {
            packet->dirty = false;
        }
    }

    return flag;
}

void MSIMotherboard761Controller::SetZoneColor
    (
    MSI_ZONE        zone,
    unsigned char   red1,
    unsigned char   grn1,
    unsigned char   blu1,
    unsigned char   red2,
    unsigned char   grn2,
    unsigned char   blu2
    )
{
    int idx = get_zone_setup_index(zone);
    if(idx >= 0 && setup_data)
    {
        setup_data[ARRAY_ROW_RAW(idx, 2)] = red1;
        setup_data[ARRAY_ROW_RAW(idx, 3)] = grn1;
        setup_data[ARRAY_ROW_RAW(idx, 4)] = blu1;
        setup_data[ARRAY_ROW_RAW(idx, 5)] = red2;
        setup_data[ARRAY_ROW_RAW(idx, 6)] = grn2;
        setup_data[ARRAY_ROW_RAW(idx, 7)] = blu2;
        setup_dirty = true;
        MarkPortPending(zone);
    }

    for(std::size_t i = 0; i < zone_configs.size(); i++)
    {
        if(zone_configs[i].msi_zone == zone)
        {
            zone_configs[i].zone_data->color.R = red1;
            zone_configs[i].zone_data->color.G = grn1;
            zone_configs[i].zone_data->color.B = blu1;
            zone_configs[i].zone_data->color2.R = red2;
            zone_configs[i].zone_data->color2.G = grn2;
            zone_configs[i].zone_data->color2.B = blu2;
        }
    }
}

void MSIMotherboard761Controller::SetZoneColors
    (
    MSI_ZONE                    zone,
    const std::vector<Color>&   colors
    )
{
    int idx = get_zone_setup_index(zone);
    if(idx < 0 || !setup_data || colors.empty())
    {
        return;
    }

    std::size_t count = (colors.size() < 4) ? colors.size() : 4;

    for(std::size_t c = 0; c < 4; c++)
    {
        const Color& col = (c < count) ? colors[c] : colors[count - 1];
        setup_data[ARRAY_ROW_RAW(idx, 2 + c * 3 + 0)] = col.R;
        setup_data[ARRAY_ROW_RAW(idx, 2 + c * 3 + 1)] = col.G;
        setup_data[ARRAY_ROW_RAW(idx, 2 + c * 3 + 2)] = col.B;
    }

    setup_data[ARRAY_ROW_RAW(idx, 14)] = (unsigned char)((count - 1) & 0x03);
    setup_dirty = true;
    MarkPortPending(zone);

    const Color& c1 = colors[0];
    const Color& c2 = (count > 1) ? colors[1] : colors[0];

    for(std::size_t i = 0; i < zone_configs.size(); i++)
    {
        if(zone_configs[i].msi_zone == zone)
        {
            zone_configs[i].zone_data->color  = c1;
            zone_configs[i].zone_data->color2 = c2;
        }
    }
}

void set_data_color(FeaturePacket_Zone_761 * packet, std::size_t index, unsigned char color_val)
{
    if(packet == nullptr)
    {
        return;
    }
    packet->packet.colors[index] = color_val;
}

void MSIMotherboard761Controller::SetLedColor
    (
    MSI_ZONE        zone,
    std::size_t     index,
    unsigned char   red,
    unsigned char   grn,
    unsigned char   blu
    )
{
    FeaturePacket_Zone_761 * ptr = nullptr;
    switch(zone)
    {
    case MSI_ZONE_JAF:
        ptr = &data->jaf;
        break;
    case MSI_ZONE_JARGB_1:
        ptr = &data->jargb1;
        break;
    case MSI_ZONE_JARGB_2:
        ptr = &data->jargb2;
        break;
    case MSI_ZONE_JARGB_3:
        ptr = &data->jargb3;
        break;
    case MSI_ZONE_J_PIPE_1:
        ptr = &data->jpipe1;
        break;
    case MSI_ZONE_J_PIPE_3:
        ptr = &data->jpipe3;
        break;
    case MSI_ZONE_J_RGB_1:
        ptr = &data->jrgb1;
        break;
    default:
        break;
    }

    std::size_t candidate_index = (index * 3);

    if((ptr != nullptr) && (index < GetMaxDirectLeds(zone)))
    {
        set_data_color(ptr, candidate_index,     red);
        set_data_color(ptr, candidate_index + 1, grn);
        set_data_color(ptr, candidate_index + 2, blu);
        ptr->dirty = true;
        MarkPortPending(zone);
    }
}

ZoneData *MSIMotherboard761Controller::GetZoneData
    (
    FeaturePacket_761&  /*data_packet*/,
    MSI_ZONE            zone
    )
{
    for(std::size_t i = 0; i < zone_configs.size(); i++)
    {
        if(zone_configs[i].msi_zone == zone)
        {
            return zone_configs[i].zone_data;
        }
    }

    return nullptr;
}

Color *MSIMotherboard761Controller::GetPerLedZoneData
    (
    MSI_ZONE  zone
    )
{
    return &(GetZoneData(*data, zone)->color);
}

RainbowZoneData *MSIMotherboard761Controller::GetRainbowZoneData
    (
    MSI_ZONE /*zone*/
    )
{
    return nullptr;
}

bool MSIMotherboard761Controller::ReadFwVersion()
{
    return true;
}
void MSIMotherboard761Controller::ReadName()
{
    wchar_t tname[256];

    /*-----------------------------------------------------*\
    | Get the manufacturer string from HID                  |
    \*-----------------------------------------------------*/
    hid_get_manufacturer_string(dev, tname, 256);

    /*-----------------------------------------------------*\
    | Convert to std::string                                |
    \*-----------------------------------------------------*/
    name = StringUtils::wstring_to_string(tname);

    /*-----------------------------------------------------*\
    | Get the product string from HID                       |
    \*-----------------------------------------------------*/
    hid_get_product_string(dev, tname, 256);

    /*-----------------------------------------------------*\
    | Append the product string to the manufacturer string  |
    \*-----------------------------------------------------*/
    name.append(" ").append(StringUtils::wstring_to_string(tname));
}

MSI_MODE MSIMotherboard761Controller::GetMode()
{
    return direct_mode ? MSI_MODE_DIRECT_DUMMY : current_mode;
}

void MSIMotherboard761Controller::GetMode
    (
    MSI_ZONE            zone,
    MSI_MODE &          mode,
    MSI_SPEED &         speed,
    MSI_BRIGHTNESS &    brightness,
    bool &              rainbow_color,
    unsigned int &      color
    )
{
    /*-----------------------------------------------------*\
    | Get data for given zone                               |
    \*-----------------------------------------------------*/
    ZoneData *zone_data = GetZoneData(*data, zone);

    /*-----------------------------------------------------*\
    | Return if zone is invalid                             |
    \*-----------------------------------------------------*/
    if(!zone_data)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Update pointers with data                             |
    \*-----------------------------------------------------*/
    // Actual support of non direct modes needs to be further investigated
    mode            = (MSI_MODE)zone_data->effect;
    speed           = (MSI_SPEED)(zone_data->speedAndBrightnessFlags & 0x03);
    brightness      = (MSI_BRIGHTNESS)((zone_data->speedAndBrightnessFlags >> 2) & 0x1F);
    rainbow_color   = (zone_data->colorFlags & 0x80) == 0 ? true : false;
    color           = ToRGBColor(zone_data->color.R, zone_data->color.G, zone_data->color.B);
}

void MSIMotherboard761Controller::SetZoneLEDCount
    (
    MSI_ZONE        zone,
    unsigned char   led_num
    )
{
    FeaturePacket_Zone_761* packet = nullptr;

    if(!dev)
    {
        return;
    }

    switch(zone)
    {
        case MSI_ZONE_JAF:
            packet = &data->jaf;
            break;
        case MSI_ZONE_JARGB_1:
            packet = &data->jargb1;
            break;
        case MSI_ZONE_JARGB_2:
            packet = &data->jargb2;
            break;
        case MSI_ZONE_JARGB_3:
            packet = &data->jargb3;
            break;
        case MSI_ZONE_J_RGB_1:
            packet = &data->jrgb1;
            break;
        default:
            return;
    }

    /*-----------------------------------------------------*\
    | LED count is the last byte of the zone's config row   |
    \*-----------------------------------------------------*/
    if(setup_data[ARRAY_ROW(zone, 16)] != led_num)
    {
        setup_data[ARRAY_ROW(zone, 16)] = led_num;
        setup_dirty                     = true;
    }

    packet->packet.hdr2 = led_num;

    UpdateSelectAll();
}

void MSIMotherboard761Controller::SendConfiguration()
{
    if(!dev || !setup_dirty)
    {
        return;
    }

    /*-----------------------------------------------------*\
    | Stays dirty on failure so the next update tries again |
    \*-----------------------------------------------------*/
    if(hid_send_feature_report(dev, setup_data, SETUP_ARRAY_SIZE) < 0)
    {
        LOG_ERROR("[%s]: failed to send configuration", name.c_str());
        return;
    }

    setup_dirty = false;
}

FeaturePacket_Zone_761* MSIMotherboard761Controller::GetZonePacket
    (
    MSI_ZONE zone
    )
{
    switch(zone)
    {
        case MSI_ZONE_JAF:
            return &data->jaf;
        case MSI_ZONE_JARGB_1:
            return &data->jargb1;
        case MSI_ZONE_JARGB_2:
            return &data->jargb2;
        case MSI_ZONE_JARGB_3:
            return &data->jargb3;
        case MSI_ZONE_J_PIPE_1:
            return &data->jpipe1;
        case MSI_ZONE_J_PIPE_3:
            return &data->jpipe3;
        case MSI_ZONE_J_RGB_1:
            return &data->jrgb1;
        default:
            return nullptr;
    }
}

void MSIMotherboard761Controller::UpdateSelectAll()
{
    unsigned int    num_leds    = 0;
    bool            active;

    if(!dev)
    {
        return;
    }

    for(unsigned int i = 0; i < NUM_SELECT_ALL_ZONES; i++)
    {
        num_leds += GetZonePacket(select_all_zones[i])->packet.hdr2;
    }

    /*-----------------------------------------------------*\
    | Fall back to one report per zone if the zones do not  |
    | fit in a single report                                |
    \*-----------------------------------------------------*/
    active = (per_led_mode == DIRECT_MODE_SELECT_ALL) && (num_leds <= (NUM_LEDS_761 / 3));

    /*-----------------------------------------------------*\
    | JPIPE1 always uses the select all area, so only the   |
    | other zones are switched.  Hardware modes keep their  |
    | own options in this byte.                             |
    \*-----------------------------------------------------*/
    for(std::size_t i = 0; direct_mode && (i < supported_zones->size()); i++)
    {
        MSI_ZONE zone = (*supported_zones)[i];

        if(IS_JARGB(zone) || (zone == MSI_ZONE_J_PIPE_3))
        {
            unsigned char option = active ? 0x95 : 0x15;

            if(setup_data[ARRAY_ROW(zone, 15)] != option)
            {
                setup_data[ARRAY_ROW(zone, 15)] = option;
                setup_dirty                     = true;
            }
        }
    }

    if(active != select_all_active)
    {
        select_all_active = active;

        for(unsigned int i = 0; i < NUM_SELECT_ALL_ZONES; i++)
        {
            GetZonePacket(select_all_zones[i])->dirty = true;
        }
    }
}

void MSIMotherboard761Controller::SetDirectMode
    (
    bool mode
    )
{
    bool was_direct = direct_mode;
    direct_mode     = mode;

    if(mode)
    {
        current_mode = MSI_MODE_DIRECT_DUMMY;
    }

    if(mode && !was_direct && setup_data && supported_zones)
    {
        for(std::size_t i = 0; i < supported_zones->size(); i++)
        {
            MSI_ZONE zone = (*supported_zones)[i];
            int idx = get_zone_setup_index(zone);
            if(idx >= 0)
            {
                setup_data[ARRAY_ROW_RAW(idx, 1)]  = 0x09;
                setup_data[ARRAY_ROW_RAW(idx, 14)] = 0x03;
                setup_data[ARRAY_ROW_RAW(idx, 15)] = get_direct_mode_option(zone);
            }
        }
        UpdateSelectAll();
        setup_data[SETUP_ARRAY_SIZE - 1] = 0x00;
        setup_dirty = true;
        SendConfiguration();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    SelectPerLedProtocol();
}

bool MSIMotherboard761Controller::IsDirectModeActive()
{
    return direct_mode;
}

size_t MSIMotherboard761Controller::GetMaxDirectLeds
    (
    MSI_ZONE zone
    )
{
    switch(zone)
    {
        case MSI_ZONE_JAF:
        case MSI_ZONE_JARGB_1:
        case MSI_ZONE_JARGB_2:
        case MSI_ZONE_JARGB_3:
            return 240;
            break;
        case MSI_ZONE_J_PIPE_1:
            return numof_pipe1_leds;
            break;
        case MSI_ZONE_J_PIPE_3:
            return numof_pipe3_leds;
            break;
        default:
            return 1;
    }
}

void MSIMotherboard761Controller::SelectPerLedProtocol()
{
    return;
}
