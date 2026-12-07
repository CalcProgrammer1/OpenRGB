/*---------------------------------------------------------*\
| RGBController_MSIMysticLightSMBus.cpp                     |
|                                                           |
|   RGBController for MSI Mystic Light SMBus                |
|                                                           |
|   MegaBytesMe                                 19 Nov 2026 |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBController_MSIMysticLightSMBus.h"

/**------------------------------------------------------------------*\
    @name MSI Mystic Light SMBus
    @category Motherboard
    @type SMBus
    @save :x:
    @direct :white_check_mark:
    @effects :white_check_mark:
    @detectors DetectMSIMysticLightSMBusControllers
    @comment Onboard lighting, JRGB1, and JRAINBOW1 on the MSI X470 Gaming Pro Carbon (MS-7B78).
\*-------------------------------------------------------------------*/

struct msi_mystic_light_zone
{
    const char* name;
    unsigned short mask;
};

static const msi_mystic_light_zone zone_layout[] =
{
    { "I/O Cover",      0x0400 },
    { "Mystic Light 1", 0x0002 },
    { "Mystic Light 2", 0x0004 },
    { "Mystic Light 3", 0x0008 },
    { "Mystic Light 4", 0x0010 },
    { "Logo 1",         0x0020 },
    { "Logo 2",         0x0040 },
    { "JRGB1",          0x0001 },
};

#define MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT   (sizeof(zone_layout) / sizeof(zone_layout[0]))
#define MSI_MYSTIC_LIGHT_JRAINBOW_ZONE       MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT

RGBController_MSIMysticLightSMBus::RGBController_MSIMysticLightSMBus(i2c_smbus_interface* bus)
{
    controller  = new MSIMysticLightSMBusController(bus);
    name        = "MSI X470 Gaming Pro Carbon";
    vendor      = "MSI";
    type        = DEVICE_TYPE_MOTHERBOARD;
    description = "MSI Mystic Light SMBus";
    location    = controller->GetDeviceLocation();

    mode Direct;
    Direct.name       = "Direct";
    Direct.value      = MSI_MYSTIC_LIGHT_EFFECT_DIRECT;
    Direct.flags      = MODE_FLAG_HAS_PER_LED_COLOR;
    Direct.color_mode = MODE_COLORS_PER_LED;
    modes.push_back(Direct);

    mode Off;
    Off.name       = "Off";
    Off.value      = MSI_MYSTIC_LIGHT_EFFECT_OFF;
    Off.flags      = 0;
    Off.color_mode = MODE_COLORS_NONE;
    modes.push_back(Off);

    mode Breathing;
    Breathing.name       = "Breathing";
    Breathing.value      = MSI_MYSTIC_LIGHT_EFFECT_BREATHING;
    Breathing.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    Breathing.color_mode = MODE_COLORS_MODE_SPECIFIC;
    Breathing.colors_min = 1;
    Breathing.colors_max = 1;
    Breathing.colors.push_back(ToRGBColor(255, 255, 255));
    modes.push_back(Breathing);

    mode Flashing;
    Flashing.name       = "Flashing";
    Flashing.value      = MSI_MYSTIC_LIGHT_EFFECT_FLASHING;
    Flashing.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    Flashing.color_mode = MODE_COLORS_MODE_SPECIFIC;
    Flashing.colors_min = 1;
    Flashing.colors_max = 1;
    Flashing.colors.push_back(ToRGBColor(255, 255, 255));
    modes.push_back(Flashing);

    mode DoubleFlashing;
    DoubleFlashing.name       = "Double Flashing";
    DoubleFlashing.value      = MSI_MYSTIC_LIGHT_EFFECT_DOUBLE_FLASHING;
    DoubleFlashing.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    DoubleFlashing.color_mode = MODE_COLORS_MODE_SPECIFIC;
    DoubleFlashing.colors_min = 1;
    DoubleFlashing.colors_max = 1;
    DoubleFlashing.colors.push_back(ToRGBColor(255, 255, 255));
    modes.push_back(DoubleFlashing);

    mode Marquee;
    Marquee.name       = "Marquee";
    Marquee.value      = MSI_MYSTIC_LIGHT_EFFECT_MARQUEE;
    Marquee.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    Marquee.color_mode = MODE_COLORS_MODE_SPECIFIC;
    Marquee.colors_min = 1;
    Marquee.colors_max = 1;
    Marquee.colors.push_back(ToRGBColor(255, 255, 255));
    modes.push_back(Marquee);

    mode Meteor;
    Meteor.name       = "Meteor";
    Meteor.value      = MSI_MYSTIC_LIGHT_EFFECT_METEOR;
    Meteor.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    Meteor.color_mode = MODE_COLORS_MODE_SPECIFIC;
    Meteor.colors_min = 1;
    Meteor.colors_max = 1;
    Meteor.colors.push_back(ToRGBColor(255, 255, 255));
    modes.push_back(Meteor);

    mode Stack;
    Stack.name       = "Stack";
    Stack.value      = MSI_MYSTIC_LIGHT_EFFECT_STACK;
    Stack.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    Stack.color_mode = MODE_COLORS_MODE_SPECIFIC;
    Stack.colors_min = 1;
    Stack.colors_max = 1;
    Stack.colors.push_back(ToRGBColor(255, 255, 255));
    modes.push_back(Stack);

    mode Rainbow;
    Rainbow.name       = "Rainbow";
    Rainbow.value      = MSI_MYSTIC_LIGHT_EFFECT_RAINBOW;
    Rainbow.flags      = 0;
    Rainbow.color_mode = MODE_COLORS_NONE;
    modes.push_back(Rainbow);

    mode Lightning;
    Lightning.name       = "Lightning";
    Lightning.value      = MSI_MYSTIC_LIGHT_EFFECT_LIGHTNING;
    Lightning.flags      = 0;
    Lightning.color_mode = MODE_COLORS_NONE;
    modes.push_back(Lightning);

    mode Default;
    Default.name       = "Default";
    Default.value      = MSI_MYSTIC_LIGHT_EFFECT_DEFAULT;
    Default.flags      = 0;
    Default.color_mode = MODE_COLORS_NONE;
    modes.push_back(Default);

    SetupZones();
    SetupModes();
}

RGBController_MSIMysticLightSMBus::~RGBController_MSIMysticLightSMBus()
{
    Shutdown();
    delete controller;
}

void RGBController_MSIMysticLightSMBus::SetupZones()
{
    for(unsigned int zone_idx = 0; zone_idx < MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT; zone_idx++)
    {
        zone rgb_zone;
        rgb_zone.name       = zone_layout[zone_idx].name;
        rgb_zone.type       = ZONE_TYPE_SINGLE;
        rgb_zone.leds_min   = 1;
        rgb_zone.leds_max   = 1;
        rgb_zone.leds_count = 1;
        zones.push_back(rgb_zone);

        led rgb_led;
        rgb_led.name = zone_layout[zone_idx].name;
        leds.push_back(rgb_led);
    }

    /*-----------------------------------------------------*\
    | The digital header has its own modes and contributes  |
    | no analog color entries.                              |
    \*-----------------------------------------------------*/
    zone jrainbow;
    jrainbow.name = "JRAINBOW1";
    jrainbow.type = ZONE_TYPE_SINGLE;
    zones.push_back(jrainbow);

    SetupColors();
}

void RGBController_MSIMysticLightSMBus::SetupModes()
{
    for(unsigned int zone_idx = 0; zone_idx < MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT; zone_idx++)
    {
        mode ZoneDirect;
        ZoneDirect.name       = "Direct";
        ZoneDirect.value      = MSI_MYSTIC_LIGHT_EFFECT_DIRECT;
        ZoneDirect.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
        ZoneDirect.color_mode = MODE_COLORS_MODE_SPECIFIC;
        ZoneDirect.colors_min = 1;
        ZoneDirect.colors_max = 1;
        ZoneDirect.colors.push_back(ToRGBColor(255, 255, 255));
        zones[zone_idx].modes.push_back(ZoneDirect);

        mode ZoneOff;
        ZoneOff.name       = "Off";
        ZoneOff.value      = MSI_MYSTIC_LIGHT_EFFECT_OFF;
        ZoneOff.flags      = 0;
        ZoneOff.color_mode = MODE_COLORS_NONE;
        zones[zone_idx].modes.push_back(ZoneOff);

        mode ZoneBreathing;
        ZoneBreathing.name       = "Breathing";
        ZoneBreathing.value      = MSI_MYSTIC_LIGHT_EFFECT_BREATHING;
        ZoneBreathing.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
        ZoneBreathing.color_mode = MODE_COLORS_MODE_SPECIFIC;
        ZoneBreathing.colors_min = 1;
        ZoneBreathing.colors_max = 1;
        ZoneBreathing.colors.push_back(ToRGBColor(255, 255, 255));
        zones[zone_idx].modes.push_back(ZoneBreathing);

        mode ZoneFlashing;
        ZoneFlashing.name       = "Flashing";
        ZoneFlashing.value      = MSI_MYSTIC_LIGHT_EFFECT_FLASHING;
        ZoneFlashing.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
        ZoneFlashing.color_mode = MODE_COLORS_MODE_SPECIFIC;
        ZoneFlashing.colors_min = 1;
        ZoneFlashing.colors_max = 1;
        ZoneFlashing.colors.push_back(ToRGBColor(255, 255, 255));
        zones[zone_idx].modes.push_back(ZoneFlashing);

        mode ZoneDoubleFlashing;
        ZoneDoubleFlashing.name       = "Double Flashing";
        ZoneDoubleFlashing.value      = MSI_MYSTIC_LIGHT_EFFECT_DOUBLE_FLASHING;
        ZoneDoubleFlashing.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
        ZoneDoubleFlashing.color_mode = MODE_COLORS_MODE_SPECIFIC;
        ZoneDoubleFlashing.colors_min = 1;
        ZoneDoubleFlashing.colors_max = 1;
        ZoneDoubleFlashing.colors.push_back(ToRGBColor(255, 255, 255));
        zones[zone_idx].modes.push_back(ZoneDoubleFlashing);

        mode ZoneLightning;
        ZoneLightning.name       = "Lightning";
        ZoneLightning.value      = MSI_MYSTIC_LIGHT_EFFECT_LIGHTNING;
        ZoneLightning.flags      = 0;
        ZoneLightning.color_mode = MODE_COLORS_NONE;
        zones[zone_idx].modes.push_back(ZoneLightning);
    }

    zone& jrainbow = zones[MSI_MYSTIC_LIGHT_JRAINBOW_ZONE];

    mode JRainbowOff;
    JRainbowOff.name       = "Off";
    JRainbowOff.value      = MSI_MYSTIC_LIGHT_JRAINBOW_OFF;
    JRainbowOff.flags      = 0;
    JRainbowOff.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowOff);

    mode JRainbowStatic;
    JRainbowStatic.name       = "Static";
    JRainbowStatic.value      = MSI_MYSTIC_LIGHT_JRAINBOW_STATIC;
    JRainbowStatic.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    JRainbowStatic.color_mode = MODE_COLORS_MODE_SPECIFIC;
    JRainbowStatic.colors_min = 1;
    JRainbowStatic.colors_max = 1;
    JRainbowStatic.colors.push_back(ToRGBColor(255, 255, 255));
    jrainbow.modes.push_back(JRainbowStatic);

    mode JRainbowWave;
    JRainbowWave.name       = "Rainbow Wave";
    JRainbowWave.value      = MSI_MYSTIC_LIGHT_JRAINBOW_RAINBOW_WAVE;
    JRainbowWave.flags      = 0;
    JRainbowWave.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowWave);

    mode JRainbowColorRing;
    JRainbowColorRing.name       = "Color Ring";
    JRainbowColorRing.value      = MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_RING;
    JRainbowColorRing.flags      = 0;
    JRainbowColorRing.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowColorRing);

    mode JRainbowPlanetary;
    JRainbowPlanetary.name       = "Planetary";
    JRainbowPlanetary.value      = MSI_MYSTIC_LIGHT_JRAINBOW_PLANETARY;
    JRainbowPlanetary.flags      = 0;
    JRainbowPlanetary.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowPlanetary);

    mode JRainbowDoubleMeteor;
    JRainbowDoubleMeteor.name       = "Double Meteor";
    JRainbowDoubleMeteor.value      = MSI_MYSTIC_LIGHT_JRAINBOW_DOUBLE_METEOR;
    JRainbowDoubleMeteor.flags      = 0;
    JRainbowDoubleMeteor.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowDoubleMeteor);

    mode JRainbowEnergy;
    JRainbowEnergy.name       = "Energy";
    JRainbowEnergy.value      = MSI_MYSTIC_LIGHT_JRAINBOW_ENERGY;
    JRainbowEnergy.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    JRainbowEnergy.color_mode = MODE_COLORS_MODE_SPECIFIC;
    JRainbowEnergy.colors_min = 1;
    JRainbowEnergy.colors_max = 1;
    JRainbowEnergy.colors.push_back(ToRGBColor(255, 255, 255));
    jrainbow.modes.push_back(JRainbowEnergy);

    mode JRainbowAdagio;
    JRainbowAdagio.name       = "Adagio";
    JRainbowAdagio.value      = MSI_MYSTIC_LIGHT_JRAINBOW_ADAGIO;
    JRainbowAdagio.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    JRainbowAdagio.color_mode = MODE_COLORS_MODE_SPECIFIC;
    JRainbowAdagio.colors_min = 1;
    JRainbowAdagio.colors_max = 1;
    JRainbowAdagio.colors.push_back(ToRGBColor(255, 255, 255));
    jrainbow.modes.push_back(JRainbowAdagio);

    mode JRainbowBlink;
    JRainbowBlink.name       = "Blink";
    JRainbowBlink.value      = MSI_MYSTIC_LIGHT_JRAINBOW_BLINK;
    JRainbowBlink.flags      = 0;
    JRainbowBlink.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowBlink);

    mode JRainbowClock;
    JRainbowClock.name       = "Clock";
    JRainbowClock.value      = MSI_MYSTIC_LIGHT_JRAINBOW_CLOCK;
    JRainbowClock.flags      = 0;
    JRainbowClock.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowClock);

    mode JRainbowColorPulse;
    JRainbowColorPulse.name       = "Color Pulse";
    JRainbowColorPulse.value      = MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_PULSE;
    JRainbowColorPulse.flags      = 0;
    JRainbowColorPulse.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowColorPulse);

    mode JRainbowColorShift;
    JRainbowColorShift.name       = "Color Shift";
    JRainbowColorShift.value      = MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_SHIFT;
    JRainbowColorShift.flags      = 0;
    JRainbowColorShift.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowColorShift);

    mode JRainbowColorWave;
    JRainbowColorWave.name       = "Color Wave";
    JRainbowColorWave.value      = MSI_MYSTIC_LIGHT_JRAINBOW_COLOR_WAVE;
    JRainbowColorWave.flags      = 0;
    JRainbowColorWave.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowColorWave);

    mode JRainbowMarquee;
    JRainbowMarquee.name       = "Marquee";
    JRainbowMarquee.value      = MSI_MYSTIC_LIGHT_JRAINBOW_MARQUEE;
    JRainbowMarquee.flags      = MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    JRainbowMarquee.color_mode = MODE_COLORS_MODE_SPECIFIC;
    JRainbowMarquee.colors_min = 1;
    JRainbowMarquee.colors_max = 1;
    JRainbowMarquee.colors.push_back(ToRGBColor(255, 255, 255));
    jrainbow.modes.push_back(JRainbowMarquee);

    mode JRainbowRainbow;
    JRainbowRainbow.name       = "Rainbow";
    JRainbowRainbow.value      = MSI_MYSTIC_LIGHT_JRAINBOW_RAINBOW;
    JRainbowRainbow.flags      = 0;
    JRainbowRainbow.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowRainbow);

    mode JRainbowVisor;
    JRainbowVisor.name       = "Visor";
    JRainbowVisor.value      = MSI_MYSTIC_LIGHT_JRAINBOW_VISOR;
    JRainbowVisor.flags      = 0;
    JRainbowVisor.color_mode = MODE_COLORS_NONE;
    jrainbow.modes.push_back(JRainbowVisor);
}

bool RGBController_MSIMysticLightSMBus::SetLEDColor(unsigned int led)
{
    RGBColor color = colors[led];

    return(controller->SetZoneColor(zone_layout[led].mask, RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color)));
}

void RGBController_MSIMysticLightSMBus::DeviceUpdateLEDs()
{
    if(modes[active_mode].value != MSI_MYSTIC_LIGHT_EFFECT_DIRECT)
    {
        return;
    }

    for(unsigned int led = 0; led < MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT; led++)
    {
        if(zones[led].active_mode < 0 && !SetLEDColor(led))
        {
            break;
        }
    }
}

void RGBController_MSIMysticLightSMBus::DeviceUpdateZoneLEDs(int zone)
{
    DeviceUpdateSingleLED(zone);
}

void RGBController_MSIMysticLightSMBus::DeviceUpdateSingleLED(int led)
{
    if(modes[active_mode].value == MSI_MYSTIC_LIGHT_EFFECT_DIRECT
    && led >= 0 && (unsigned int)led < MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT && zones[led].active_mode < 0)
    {
        SetLEDColor((unsigned int)led);
    }
}

void RGBController_MSIMysticLightSMBus::DeviceUpdateMode()
{
    const mode& selected = modes[active_mode];
    const auto effect = (msi_mystic_light_effect)selected.value;
    if(effect == MSI_MYSTIC_LIGHT_EFFECT_DIRECT)
    {
        controller->SetEffect(MSI_MYSTIC_LIGHT_EFFECT_OFF, 0, 0, 0);
        DeviceUpdateLEDs();
    }
    else
    {
        RGBColor color = selected.colors.empty() ? 0 : selected.colors[0];
        controller->SetEffect(effect, RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color));
    }

    if(MSIMysticLightSMBusController::IsZoneEffect(effect))
    {
        for(unsigned int zone = 0; zone < MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT; zone++)
        {
            if(zones[zone].active_mode >= 0)
            {
                ApplyAnalogZone(zone);
            }
        }
    }
}

const mode& RGBController_MSIMysticLightSMBus::GetAnalogMode(unsigned int zone) const
{
    return(zones[zone].active_mode < 0 ? modes[active_mode] : zones[zone].modes[zones[zone].active_mode]);
}

void RGBController_MSIMysticLightSMBus::ApplyAnalogZone(unsigned int zone)
{
    const mode& selected = GetAnalogMode(zone);
    const auto effect = (msi_mystic_light_effect)selected.value;
    const RGBColor color = selected.color_mode == MODE_COLORS_PER_LED ? colors[zone] : (selected.colors.empty() ? 0 : selected.colors[0]);
    controller->SetZoneEffect(effect, zone_layout[zone].mask, RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color));
}

void RGBController_MSIMysticLightSMBus::DeviceUpdateZoneMode(int zone)
{
    if(zone < 0 || (unsigned int)zone >= zones.size())
    {
        return;
    }

    if((unsigned int)zone < MSI_MYSTIC_LIGHT_ANALOG_ZONE_COUNT)
    {
        /* The firmware's group effects take precedence over regional modes. */
        if(MSIMysticLightSMBusController::IsZoneEffect((msi_mystic_light_effect)modes[active_mode].value))
        {
            ApplyAnalogZone((unsigned int)zone);
        }
        return;
    }

    if(zones[zone].active_mode < 0)
    {
        return;
    }

    const mode& selected = zones[zone].modes[zones[zone].active_mode];
    if((unsigned int)zone == MSI_MYSTIC_LIGHT_JRAINBOW_ZONE)
    {
        const RGBColor color = selected.colors.empty() ? 0 : selected.colors[0];
        controller->SetJRainbowMode((msi_mystic_light_jrainbow_mode)selected.value, RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color));
    }
}
