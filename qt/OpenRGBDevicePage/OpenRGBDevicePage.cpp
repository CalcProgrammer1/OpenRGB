/*---------------------------------------------------------*\
| OpenRGBDevicePage.cpp                                     |
|                                                           |
|   User interface for OpenRGB device page                  |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <QTimer>

#include "OpenRGBDevicePage.h"
#include "OpenRGBDeviceEditorDialog.h"
#include "OpenRGBZoneEditorDialog.h"
#include "ProfileManager.h"
#include "ResourceManager.h"
#include "SettingsManager.h"
#include "ui_OpenRGBDevicePage.h"

static void OpenRGBDevicePageSettingsManagerCallback(void * this_ptr, unsigned int update_reason)
{
    OpenRGBDevicePage * this_obj = (OpenRGBDevicePage *)this_ptr;

    switch(update_reason)
    {
        case SETTINGSMANAGER_UPDATE_REASON_SETTINGS_UPDATED:
            QMetaObject::invokeMethod(this_obj, "on_SettingsUpdated", Qt::QueuedConnection);
            break;
    }
}

static bool TryGetUniformLEDColor(RGBController* device, unsigned int start_idx, unsigned int count, RGBColor& out_color)
{
    if(count == 0)
    {
        return false;
    }

    bool has_named_leds = false;
    for(unsigned int i = 0; i < count; i++)
    {
        if(!device->GetLEDName(start_idx + i).empty())
        {
            has_named_leds = true;
            break;
        }
    }

    bool     found       = false;
    RGBColor first_color = 0;

    for(unsigned int i = 0; i < count; i++)
    {
        unsigned int idx = start_idx + i;

        if(has_named_leds && device->GetLEDName(idx).empty())
        {
            continue;
        }

        RGBColor led_color = device->GetColor(idx);

        if(!found)
        {
            first_color = led_color;
            found       = true;
        }
        else if(led_color != first_color)
        {
            return false;
        }
    }

    if(found)
    {
        out_color = first_color;
    }

    return found;
}

static void UpdateCallback(void * this_ptr, unsigned int update_reason, void * /*controller_ptr*/)
{
    OpenRGBDevicePage * this_obj = (OpenRGBDevicePage *)this_ptr;

    QMetaObject::invokeMethod(this_obj, "UpdateInterface", Qt::QueuedConnection, Q_ARG(unsigned int, update_reason));
}

OpenRGBDevicePage::OpenRGBDevicePage(RGBController *dev, QWidget *parent) :
    QFrame(parent),
    ui(new Ui::OpenRGBDevicePage)
{
    ui->setupUi(this);

    /*-----------------------------------------------------*\
    | Store device pointer                                  |
    \*-----------------------------------------------------*/
    device = dev;

    /*-----------------------------------------------------*\
    | Register update callback with the device              |
    \*-----------------------------------------------------*/
    device->RegisterUpdateCallback(UpdateCallback, this);

    /*-----------------------------------------------------*\
    | Register settings manager callbacks                   |
    \*-----------------------------------------------------*/
    ResourceManager::get()->GetSettingsManager()->RegisterSettingsManagerCallback(OpenRGBDevicePageSettingsManagerCallback, this);

    /*-----------------------------------------------------*\
    | Set up the device view                                |
    \*-----------------------------------------------------*/
    connect(ui->DeviceViewBox, &DeviceView::selectionChanged, this, &OpenRGBDevicePage::on_DeviceViewBox_selectionChanged);

    /*-----------------------------------------------------*\
    | Initialize Settings                                   |
    \*-----------------------------------------------------*/
    on_SettingsUpdated();

    /*-----------------------------------------------------*\
    | Initialize Device View                                |
    \*-----------------------------------------------------*/
    ui->DeviceViewBox->SetController(device);
    ui->DeviceViewBoxFrame->hide();

    /*-----------------------------------------------------*\
    | Update zone list                                      |
    \*-----------------------------------------------------*/
    UpdateZoneList();

    /*-----------------------------------------------------*\
    | Update mode list                                      |
    \*-----------------------------------------------------*/
    UpdateModeList();

    /*-----------------------------------------------------*\
    | Update mode user interface elements                   |
    \*-----------------------------------------------------*/
    UpdateModeUi();

    /*-----------------------------------------------------*\
    | Update LED list                                       |
    \*-----------------------------------------------------*/
    UpdateLEDList();

    /*-----------------------------------------------------*\
    | Update LED UI                                         |
    \*-----------------------------------------------------*/
    UpdateLEDUi();
}

OpenRGBDevicePage::~OpenRGBDevicePage()
{
    /*-----------------------------------------------------*\
    | Unregister update callback from the controller. The   |
    | controller always outlives its device page in every   |
    | teardown path (rescan, unplug, app exit), so the      |
    | pointer is valid here. The old list-membership guard  |
    | skipped this during rescan because the controller was |
    | already removed from the list but not yet deleted,    |
    | leaving a dangling callback that a running effect     |
    | could invoke. UnregisterUpdateCallback waits for any  |
    | in-flight SignalUpdate before returning, so no call   |
    | can invoke this page after it is freed.               |
    \*-----------------------------------------------------*/
    device->UnregisterUpdateCallback(this);

    /*-----------------------------------------------------*\
    | Unregister settings manager callbacks                 |
    \*-----------------------------------------------------*/
    ResourceManager::get()->GetSettingsManager()->UnregisterSettingsManagerCallback(OpenRGBDevicePageSettingsManagerCallback, this);

    delete ui;
}

/*---------------------------------------------------------*\
| Device Functions                                          |
\*---------------------------------------------------------*/
RGBController* OpenRGBDevicePage::GetController()
{
    return(device);
}

void OpenRGBDevicePage::SetCustomMode(unsigned char red, unsigned char green, unsigned char blue)
{
    /*-----------------------------------------------------*\
    | Set the selected mode to the custom mode and update UI|
    \*-----------------------------------------------------*/
    device->SetCustomMode();
    UpdateModeList();
    UpdateModeUi();

    /*-----------------------------------------------------*\
    | Set the color boxes                                   |
    \*-----------------------------------------------------*/
    RGBColor color = ToRGBColor(red, green, blue);
    current_color.setRgb(red, green, blue);
    UpdateColorUi();

    /*-----------------------------------------------------*\
    | Set colors for the active mode                        |
    \*-----------------------------------------------------*/
    switch(device->GetModeColorMode(device->GetActiveMode()))
    {
        case MODE_COLORS_PER_LED:
        {
            device->SetAllColors(color);
        }
        break;

        case MODE_COLORS_MODE_SPECIFIC:
        {
            for(std::size_t i = 0; i < device->GetModeColorsCount(device->GetActiveMode()); i++)
            {
                device->SetModeColor(device->GetActiveMode(), (unsigned int)i, color);
            }
            break;
        }
    }

    /*-----------------------------------------------------*\
    | Apply mode and colors                                 |
    \*-----------------------------------------------------*/
    UpdateMode();
}

/*---------------------------------------------------------*\
| Device View Functions                                     |
\*---------------------------------------------------------*/
void OpenRGBDevicePage::HideDeviceView()
{
    /*-----------------------------------------------------*\
    | Set device view showing flag to False                 |
    \*-----------------------------------------------------*/
    DeviceViewShowing = false;

    /*-----------------------------------------------------*\
    | Hide device view                                      |
    \*-----------------------------------------------------*/
    ui->DeviceViewBoxFrame->hide();
}

void OpenRGBDevicePage::ShowDeviceView()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    /*-----------------------------------------------------*\
    | Set device view showing flag to True                  |
    \*-----------------------------------------------------*/
    DeviceViewShowing = true;

    /*-----------------------------------------------------*\
    | Only show device view if active mode is Per-LED and   |
    | device contains at least one LED                      |
    \*-----------------------------------------------------*/
    if(device->GetLEDCount() > 0)
    {
        if(selected_zone_mode && (selected_mode >= 0))
        {
            if(device->GetZoneModeFlags(selected_zone, selected_mode) & MODE_FLAG_HAS_PER_LED_COLOR)
            {
                ui->DeviceViewBoxFrame->show();
            }
        }
        else if(selected_zone_mode)
        {
            if(device->GetModeFlags(device->GetActiveMode()) & MODE_FLAG_HAS_PER_LED_COLOR)
            {
                ui->DeviceViewBoxFrame->show();
            }
        }
        else
        {
            if(device->GetModeFlags(selected_mode) & MODE_FLAG_HAS_PER_LED_COLOR)
            {
                ui->DeviceViewBoxFrame->show();
            }
        }
    }
}

/*---------------------------------------------------------*\
| UI Update Functions                                       |
\*---------------------------------------------------------*/
void OpenRGBDevicePage::UpdateColor()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    /*-----------------------------------------------------*\
    | Get color mode of selected mode                       |
    \*-----------------------------------------------------*/
    unsigned int    color_mode;

    if(selected_zone_mode && (selected_mode >= 0))
    {
        color_mode = device->GetZoneModeColorMode(selected_zone, selected_mode);
    }
    else if(selected_zone_mode)
    {
        color_mode = device->GetModeColorMode(device->GetActiveMode());
    }
    else
    {
        color_mode = device->GetModeColorMode(selected_mode);
    }

    /*-----------------------------------------------------*\
    | OpenRGB's RGBColor is stored differently than Qt's    |
    | qrgb type, so casting between them doesn't work       |
    \*-----------------------------------------------------*/
    RGBColor rgb_color = ToRGBColor(current_color.red(), current_color.green(), current_color.blue());

    switch(color_mode)
    {
        case MODE_COLORS_PER_LED:
            ui->DeviceViewBox->SetSelectionColor(rgb_color);
            break;

        case MODE_COLORS_MODE_SPECIFIC:
            {
                unsigned int index = ui->LEDBox->currentIndex();

                if(selected_zone_mode && (selected_mode >= 0))
                {
                    device->SetZoneModeColor(selected_zone, selected_mode, index, rgb_color);
                    device->UpdateZoneMode(selected_zone);
                }
                else if(selected_zone_mode)
                {
                    device->SetModeColor(device->GetActiveMode(), index, rgb_color);
                    device->UpdateMode();
                }
                else
                {
                    device->SetModeColor(selected_mode, index, rgb_color);
                    device->UpdateMode();
                }
            }
            break;
    }
}

void OpenRGBDevicePage::UpdateColorUi()
{
    /*-----------------------------------------------------*\
    | Update colorwheel                                     |
    \*-----------------------------------------------------*/
    ui->ColorWheelBox->blockSignals(true);
    ui->ColorWheelBox->setColor(current_color);
    ui->ColorWheelBox->blockSignals(false);

    /*-----------------------------------------------------*\
    | Update RGB spinboxes                                  |
    \*-----------------------------------------------------*/
    ui->RedSpinBox->blockSignals(true);
    ui->RedSpinBox->setValue(current_color.red());
    ui->RedSpinBox->blockSignals(false);

    ui->GreenSpinBox->blockSignals(true);
    ui->GreenSpinBox->setValue(current_color.green());
    ui->GreenSpinBox->blockSignals(false);

    ui->BlueSpinBox->blockSignals(true);
    ui->BlueSpinBox->setValue(current_color.blue());
    ui->BlueSpinBox->blockSignals(false);

    /*-----------------------------------------------------*\
    | Update HSV spinboxes                                  |
    \*-----------------------------------------------------*/
    ui->HueSpinBox->blockSignals(true);
    ui->HueSpinBox->setValue(current_color.hue());
    ui->HueSpinBox->blockSignals(false);

    ui->SatSpinBox->blockSignals(true);
    ui->SatSpinBox->setValue(current_color.saturation());
    ui->SatSpinBox->blockSignals(false);

    ui->ValSpinBox->blockSignals(true);
    ui->ValSpinBox->setValue(current_color.value());
    ui->ValSpinBox->blockSignals(false);

    /*-----------------------------------------------------*\
    | Update Hex edit box                                   |
    \*-----------------------------------------------------*/
    if(UpdateHex)
    {
        RGBColor color = (0x00FFFFFF & current_color.rgb());

        /*-------------------------------------------------*\
        | If the hex format is BGR, swap R and B before     |
        | displaying as hex                                 |
        \*-------------------------------------------------*/
        if(!HexFormatRGB)
        {
            color = RGBGetRValue(color) << 16
                    | RGBGetGValue(color) << 8
                    | RGBGetBValue(color);
        }

        ui->HexLineEdit->blockSignals(true);
        ui->HexLineEdit->setText(QString().asprintf("%06X", color));
        ui->HexLineEdit->blockSignals(false);
    }
}

void OpenRGBDevicePage::UpdateDevice()
{
    ui->ModeBox->blockSignals(true);
    ui->ModeBox->setCurrentIndex(device->GetActiveMode());
    ui->ModeBox->blockSignals(false);
    UpdateModeUi();
    UpdateMode();
}

void OpenRGBDevicePage::UpdateLEDList()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    /*-----------------------------------------------------*\
    | Update LED list based on active mode's color mode     |
    \*-----------------------------------------------------*/
    unsigned int    color_mode;

    if(selected_zone_mode)
    {
        if(selected_mode >= 0)
        {
            color_mode = device->GetZoneModeColorMode(selected_zone, selected_mode);
        }
        else
        {
            color_mode = device->GetModeColorMode(device->GetActiveMode());
        }
    }
    else
    {
        color_mode = device->GetModeColorMode(selected_mode);
    }

    switch(color_mode)
    {
        case MODE_COLORS_NONE:
        case MODE_COLORS_RANDOM:
        default:
            /*---------------------------------------------*\
            | Update label                                  |
            \*---------------------------------------------*/
            ui->LEDLabel->setText("LED:");

            /*---------------------------------------------*\
            | Disable Select All button                     |
            \*---------------------------------------------*/
            ui->SpinBoxModeColors->setHidden(true);
            ui->SpinBoxModeColors->setEnabled(false);
            ui->SelectAllLEDsButton->setHidden(false);
            ui->SelectAllLEDsButton->setEnabled(false);

            /*---------------------------------------------*\
            | Clear LED box                                 |
            \*---------------------------------------------*/
            ui->LEDBox->blockSignals(true);
            ui->LEDBox->clear();

            /*---------------------------------------------*\
            | Disable LED box                               |
            \*---------------------------------------------*/
            ui->LEDBox->setEnabled(false);
            ui->LEDBox->blockSignals(false);
            break;

        case MODE_COLORS_PER_LED:
            /*---------------------------------------------*\
            | Update label                                  |
            \*---------------------------------------------*/
            ui->LEDLabel->setText("LED:");

            /*---------------------------------------------*\
            | Enable Select All button                      |
            \*---------------------------------------------*/
            ui->SpinBoxModeColors->setHidden(true);
            ui->SpinBoxModeColors->setEnabled(false);
            ui->SelectAllLEDsButton->setHidden(false);
            ui->SelectAllLEDsButton->setEnabled(true);

            /*---------------------------------------------*\
            | Clear LED box                                 |
            \*---------------------------------------------*/
            ui->LEDBox->blockSignals(true);
            ui->LEDBox->clear();

            /*---------------------------------------------*\
            | Clear multiple selected flag                  |
            \*---------------------------------------------*/
            MultipleSelected = false;

            /*---------------------------------------------*\
            | Handle "All Zones" selected condition or      |
            | multiple selection condition                  |
            \*---------------------------------------------*/
            if(selected_all_zones)
            {
                /*-----------------------------------------*\
                | If there are multiple LEDs, add the       |
                | "Entire Device" option to the LED box and |
                | enable it, otherwise there is only one    |
                | LED so disable it                         |
                \*-----------------------------------------*/
                if(device->GetLEDCount() > 1)
                {
                    ui->LEDBox->addItem(tr("Entire Device"));
                    ui->LEDBox->setEnabled(1);
                }
                else
                {
                    ui->LEDBox->setDisabled(1);
                }

                /*-----------------------------------------*\
                | Fill in the LED list with all LEDs in the |
                | device                                    |
                \*-----------------------------------------*/
                for(unsigned int i = 0; i < device->GetLEDCount(); i++)
                {
                    ui->LEDBox->addItem(device->GetLEDDisplayName((unsigned int)i).c_str());
                }

                /*-----------------------------------------*\
                | Enable editing if controller has any      |
                | MANUALLY_CONFIGURABLE flag                |
                \*-----------------------------------------*/
                bool is_editable = false;

                controller_flags flags = device->GetFlags();

                if((flags & CONTROLLER_FLAGS_MANUALLY_CONFIGURABLE) > 0)
                {
                    is_editable = true;
                }

                ui->EditButton->setEnabled(is_editable);
                ui->EditButton->setText(tr("Edit Device"));

                if(!ui->ZoneBox->signalsBlocked())
                {
                    ui->DeviceViewBox->blockSignals(true);
                    ui->DeviceViewBox->ClearSelection();
                    ui->DeviceViewBox->blockSignals(false);
                }
            }

            /*---------------------------------------------*\
            | Handle a zone selected condition              |
            \*---------------------------------------------*/
            else if(selected_zone != -1 && selected_segment == -1)
            {
                unsigned int leds_in_zone = device->GetLEDsInZone(selected_zone);

                /*-----------------------------------------*\
                | If there are multiple LEDs, add the       |
                | "Entire Zone" option to the LED box and   |
                | enable it, otherwise there is only one    |
                | LED so disable it                         |
                \*-----------------------------------------*/
                if(leds_in_zone > 1)
                {
                    ui->LEDBox->addItem(tr("Entire Zone"));
                    ui->LEDBox->setEnabled(1);
                }
                else
                {
                    ui->LEDBox->setDisabled(1);
                }

                /*-----------------------------------------*\
                | Fill in the LED list with all LEDs in the |
                | zone                                      |
                \*-----------------------------------------*/
                for(std::size_t led_idx = 0; led_idx < leds_in_zone; led_idx++)
                {
                    ui->LEDBox->addItem(device->GetLEDName(device->GetZoneStartIndex(selected_zone) + (unsigned int)led_idx).c_str());
                }

                /*-----------------------------------------*\
                | Enable editing if zone has any            |
                | MANUALLY_CONFIGURABLE flag                |
                \*-----------------------------------------*/
                bool zone_is_editable = false;

                zone_flags flags = device->GetZoneFlags(selected_zone);

                if((flags & ZONE_FLAGS_MANUALLY_CONFIGURABLE) > 0)
                {
                    zone_is_editable = true;
                }

                ui->EditButton->setEnabled(zone_is_editable);
                ui->EditButton->setText(tr("Edit Zone"));

                if(!ui->ZoneBox->signalsBlocked())
                {
                    ui->DeviceViewBox->blockSignals(true);
                    ui->DeviceViewBox->SelectZone(selected_zone);
                    ui->DeviceViewBox->blockSignals(false);
                }
            }

            /*---------------------------------------------*\
            | Handle a segment selected condition           |
            \*---------------------------------------------*/
            else if(selected_zone != -1 && selected_segment != -1)
            {
                /*-----------------------------------------*\
                | If there are multiple LEDs, add the       |
                | "Entire Segment" option to the LED box    |
                | and enable it, otherwise there is only    |
                | one LED so disable it                     |
                \*-----------------------------------------*/
                if(device->GetZoneSegmentLEDsCount(selected_zone, selected_segment) > 1)
                {
                    ui->LEDBox->addItem(tr("Entire Segment"));
                    ui->LEDBox->setEnabled(1);
                }
                else
                {
                    ui->LEDBox->setDisabled(1);
                }

                /*-----------------------------------------*\
                | Fill in the LED list with all LEDs in the |
                | segment                                   |
                \*-----------------------------------------*/
                for(std::size_t led_idx = 0; led_idx < device->GetZoneSegmentLEDsCount(selected_zone, selected_segment); led_idx++)
                {
                    ui->LEDBox->addItem(device->GetLEDName(device->GetZoneStartIndex(selected_zone) + device->GetZoneSegmentStartIndex(selected_zone, selected_segment) + (unsigned int)led_idx).c_str());
                }

                /*-----------------------------------------*\
                | Editing is not allowed when a segment is  |
                | selected                                  |
                \*-----------------------------------------*/
                ui->EditButton->setEnabled(false);

                if(!ui->ZoneBox->signalsBlocked())
                {
                    ui->DeviceViewBox->blockSignals(true);
                    ui->DeviceViewBox->SelectSegment(selected_zone, selected_segment);
                    ui->DeviceViewBox->blockSignals(false);
                }
            }

            /*---------------------------------------------*\
            | Enable LED box                                |
            \*---------------------------------------------*/
            ui->LEDBox->setCurrentIndex(0);
            ui->LEDBox->blockSignals(false);
            break;

        case MODE_COLORS_MODE_SPECIFIC:
            {
                /*-----------------------------------------*\
                | Update label                              |
                \*-----------------------------------------*/
                ui->LEDLabel->setText("Color:");

                /*-----------------------------------------*\
                | Get mode colors information               |
                \*-----------------------------------------*/
                unsigned int mode_colors_min;
                unsigned int mode_colors_max;
                unsigned int mode_colors;

                if(selected_zone_mode && (selected_mode >= 0))
                {
                    mode_colors_min = device->GetZoneModeColorsMin(selected_zone, selected_mode);
                    mode_colors_max = device->GetZoneModeColorsMax(selected_zone, selected_mode);
                    mode_colors     = device->GetZoneModeColorsCount(selected_zone, selected_mode);
                }
                else if(selected_zone_mode)
                {
                    mode_colors_min = device->GetModeColorsMin(device->GetActiveMode());
                    mode_colors_max = device->GetModeColorsMax(device->GetActiveMode());
                    mode_colors     = device->GetModeColorsCount(device->GetActiveMode());
                }
                else
                {
                    mode_colors_min = device->GetModeColorsMin(selected_mode);
                    mode_colors_max = device->GetModeColorsMax(selected_mode);
                    mode_colors     = device->GetModeColorsCount(selected_mode);
                }

                ui->SpinBoxModeColors->blockSignals(true);
                ui->SpinBoxModeColors->setMinimum(mode_colors_min);
                ui->SpinBoxModeColors->setMaximum(mode_colors_max);
                ui->SpinBoxModeColors->setValue(mode_colors);
                ui->SpinBoxModeColors->blockSignals(false);

                /*-----------------------------------------*\
                | Swap Select ALl button for Mode Colors    |
                \*-----------------------------------------*/
                ui->SelectAllLEDsButton->setHidden(true);
                ui->SelectAllLEDsButton->setEnabled(false);
                ui->SpinBoxModeColors->setHidden(false);
                ui->SpinBoxModeColors->setEnabled(true);

                /*-----------------------------------------*\
                | Clear LED box                             |
                \*-----------------------------------------*/
                int previous_color_index = ui->LEDBox->currentIndex();

                ui->LEDBox->blockSignals(true);
                ui->LEDBox->clear();

                /*-----------------------------------------*\
                | Add entries for each mode-specific color  |
                \*-----------------------------------------*/
                for(unsigned int i = 0; i < mode_colors; i++)
                {
                    char id_buf[64];

                    snprintf(id_buf, 32, "Mode-Specific Color %u", i);
                    ui->LEDBox->addItem(id_buf);
                }

                /*-----------------------------------------*\
                | Keep the selected color if it is still in |
                | range.  Applying a color signals a mode   |
                | update that rebuilds this box; without    |
                | this the selection would jump back to 0.  |
                \*-----------------------------------------*/
                if((previous_color_index > 0) && (previous_color_index < (int)mode_colors))
                {
                    ui->LEDBox->setCurrentIndex(previous_color_index);
                }
                else
                {
                    ui->LEDBox->setCurrentIndex(0);
                }
                ui->LEDBox->setEnabled(true);
                ui->LEDBox->blockSignals(false);
            }
            break;
    }
}

void OpenRGBDevicePage::UpdateLEDUi()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    /*-----------------------------------------------------*\
    | Read selected LED                                     |
    \*-----------------------------------------------------*/
    int             index = ui->LEDBox->currentIndex();

    /*-----------------------------------------------------*\
    | Process LED UI based on color mode                    |
    \*-----------------------------------------------------*/
    unsigned int    color_mode;

    if(selected_zone_mode)
    {
        if(selected_mode >= 0)
        {
            color_mode = device->GetZoneModeColorMode(selected_zone, selected_mode);
        }
        else
        {
            color_mode = device->GetModeColorMode(device->GetActiveMode());
        }
    }
    else
    {
        color_mode = device->GetModeColorMode(selected_mode);
    }

    switch(color_mode)
    {
        case MODE_COLORS_PER_LED:
            {
                /*-----------------------------------------*\
                | Initialize both selected zone and segment |
                | to -1 to indicate there is no selection   |
                \*-----------------------------------------*/
                bool            selected_all_leds   = false;
                int             selected_led        = -1;

                /*-----------------------------------------*\
                | Update Device View                        |
                \*-----------------------------------------*/
                ui->DeviceViewBox->repaint();

                /*-----------------------------------------*\
                | Handle selection of "Entire Device/Zone/  |
                | Segment" index is selected                |
                |                                           |
                | There should always be an Entire index as |
                | long as the LED box is enabled            |
                \*-----------------------------------------*/
                if(index == 0)
                {
                    selected_all_leds = true;
                }
                /*-----------------------------------------*\
                | Determine selected LED if "Entire Device/ |
                | Zone/Segment" is not selected             |
                \*-----------------------------------------*/
                else
                {
                    selected_led = index - 1;
                }

                /*-----------------------------------------*\
                | Initialize variables                      |
                \*-----------------------------------------*/
                bool        multiple    = ((unsigned int)selected_led == (device->GetLEDCount() + 1));
                RGBColor    color       = 0x00000000;
                bool        updateColor = false;

                /*-----------------------------------------*\
                | If multiple active and selected in the    |
                | box, do nothing                           |
                \*-----------------------------------------*/
                if(MultipleSelected && (ui->LEDBox->currentIndex() == (ui->LEDBox->count() - 1)))
                {
                    break;
                }

                /*-----------------------------------------*\
                | Otherwise, if multiple selection is       |
                | active but no longer selected in the LED  |
                | box, remove the Multiple entry.           |
                \*-----------------------------------------*/
                if(MultipleSelected)
                {
                    ui->LEDBox->removeItem(ui->LEDBox->count() -1);
                }
                MultipleSelected = false;

                /*-----------------------------------------*\
                | Handle "All Zones" selected condition     |
                \*-----------------------------------------*/
                if(selected_all_zones)
                {
                    /*-------------------------------------*\
                    | Handle Entire Device selection        |
                    \*-------------------------------------*/
                    if(selected_all_leds)
                    {
                        if(!ui->LEDBox->signalsBlocked())
                        {
                            ui->DeviceViewBox->blockSignals(true);
                            ui->DeviceViewBox->ClearSelection();
                            ui->DeviceViewBox->blockSignals(false);
                        }

                        if(!multiple && device->GetLEDCount() > 1)
                        {
                            updateColor = TryGetUniformLEDColor(device, 0, device->GetLEDCount(), color);
                        }
                    }

                    /*-------------------------------------*\
                    | Handle single selected LED            |
                    \*-------------------------------------*/
                    if((device->GetLEDCount() == 1 || selected_led != -1) && !multiple)
                    {
                        /*---------------------------------*\
                        | A device with a single LED has no |
                        | "Entire Device" entry, so the     |
                        | first entry is that LED           |
                        \*---------------------------------*/
                        if(selected_led == -1)
                        {
                            selected_led = 0;
                        }

                        /*---------------------------------*\
                        | Get selected LED's current color  |
                        \*---------------------------------*/
                        color = device->GetColor(selected_led);

                        /*---------------------------------*\
                        | Set update color flag             |
                        \*---------------------------------*/
                        updateColor = true;

                        /*---------------------------------*\
                        | Select LED in device view         |
                        \*---------------------------------*/
                        if(!ui->LEDBox->signalsBlocked())
                        {
                            ui->DeviceViewBox->blockSignals(true);
                            ui->DeviceViewBox->SelectLED(selected_led);
                            ui->DeviceViewBox->blockSignals(false);
                        }
                    }
                }
                /*-----------------------------------------*\
                | Handle a zone selected condition          |
                \*-----------------------------------------*/
                else if(selected_zone != -1 && selected_segment == -1)
                {
                    /*-------------------------------------*\
                    | Handle Entire Zone selection          |
                    \*-------------------------------------*/
                    if(selected_all_leds)
                    {
                        if(!ui->LEDBox->signalsBlocked())
                        {
                            ui->DeviceViewBox->blockSignals(true);
                            ui->DeviceViewBox->SelectZone(selected_zone);
                            ui->DeviceViewBox->blockSignals(false);
                        }

                        if(device->GetLEDsInZone(selected_zone) > 1)
                        {
                            updateColor = TryGetUniformLEDColor(device, device->GetZoneStartIndex(selected_zone), device->GetLEDsInZone(selected_zone), color);
                        }
                    }

                    /*-------------------------------------*\
                    | Handle single selected LED            |
                    \*-------------------------------------*/
                    if(device->GetLEDsInZone(selected_zone) == 1 || selected_led != -1)
                    {
                        /*---------------------------------*\
                        | A zone with a single LED has no   |
                        | "Entire Zone" entry, so the first |
                        | entry is that LED                 |
                        \*---------------------------------*/
                        if(selected_led == -1)
                        {
                            selected_led = 0;
                        }

                        if((unsigned int)selected_led < device->GetLEDsInZone(selected_zone))
                        {
                            /*-----------------------------*\
                            | Get selected LED's current    |
                            | color                         |
                            \*-----------------------------*/
                            color = device->GetZoneColor(selected_zone, selected_led);

                            /*-----------------------------*\
                            | Set update color flag         |
                            \*-----------------------------*/
                            updateColor = true;

                            /*-----------------------------*\
                            | Set global index              |
                            \*-----------------------------*/
                            int globalIndex = device->GetZoneStartIndex(selected_zone) + selected_led;

                            /*-----------------------------*\
                            | Select LED in device view     |
                            \*-----------------------------*/
                            if(!ui->LEDBox->signalsBlocked())
                            {
                                ui->DeviceViewBox->blockSignals(true);
                                ui->DeviceViewBox->SelectLED(globalIndex);
                                ui->DeviceViewBox->blockSignals(false);
                            }
                        }
                    }
                }
                /*-----------------------------------------*\
                | Handle a segment selected condition       |
                \*-----------------------------------------*/
                else if(selected_zone != -1 && selected_segment != -1)
                {
                    /*-------------------------------------*\
                    | Handle Entire Zone selection          |
                    \*-------------------------------------*/
                    if(selected_all_leds)
                    {
                        if(!ui->LEDBox->signalsBlocked())
                        {
                            ui->DeviceViewBox->blockSignals(true);
                            ui->DeviceViewBox->SelectSegment(selected_zone, selected_segment);
                            ui->DeviceViewBox->blockSignals(false);
                        }

                        if(device->GetZoneSegmentLEDsCount(selected_zone, selected_segment) > 1)
                        {
                            unsigned int segment_start = device->GetZoneStartIndex(selected_zone) + device->GetZoneSegmentStartIndex(selected_zone, selected_segment);
                            updateColor = TryGetUniformLEDColor(device, segment_start, device->GetZoneSegmentLEDsCount(selected_zone, selected_segment), color);
                        }
                    }

                    /*-------------------------------------*\
                    | Handle single selected LED            |
                    \*-------------------------------------*/
                    if(device->GetZoneSegmentLEDsCount(selected_zone, selected_segment) == 1 || selected_led != -1)
                    {
                        /*---------------------------------*\
                        | A segment with a single LED has   |
                        | no "Entire Segment" entry, so the |
                        | first entry is that LED           |
                        \*---------------------------------*/
                        if(selected_led == -1)
                        {
                            selected_led = 0;
                        }

                        if((unsigned int)selected_led < device->GetZoneSegmentLEDsCount(selected_zone, selected_segment))
                        {
                            /*-----------------------------*\
                            | Get selected LED's current    |
                            | color                         |
                            \*-----------------------------*/
                            color = device->GetZoneColor(selected_zone, (selected_led + device->GetZoneSegmentStartIndex(selected_zone, selected_segment)));

                            /*-----------------------------*\
                            | Set update color flag         |
                            \*-----------------------------*/
                            updateColor = true;

                            /*-----------------------------*\
                            | Set global index              |
                            \*-----------------------------*/
                            int globalIndex = device->GetZoneStartIndex(selected_zone) + selected_led + device->GetZoneSegmentStartIndex(selected_zone, selected_segment);

                            /*-----------------------------*\
                            | Select LED in device view     |
                            \*-----------------------------*/
                            if(!ui->LEDBox->signalsBlocked())
                            {
                                ui->DeviceViewBox->blockSignals(true);
                                ui->DeviceViewBox->SelectLED(globalIndex);
                                ui->DeviceViewBox->blockSignals(false);
                            }
                        }
                    }
                }

                /*-----------------------------------------*\
                | Update color picker with color of         |
                | selected LED                              |
                \*-----------------------------------------*/
                if(updateColor)
                {
                    RGBColor shown_color = ToRGBColor(current_color.red(), current_color.green(), current_color.blue());

                    if(!current_color.isValid() || (color != shown_color))
                    {
                        current_color.setRgb(RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color));

                        UpdateColorUi();
                    }
                }

            }
            break;

        case MODE_COLORS_MODE_SPECIFIC:
            {
                /*-----------------------------------------*\
                | Update color picker with color of         |
                | selected                                  |
                \*-----------------------------------------*/
                RGBColor color;

                if(selected_zone_mode && (selected_mode >= 0))
                {
                    color = device->GetZoneModeColor(selected_zone, selected_mode, index);
                }
                else if(selected_zone_mode)
                {
                    color = device->GetModeColor(device->GetActiveMode(), index);
                }
                else
                {
                    color = device->GetModeColor(selected_mode, index);
                }

                /*-----------------------------------------*\
                | Repaint the picker only when the stored   |
                | color differs from what it already shows. |
                | A self applied color returns as the same  |
                | RGB, and repainting from that round trip  |
                | would drop the hue being edited at a low  |
                | value.  An external mode change brings a  |
                | different color and still updates.        |
                \*-----------------------------------------*/
                RGBColor shown_color = ToRGBColor(current_color.red(), current_color.green(), current_color.blue());

                if(color != shown_color)
                {
                    current_color.setRgb(RGBGetRValue(color), RGBGetGValue(color), RGBGetBValue(color));

                    UpdateColorUi();
                }
            }
            break;
        default:
            current_color.setRgb(0, 0, 0);
            UpdateColorUi();
            break;

    }
}

void OpenRGBDevicePage::UpdateMode()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    if(selected_zone_mode && selected_mode < 0)
    {
        device->SetZoneActiveMode(selected_zone, -1);
    }
    else if(selected_mode >= 0)
    {
        int  current_speed          = 0;
        int  current_brightness     = 0;
        bool current_per_led        = ui->PerLEDCheck->isChecked();
        bool current_mode_specific  = ui->ModeSpecificCheck->isChecked();
        bool current_random         = ui->RandomCheck->isChecked();
        int  current_dir_idx        = ui->DirectionBox->currentIndex();
        int  current_direction      = 0;
        bool supports_dir_lr        = 0;
        bool supports_dir_ud        = 0;
        bool supports_dir_hv        = 0;
        bool supports_dir_diag      = 0;

        if(selected_zone_mode)
        {
            supports_dir_lr         = ( device->GetZoneModeFlags(selected_zone, (unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_LR );
            supports_dir_ud         = ( device->GetZoneModeFlags(selected_zone, (unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_UD );
            supports_dir_hv         = ( device->GetZoneModeFlags(selected_zone, (unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_HV );
            supports_dir_diag       = ( device->GetZoneModeFlags(selected_zone, (unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_DIAG );
        }
        else
        {
            supports_dir_lr         = ( device->GetModeFlags((unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_LR );
            supports_dir_ud         = ( device->GetModeFlags((unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_UD );
            supports_dir_hv         = ( device->GetModeFlags((unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_HV );
            supports_dir_diag       = ( device->GetModeFlags((unsigned int)selected_mode) & MODE_FLAG_HAS_DIRECTION_DIAG );
        }

        /*-----------------------------------------------------*\
        | If DirectionBox is enabled, set the direction values  |
        \*-----------------------------------------------------*/
        if(ui->DirectionBox->isEnabled())
        {
            int offset = 0;

            if(supports_dir_lr && current_dir_idx < offset + 2)
            {
                current_direction = current_dir_idx - offset;
            }
            if(supports_dir_lr) offset += 2;

            if(supports_dir_ud && current_dir_idx >= offset && current_dir_idx < offset + 2)
            {
                current_direction = MODE_DIRECTION_UP + (current_dir_idx - offset);
            }
            if(supports_dir_ud) offset += 2;

            if(supports_dir_hv && current_dir_idx >= offset && current_dir_idx < offset + 2)
            {
                current_direction = MODE_DIRECTION_HORIZONTAL + (current_dir_idx - offset);
            }
            if(supports_dir_hv) offset += 2;

            if(supports_dir_diag && current_dir_idx >= offset && current_dir_idx < offset + 4)
            {
                current_direction = MODE_DIRECTION_UP_LEFT + (current_dir_idx - offset);
            }

            if(selected_zone_mode)
            {
                device->SetZoneModeDirection(selected_zone, (unsigned int)selected_mode, current_direction);
            }
            else
            {
                device->SetModeDirection((unsigned int)selected_mode, current_direction);
            }
        }

        /*-----------------------------------------------------*\
        | If Speed Slider is enabled, read the speed value      |
        \*-----------------------------------------------------*/
        if(ui->SpeedSlider->isEnabled())
        {
            /*-----------------------------------------------------*\
            | If Speed Slider is inverted, invert value             |
            \*-----------------------------------------------------*/
            if(InvertedSpeed)
            {
                if(selected_zone_mode)
                {
                    current_speed = device->GetZoneModeSpeedMin(selected_zone, (unsigned int)selected_mode) - ui->SpeedSlider->value() + device->GetZoneModeSpeedMax(selected_zone, (unsigned int)selected_mode);
                }
                else
                {
                    current_speed = device->GetModeSpeedMin((unsigned int)selected_mode) - ui->SpeedSlider->value() + device->GetModeSpeedMax((unsigned int)selected_mode);
                }
            }
            else
            {
                current_speed = ui->SpeedSlider->value();
            }
        }

        /*-----------------------------------------------------*\
        | If Brightness Slider is enabled, read the value       |
        \*-----------------------------------------------------*/
        if(ui->BrightnessSlider->isEnabled())
        {
            /*-----------------------------------------------------*\
            | If Brightness Slider is inverted, invert value        |
            \*-----------------------------------------------------*/
            if(InvertedBrightness)
            {
                if(selected_zone_mode)
                {
                    current_brightness = device->GetZoneModeBrightnessMin(selected_zone, (unsigned int)selected_mode) - ui->BrightnessSlider->value() + device->GetZoneModeBrightnessMax(selected_zone, (unsigned int)selected_mode);
                }
                else
                {
                    current_brightness = device->GetModeBrightnessMin((unsigned int)selected_mode) - ui->BrightnessSlider->value() + device->GetModeBrightnessMax((unsigned int)selected_mode);
                }
            }
            else
            {
                current_brightness = ui->BrightnessSlider->value();
            }
        }

        /*-----------------------------------------------------*\
        | Don't set the mode if the current mode is invalid     |
        \*-----------------------------------------------------*/
        unsigned int mode_count = 0;

        if(selected_zone_mode)
        {
            mode_count = device->GetZoneModeCount(selected_zone);
        }
        else
        {
            mode_count = device->GetModeCount();
        }

        if((unsigned int)selected_mode < mode_count)
        {
            /*-----------------------------------------------------*\
            | Update mode parameters                                |
            \*-----------------------------------------------------*/
            if(selected_zone_mode)
            {
                device->SetZoneModeSpeed(selected_zone, (unsigned int)selected_mode, current_speed);
                device->SetZoneModeBrightness(selected_zone, (unsigned int)selected_mode, current_brightness);

                if(current_per_led)
                {
                    device->SetZoneModeColorMode(selected_zone, (unsigned int)selected_mode, MODE_COLORS_PER_LED);
                }
                else if(current_mode_specific)
                {
                    device->SetZoneModeColorMode(selected_zone, (unsigned int)selected_mode, MODE_COLORS_MODE_SPECIFIC);
                }
                else if(current_random)
                {
                    device->SetZoneModeColorMode(selected_zone, (unsigned int)selected_mode, MODE_COLORS_RANDOM);
                }
                else
                {
                    device->SetZoneModeColorMode(selected_zone, (unsigned int)selected_mode, MODE_COLORS_NONE);
                }

                /*-----------------------------------------------------*\
                | Change device mode                                    |
                \*-----------------------------------------------------*/
                device->SetZoneActiveMode(selected_zone, (unsigned int)selected_mode);

                if(device->GetZoneModeColorMode(selected_zone, (unsigned int)selected_mode) == MODE_COLORS_PER_LED)
                {
                    device->UpdateZoneLEDs(selected_zone);
                }
            }
            else
            {
                device->SetModeSpeed((unsigned int)selected_mode, current_speed);
                device->SetModeBrightness((unsigned int)selected_mode, current_brightness);

                if(current_per_led)
                {
                    device->SetModeColorMode((unsigned int)selected_mode, MODE_COLORS_PER_LED);
                }
                else if(current_mode_specific)
                {
                    device->SetModeColorMode((unsigned int)selected_mode, MODE_COLORS_MODE_SPECIFIC);
                }
                else if(current_random)
                {
                    device->SetModeColorMode((unsigned int)selected_mode, MODE_COLORS_RANDOM);
                }
                else
                {
                    device->SetModeColorMode((unsigned int)selected_mode, MODE_COLORS_NONE);
                }

                /*-----------------------------------------------------*\
                | Change device mode                                    |
                \*-----------------------------------------------------*/
                device->SetActiveMode((unsigned int)selected_mode);

                if(device->GetModeColorMode((unsigned int)selected_mode) == MODE_COLORS_PER_LED)
                {
                    device->UpdateLEDs();
                }
            }
        }
    }
}

void OpenRGBDevicePage::UpdateModeList()
{
    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    /*-----------------------------------------------------*\
    | Fill in the mode list                                 |
    | If the device supports per-zone modes and a zone is   |
    | selected, add a default option                        |
    \*-----------------------------------------------------*/
    ui->ModeBox->blockSignals(true);
    ui->ModeBox->clear();

    int entry_count = 0;

    if(!selected_all_zones && (selected_zone >= 0) && device->SupportsPerZoneModes())
    {
        ui->ModeBox->addItem("Follow Device Mode");
        ui->ModeBox->setItemData(entry_count, "Follow the device's global mode", Qt::ToolTipRole);

        entry_count++;

        /*-------------------------------------------------*\
        | If the device level mode requires the entire      |
        | device, per-zone modes are not usable.  Populate  |
        | only the "Follow Device Mode" option and disable  |
        | the mode box.                                     |
        \*-------------------------------------------------*/
        if(device->GetModeFlags(device->GetActiveMode()) & MODE_FLAG_REQUIRES_ENTIRE_DEVICE)
        {
            ui->ModeBox->setCurrentIndex(0);
            ui->ModeBox->setEnabled(false);
        }
        else
        {
            for(unsigned int i = 0; i < device->GetZoneModeCount(selected_zone); i++)
            {
                ui->ModeBox->addItem(device->GetZoneModeName(selected_zone, (unsigned int)i).c_str());
                ui->ModeBox->setItemData(entry_count, ModeDescription(device->GetZoneModeName(selected_zone, i)), Qt::ToolTipRole);

                entry_count++;
            }

            ui->ModeBox->setCurrentIndex(device->GetZoneActiveMode(selected_zone) + 1);
            ui->ModeBox->setEnabled(true);
        }
    }
    else
    {
        for(unsigned int i = 0; i < device->GetModeCount(); i++)
        {
            ui->ModeBox->addItem(device->GetModeName((unsigned int)i).c_str());
            ui->ModeBox->setItemData(entry_count, ModeDescription(device->GetModeName(i)), Qt::ToolTipRole);

            entry_count++;
        }

        ui->ModeBox->setCurrentIndex(device->GetActiveMode());
        ui->ModeBox->setEnabled(selected_all_zones || (device->GetZoneCount() <= 1));
    }

    ui->ModeBox->blockSignals(false);
}

void OpenRGBDevicePage::UpdateModeUi()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    /*-----------------------------------------------------*\
    | Read mode variables                                   |
    \*-----------------------------------------------------*/
    bool            enable_controls;
    unsigned int    brightness;
    unsigned int    brightness_min;
    unsigned int    brightness_max;
    unsigned int    color_mode;
    unsigned int    direction;
    unsigned int    flags;
    unsigned int    speed;
    unsigned int    speed_min;
    unsigned int    speed_max;

    if(selected_zone_mode)
    {
        if((selected_mode >= 0) && (selected_mode < (int)device->GetZoneModeCount(selected_zone)))
        {
            enable_controls     = true;
            brightness          = device->GetZoneModeBrightness(selected_zone, selected_mode);
            brightness_min      = device->GetZoneModeBrightnessMin(selected_zone, selected_mode);
            brightness_max      = device->GetZoneModeBrightnessMax(selected_zone, selected_mode);
            color_mode          = device->GetZoneModeColorMode(selected_zone, selected_mode);
            direction           = device->GetZoneModeDirection(selected_zone, selected_mode);
            flags               = device->GetZoneModeFlags(selected_zone, selected_mode);
            speed               = device->GetZoneModeSpeed(selected_zone, selected_mode);
            speed_min           = device->GetZoneModeSpeedMin(selected_zone, selected_mode);
            speed_max           = device->GetZoneModeSpeedMax(selected_zone, selected_mode);
        }
        else
        {
            enable_controls     = false;
            brightness          = 0;
            brightness_min      = 0;
            brightness_max      = 0;
            color_mode          = 0;
            direction           = 0;
            flags               = 0;
            speed               = 0;
            speed_min           = 0;
            speed_max           = 0;
        }
    }
    else if(selected_mode < (int)device->GetModeCount())
    {
        enable_controls         = selected_all_zones || (device->GetZoneCount() <= 1);
        brightness              = device->GetModeBrightness(selected_mode);
        brightness_min          = device->GetModeBrightnessMin(selected_mode);
        brightness_max          = device->GetModeBrightnessMax(selected_mode);
        color_mode              = device->GetModeColorMode(selected_mode);
        direction               = device->GetModeDirection(selected_mode);
        flags                   = device->GetModeFlags(selected_mode);
        speed                   = device->GetModeSpeed(selected_mode);
        speed_min               = device->GetModeSpeedMin(selected_mode);
        speed_max               = device->GetModeSpeedMax(selected_mode);
    }
    else
    {
        /*-------------------------------------------------*\
        | Don't update the UI if the current mode is invalid|
        \*-------------------------------------------------*/
        return;
    }

    /*-----------------------------------------------------*\
    | Read mode flags                                       |
    \*-----------------------------------------------------*/
    bool    supports_per_led        = flags & MODE_FLAG_HAS_PER_LED_COLOR;
    bool    supports_mode_specific  = flags & MODE_FLAG_HAS_MODE_SPECIFIC_COLOR;
    bool    supports_random         = flags & MODE_FLAG_HAS_RANDOM_COLOR;
    bool    supports_speed          = flags & MODE_FLAG_HAS_SPEED;
    bool    supports_brightness     = flags & MODE_FLAG_HAS_BRIGHTNESS;
    bool    supports_dir_lr         = flags & MODE_FLAG_HAS_DIRECTION_LR;
    bool    supports_dir_ud         = flags & MODE_FLAG_HAS_DIRECTION_UD;
    bool    supports_dir_hv         = flags & MODE_FLAG_HAS_DIRECTION_HV;
    bool    supports_dir_diag       = flags & MODE_FLAG_HAS_DIRECTION_DIAG;
    bool    per_led                 = color_mode == MODE_COLORS_PER_LED;
    bool    mode_specific           = color_mode == MODE_COLORS_MODE_SPECIFIC;
    bool    random                  = color_mode == MODE_COLORS_RANDOM;
    bool    manual_save             = flags & MODE_FLAG_MANUAL_SAVE;
    bool    automatic_save          = flags & MODE_FLAG_AUTOMATIC_SAVE;

    if(supports_speed)
    {
        ui->SpeedSlider->blockSignals(true);
        int  current_speed;
        InvertedSpeed = speed_min > speed_max;

        if(InvertedSpeed)
        {
            /*-----------------------------------------------------*\
            | If Speed Slider is inverted, invert value             |
            \*-----------------------------------------------------*/
            ui->SpeedSlider->setMinimum(speed_max);
            ui->SpeedSlider->setMaximum(speed_min);
            current_speed = speed_min - speed + speed_max;
        }
        else
        {
            ui->SpeedSlider->setMinimum(speed_min);
            ui->SpeedSlider->setMaximum(speed_max);
            current_speed = speed;
        }

        ui->SpeedSlider->setValue(current_speed);
        ui->SpeedSlider->setEnabled(enable_controls);
        ui->SpeedSlider->blockSignals(false);
    }
    else
    {
        ui->SpeedSlider->blockSignals(true);
        ui->SpeedSlider->setEnabled(false);
        ui->SpeedSlider->blockSignals(false);
    }

    if(supports_brightness)
    {
        ui->BrightnessSlider->blockSignals(true);
        int current_brightness;
        InvertedBrightness = brightness_min > brightness_max;

        if(InvertedBrightness)
        {
            /*-----------------------------------------------------*\
            | If Brightness Slider is inverted, invert value        |
            \*-----------------------------------------------------*/
            ui->BrightnessSlider->setMinimum(brightness_max);
            ui->BrightnessSlider->setMaximum(brightness_min);
            current_brightness = brightness_min - brightness + brightness_max;
        }
        else
        {
            ui->BrightnessSlider->setMinimum(brightness_min);
            ui->BrightnessSlider->setMaximum(brightness_max);
            current_brightness = brightness;
        }

        ui->BrightnessSlider->setValue(current_brightness);
        ui->BrightnessSlider->setEnabled(enable_controls);
        ui->BrightnessSlider->blockSignals(false);
    }
    else
    {
        ui->BrightnessSlider->blockSignals(true);
        ui->BrightnessSlider->setEnabled(false);
        ui->BrightnessSlider->blockSignals(false);
    }

    ui->DirectionBox->blockSignals(true);
    ui->DirectionBox->clear();

    if(supports_dir_lr)
    {
        ui->DirectionBox->addItem(tr("Left"));
        ui->DirectionBox->addItem(tr("Right"));
    }

    if(supports_dir_ud)
    {
        ui->DirectionBox->addItem(tr("Up"));
        ui->DirectionBox->addItem(tr("Down"));
    }

    if(supports_dir_hv)
    {
        ui->DirectionBox->addItem(tr("Horizontal"));
        ui->DirectionBox->addItem(tr("Vertical"));
    }

    if(supports_dir_diag)
    {
        ui->DirectionBox->addItem(tr("Up-Left"));
        ui->DirectionBox->addItem(tr("Up-Right"));
        ui->DirectionBox->addItem(tr("Down-Left"));
        ui->DirectionBox->addItem(tr("Down-Right"));
    }

    if(supports_dir_lr || supports_dir_ud || supports_dir_hv || supports_dir_diag)
    {
        if((supports_dir_lr)
         &&((direction == MODE_DIRECTION_LEFT)
          ||(direction == MODE_DIRECTION_RIGHT)))
        {
            ui->DirectionBox->setCurrentIndex(direction);
        }

        if((supports_dir_ud)
         &&((direction == MODE_DIRECTION_UP)
          ||(direction == MODE_DIRECTION_DOWN)))
        {
            if(supports_dir_lr)
            {
                ui->DirectionBox->setCurrentIndex(direction);
            }
            else
            {
                ui->DirectionBox->setCurrentIndex(direction - 2);
            }
        }

        if((supports_dir_hv)
         &&((direction == MODE_DIRECTION_HORIZONTAL)
          ||(direction == MODE_DIRECTION_VERTICAL)))
        {
            if(supports_dir_lr && supports_dir_ud)
            {
                ui->DirectionBox->setCurrentIndex(direction);
            }
            else if(supports_dir_lr || supports_dir_ud)
            {
                ui->DirectionBox->setCurrentIndex(direction - 2);
            }
            else
            {
                ui->DirectionBox->setCurrentIndex(direction - 4);
            }
        }

        if((supports_dir_diag)
         &&((direction == MODE_DIRECTION_UP_LEFT)
          ||(direction == MODE_DIRECTION_UP_RIGHT)
          ||(direction == MODE_DIRECTION_DOWN_LEFT)
          ||(direction == MODE_DIRECTION_DOWN_RIGHT)))
        {
            int offset = 0;
            if(supports_dir_lr) offset += 2;
            if(supports_dir_ud) offset += 2;
            if(supports_dir_hv) offset += 2;
            ui->DirectionBox->setCurrentIndex(direction - MODE_DIRECTION_UP_LEFT + offset);
        }

        ui->DirectionBox->setEnabled(enable_controls);
    }
    else
    {
        ui->DirectionBox->setEnabled(false);
    }

    ui->DirectionBox->blockSignals(false);

    if(supports_per_led)
    {
        ui->PerLEDCheck->blockSignals(true);
        ui->PerLEDCheck->setEnabled(enable_controls);
        ui->PerLEDCheck->setChecked(per_led);
        ui->PerLEDCheck->blockSignals(false);
    }
    else
    {
        ui->PerLEDCheck->blockSignals(true);
        ui->PerLEDCheck->setEnabled(false);
        ui->PerLEDCheck->setAutoExclusive(false);
        ui->PerLEDCheck->setChecked(false);
        ui->PerLEDCheck->setAutoExclusive(true);
        ui->PerLEDCheck->blockSignals(false);

        ui->DeviceViewBoxFrame->hide();
    }

    /*-----------------------------------------------------*\
    | Show the device view if the selected mode is a per-   |
    | LED mode or if the selected zone mode is following    |
    | entire device and the device mode is per-LED.         |
    \*-----------------------------------------------------*/
    if((per_led)
    || ((selected_zone_mode)
     && (selected_mode == -1)
     && (device->GetModeColorMode(device->GetActiveMode()) == MODE_COLORS_PER_LED)))
    {
        if(DeviceViewShowing)
        {
            ui->DeviceViewBoxFrame->show();
        }
    }

    if(supports_mode_specific)
    {
        ui->ModeSpecificCheck->blockSignals(true);
        ui->ModeSpecificCheck->setEnabled(enable_controls);
        ui->ModeSpecificCheck->setChecked(mode_specific);
        ui->ModeSpecificCheck->blockSignals(false);
    }
    else
    {
        ui->ModeSpecificCheck->blockSignals(true);
        ui->ModeSpecificCheck->setEnabled(false);
        ui->ModeSpecificCheck->setAutoExclusive(false);
        ui->ModeSpecificCheck->setChecked(false);
        ui->ModeSpecificCheck->setAutoExclusive(true);
        ui->ModeSpecificCheck->blockSignals(false);
    }

    if(supports_random)
    {
        ui->RandomCheck->blockSignals(true);
        ui->RandomCheck->setEnabled(enable_controls);
        ui->RandomCheck->setChecked(random);
        ui->RandomCheck->blockSignals(false);
    }
    else
    {
        ui->RandomCheck->blockSignals(true);
        ui->RandomCheck->setEnabled(false);
        ui->RandomCheck->setAutoExclusive(false);
        ui->RandomCheck->setChecked(false);
        ui->RandomCheck->setAutoExclusive(true);
        ui->RandomCheck->blockSignals(false);
    }

    if(automatic_save)
    {
        ui->DeviceSaveButton->setText(tr("Saved To Device"));
        ui->DeviceSaveButton->setEnabled(false);
    }
    else if(manual_save)
    {
        ui->DeviceSaveButton->setText(tr("Save To Device"));
        ui->DeviceSaveButton->setEnabled(enable_controls);
    }
    else
    {
        ui->DeviceSaveButton->setText(tr("Saving Not Supported"));
        ui->DeviceSaveButton->setEnabled(false);
    }

    /*-----------------------------------------------------*\
    | Enable the Apply Colors button if a mode with colors  |
    | is selected and automatic updates are not enabled     |
    \*-----------------------------------------------------*/
    if(supports_mode_specific || supports_per_led)
    {
        ui->ApplyColorsButton->setEnabled(enable_controls && (!AutoUpdateEnabled()));
    }
    else
    {
        ui->ApplyColorsButton->setEnabled(false);
    }

    /*-----------------------------------------------------*\
    | Enable the Set All Colors button if the selected mode |
    | is "Direct", "Custom", or "Static"                    |
    \*-----------------------------------------------------*/
    std::string selected_mode_string;

    if(!selected_zone_mode)
    {
        selected_mode_string = device->GetModeName(selected_mode);
    }
    else if(selected_zone_mode && (selected_mode >= 0))
    {
        selected_mode_string = device->GetZoneModeName(selected_zone, selected_mode);
    }

    ui->SetAllButton->setDisabled((selected_mode_string != "Direct") && (selected_mode_string != "Custom") && (selected_mode_string != "Static"));
}

void OpenRGBDevicePage::UpdateZoneList()
{
    ui->ZoneBox->blockSignals(true);
    ui->ZoneBox->clear();

    ui->ZoneBox->setEnabled(1);
    ui->ZoneBox->addItem(tr("Entire Device"));

    if(device->GetZoneCount() == 0)
    {
        ui->ZoneBox->setDisabled(1);
    }

    for(unsigned int zone_idx = 0; zone_idx < device->GetZoneCount(); zone_idx++)
    {
        ui->ZoneBox->addItem(device->GetZoneDisplayName((unsigned int)zone_idx).c_str());

        for(unsigned int segment_idx = 0; segment_idx < device->GetZoneSegmentCount(zone_idx); segment_idx++)
        {
            if(device->GetZoneSegmentFlags(zone_idx, segment_idx) & SEGMENT_FLAG_GROUP_MEMBER)
            {
                ui->ZoneBox->addItem(("        " + device->GetZoneSegmentName(zone_idx, segment_idx)).c_str());
            }
            else
            {
                ui->ZoneBox->addItem(("    " + device->GetZoneSegmentName(zone_idx, segment_idx)).c_str());
            }
        }
    }

    ui->ZoneBox->setCurrentIndex(0);
    ui->ZoneBox->blockSignals(false);
    ui->ApplyColorsButton->setEnabled(true);
}

/*---------------------------------------------------------*\
| Helper functions                                          |
\*---------------------------------------------------------*/
bool OpenRGBDevicePage::AutoUpdateEnabled()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    if(selected_zone_mode && (selected_mode >= 0))
    {
        return(!(device->GetZoneModeFlags(selected_zone, selected_mode) & MODE_FLAG_AUTOMATIC_SAVE));
    }
    else if(selected_zone_mode)
    {
        return(!(device->GetModeFlags(device->GetActiveMode()) & MODE_FLAG_AUTOMATIC_SAVE));
    }
    else
    {
        return(!(device->GetModeFlags(selected_mode) & MODE_FLAG_AUTOMATIC_SAVE));
    }
}

void OpenRGBDevicePage::ColorChanged()
{
    UpdateColorUi();

    if(AutoUpdateEnabled())
    {
        /*-----------------------------------------------------*\
        | Coalesce rapid signals into one deferred update        |
        \*-----------------------------------------------------*/
        if(!color_update_pending)
        {
            color_update_pending = true;

            QTimer::singleShot(0, this, [this]()
            {
                UpdateColor();
                color_update_pending = false;
            });
        }
    }
}

void OpenRGBDevicePage::GetSelectedMode(bool * selected_zone_mode, int * selected_mode)
{
    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    if(selected_all_zones || !device->SupportsPerZoneModes())
    {
        *selected_zone_mode = false;
        *selected_mode      = ui->ModeBox->currentIndex();
    }
    else
    {
        *selected_zone_mode = true;
        *selected_mode      = ui->ModeBox->currentIndex() - 1;
    }
}

void OpenRGBDevicePage::GetSelectedZone(bool * selected_all_zones, int * selected_zone, int * selected_segment)
{
    /*-----------------------------------------------------*\
    | Get the current index of the zone box                 |
    \*-----------------------------------------------------*/
    int current_index       = 0;
    int index               = ui->ZoneBox->currentIndex();

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    *selected_all_zones     = false;
    *selected_zone          = -1;
    *selected_segment       = -1;

    /*-----------------------------------------------------*\
    | Handle condition where device has more than one zone, |
    | which adds an "All Zones" entry to the Zone menu in   |
    | the first index                                       |
    \*-----------------------------------------------------*/
    if(index == current_index)
    {
        *selected_all_zones = true;
    }
    else
    {
        current_index++;

        for(unsigned int zone_idx = 0; zone_idx < device->GetZoneCount(); zone_idx++)
        {
            if(index == (int)current_index)
            {
                *selected_zone = (int)zone_idx;
                break;
            }

            current_index++;

            for(unsigned int segment_idx = 0; segment_idx < device->GetZoneSegmentCount(zone_idx); segment_idx++)
            {
                if(index == (int)current_index)
                {
                    *selected_zone    = (int)zone_idx;
                    *selected_segment = (int)segment_idx;
                    break;
                }

                current_index++;
            }

            if(*selected_segment != -1)
            {
                break;
            }
        }
    }
}

void OpenRGBDevicePage::SetSelectedZone(bool selected_all_zones, int selected_zone, int selected_segment)
{
    int current_index       = 0;

    if(selected_all_zones)
    {
        ui->ZoneBox->setCurrentIndex(current_index);
        return;
    }

    current_index++;

    for(unsigned int zone_idx = 0; zone_idx < device->GetZoneCount(); zone_idx++)
    {
        if((selected_zone == (int)zone_idx) && (selected_segment < 0))
        {
            ui->ZoneBox->setCurrentIndex(current_index);
            return;
        }

        current_index++;

        for(unsigned int segment_idx = 0; segment_idx < device->GetZoneSegmentCount(zone_idx); segment_idx++)
        {
            if((selected_zone == (int)zone_idx) && (selected_segment == (int)segment_idx))
            {
                ui->ZoneBox->setCurrentIndex(current_index);
                return;
            }

            current_index++;
        }
    }
}

QString OpenRGBDevicePage::ModeDescription(const std::string mode_name)
{
    /*-----------------------------------------------------------------*\
    | List of common mode names can be found on the OpenRGB Wiki:       |
    | https://gitlab.com/CalcProgrammer1/OpenRGB/-/wikis/Common-Modes   |
    \*-----------------------------------------------------------------*/
    static const std::unordered_map<std::string, QString> descriptions =
    {
        {"Direct",          tr("Set individual LEDs to static colors.  Safe for use with software-driven effects.")                     },
        {"Custom",          tr("Set individual LEDs to static colors.  Not safe for use with software-driven effects.")                 },
        {"Static",          tr("Sets the entire device or a zone to a single color.")                                                   },
        {"Breathing",       tr("Gradually fades between fully off and fully on.")                                                       },
        {"Flashing",        tr("Abruptly changes between fully off and fully on.")                                                      },
        {"Spectrum Cycle",  tr("Gradually cycles through the entire color spectrum.  All lights on the device are the same color.")     },
        {"Rainbow Wave",    tr("Gradually cycles through the entire color spectrum.  Produces a rainbow pattern that moves.")           },
        {"Reactive",        tr("Flashes lights when keys or buttons are pressed.")                                                      },
    };

    /*-----------------------------------------------------------------*\
    | Find the given mode name in the list and return the description   |
    | if it exists, otherwise return an empty string                    |
    \*-----------------------------------------------------------------*/
    std::unordered_map<std::string, QString>::const_iterator it = descriptions.find(mode_name);

    if(it != descriptions.end())
    {
        return it->second;
    }

    return "";
}

/*---------------------------------------------------------*\
| Callback handler                                          |
\*---------------------------------------------------------*/
void OpenRGBDevicePage::UpdateInterface(unsigned int update_reason)
{
    switch(update_reason)
    {
    case RGBCONTROLLER_UPDATE_REASON_HIDDEN:
    case RGBCONTROLLER_UPDATE_REASON_UNHIDDEN:
    case RGBCONTROLLER_UPDATE_REASON_CONFIGUREDEVICE:
        emit RefreshList();
        break;

    case RGBCONTROLLER_UPDATE_REASON_UPDATELEDS:
        /*-------------------------------------------------*\
        | Update Device View                                |
        \*-------------------------------------------------*/
        ui->DeviceViewBox->repaint();
        break;

    case RGBCONTROLLER_UPDATE_REASON_UPDATEMODE:
    case RGBCONTROLLER_UPDATE_REASON_SAVEMODE:
        /*-------------------------------------------------*\
        | If the update was initiated by the user, the mode |
        | box already reflects the requested selection.     |
        \*-------------------------------------------------*/
        if(ModeUpdatePending)
        {
            ModeUpdatePending = false;
        }
        else
        {
            /*---------------------------------------------*\
            | Update mode list to update selected mode      |
            \*---------------------------------------------*/
            UpdateModeList();
        }

        /*-------------------------------------------------*\
        | Update mode user interface elements               |
        \*-------------------------------------------------*/
        UpdateModeUi();

        /*-------------------------------------------------*\
        | Update LED list                                   |
        \*-------------------------------------------------*/
        UpdateLEDList();

        /*-------------------------------------------------*\
        | Update LED UI                                     |
        \*-------------------------------------------------*/
        UpdateLEDUi();
        break;

    case RGBCONTROLLER_UPDATE_REASON_ADDSEGMENT:
    case RGBCONTROLLER_UPDATE_REASON_CLEARSEGMENTS:
    case RGBCONTROLLER_UPDATE_REASON_CONFIGUREZONE:
    case RGBCONTROLLER_UPDATE_REASON_SETDEVICESPECIFICZONECONFIGURATION:
        UpdateModeUi();
        ui->DeviceViewBox->SetChanged();
        ui->DeviceViewBox->repaint();
        break;

    case RGBCONTROLLER_UPDATE_REASON_SETDEVICESPECIFICCONFIGURATION:
        /*-------------------------------------------------*\
        | Device-specific configuration may change the      |
        | number and identity of zones. Rebuild all lists   |
        | that depend on the controller's zone topology.    |
        \*-------------------------------------------------*/
        UpdateZoneList();
        UpdateModeList();
        UpdateModeUi();
        UpdateLEDList();
        UpdateLEDUi();
        ui->DeviceViewBox->SetChanged();
        ui->DeviceViewBox->repaint();
        break;
    }
}

/*---------------------------------------------------------*\
| Retranslate Event Slot                                    |
\*---------------------------------------------------------*/
void OpenRGBDevicePage::changeEvent(QEvent *event)
{
    /*-----------------------------------------------------*\
    | Retranslate the UI when a language change event occurs|
    \*-----------------------------------------------------*/
    if(event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
        UpdateZoneList();
        UpdateModeList();
        UpdateLEDList();
    }
}

/*---------------------------------------------------------*\
| UI Control Slots                                          |
\*---------------------------------------------------------*/
void OpenRGBDevicePage::on_ApplyColorsButton_clicked()
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    UpdateColor();
}

void OpenRGBDevicePage::on_BlueSpinBox_valueChanged(int blue)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Update the current color QColor blue channel          |
    \*-----------------------------------------------------*/
    current_color.setBlue(blue);

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_BrightnessSlider_valueChanged(int /*value*/)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Change device mode                                    |
    \*-----------------------------------------------------*/
    UpdateMode();
}

void OpenRGBDevicePage::on_ColorWheelBox_colorChanged(const QColor color)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Store the wheel color to the current color QColor     |
    \*-----------------------------------------------------*/
    current_color = color;

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_DeviceSaveButton_clicked()
{
    if(device->GetModeFlags(device->GetActiveMode()) & MODE_FLAG_MANUAL_SAVE)
    {
        device->SaveMode();
    }
}

void OpenRGBDevicePage::on_DeviceViewBox_selectionChanged(int selected_zone, int selected_segment, std::vector<unsigned int> indices)
{
    /*-----------------------------------------------------*\
    | Device View only supports per-LED modes               |
    \*-----------------------------------------------------*/
    if(device->GetModeColorMode(device->GetActiveMode()) == MODE_COLORS_PER_LED)
    {
        /*-------------------------------------------------*\
        | Handle case where all LEDs are selected           |
        \*-------------------------------------------------*/
        if((selected_zone < 0) && (indices.size() == 0))
        {
            if(MultipleSelected)
            {
                ui->LEDBox->removeItem(ui->LEDBox->count() -1);
            }
            MultipleSelected = false;

            SetSelectedZone(true, -1, -1);
            ui->LEDBox->setCurrentIndex(0);
        }
        /*-------------------------------------------------*\
        | Handle case where a zone or segment is selected   |
        \*-------------------------------------------------*/
        else if(selected_zone >= 0)
        {
            if(MultipleSelected)
            {
                ui->LEDBox->removeItem(ui->LEDBox->count() -1);
            }
            MultipleSelected = false;

            SetSelectedZone(false, selected_zone, selected_segment);
            ui->LEDBox->setCurrentIndex(0);
        }
        /*-------------------------------------------------*\
        | Handle case where a single LED is selected        |
        \*-------------------------------------------------*/
        else if(indices.size() == 1)
        {
            if(MultipleSelected)
            {
                ui->LEDBox->removeItem(ui->LEDBox->count() -1);
            }
            MultipleSelected = false;

            ui->ZoneBox->setCurrentIndex(0);
            ui->LEDBox->setCurrentIndex(indices[0] + 1);
        }
        /*-------------------------------------------------*\
        | Handle case where multiple LEDs are selected      |
        \*-------------------------------------------------*/
        else
        {
            if(!MultipleSelected)
            {
                ui->LEDBox->addItem("");
            }

            ui->LEDBox->setItemText(ui->LEDBox->count() - 1, "Multiple (" + QString::number(indices.size()) +")");

            ui->ZoneBox->setCurrentIndex(0);
            ui->LEDBox->setCurrentIndex(ui->LEDBox->count() - 1);

            MultipleSelected = true;
        }
    }
}

void OpenRGBDevicePage::on_DirectionBox_currentIndexChanged(int /*index*/)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Change device mode                                    |
    \*-----------------------------------------------------*/
    UpdateMode();
}

void OpenRGBDevicePage::on_EditButton_clicked()
{
    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    switch(device->GetModeColorMode(device->GetActiveMode()))
    {
        case MODE_COLORS_PER_LED:
            {
                /*-----------------------------------------*\
                | If all zones or a segment are selected,   |
                | the edit button should not be clickable.  |
                | If somehow this did get clicked, ignore.  |
                \*-----------------------------------------*/
                if(selected_all_zones)
                {
                    OpenRGBDeviceEditorDialog dlg(device);
                    dlg.show();
                }
                else
                {
                    OpenRGBZoneEditorDialog dlg(device, selected_zone);
                    dlg.show();

                    /*-----------------------------------------*\
                    | Update Zone list and then reset the       |
                    | current index                             |
                    \*-----------------------------------------*/
                    selected_zone = ui->ZoneBox->currentIndex();
                    UpdateZoneList();
                    ui->ZoneBox->setCurrentIndex(selected_zone);
                }
            }
            break;
    }
}

void OpenRGBDevicePage::on_GreenSpinBox_valueChanged(int green)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Update the current color QColor green channel         |
    \*-----------------------------------------------------*/
    current_color.setGreen(green);

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_HexLineEdit_textChanged(const QString &arg1)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Make an editable copy of the string                   |
    \*-----------------------------------------------------*/
    QString temp = arg1;

    /*-----------------------------------------------------*\
    | Remove # character so that #XXXXXX color codes are    |
    | acceptable.  0xXXXXXX codes are already accepted by   |
    | toInt().  Convert into an RGBColor.  Mask off the     |
    | unused bits.                                          |
    \*-----------------------------------------------------*/
    RGBColor color = (RGBColor)(0x00FFFFFF & temp.replace("#", "").toInt(NULL, 16));

    /*-----------------------------------------------------*\
    | Store new color into the current color QColor         |
    | Because RGBColor stores color in BGR format, we have  |
    | to reverse the R and B channels if the hex format is  |
    | RGB.                                                  |
    \*-----------------------------------------------------*/
    if(HexFormatRGB)
    {
        current_color.setRed(RGBGetBValue(color));
        current_color.setGreen(RGBGetGValue(color));
        current_color.setBlue(RGBGetRValue(color));
    }
    else
    {
        current_color.setRed(RGBGetRValue(color));
        current_color.setGreen(RGBGetGValue(color));
        current_color.setBlue(RGBGetBValue(color));
    }

    /*-----------------------------------------------------*\
    | Update the color UI, but set the UpdateHex flag to    |
    | false so the hex edit box isn't updated while the user|
    | is in the middle of typing a value.                   |
    \*-----------------------------------------------------*/
    UpdateHex = false;
    ColorChanged();
    UpdateHex = true;
}

void OpenRGBDevicePage::on_HueSpinBox_valueChanged(int hue)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Read the saturation and value box values              |
    \*-----------------------------------------------------*/
    int sat = current_color.saturation();
    int val = current_color.value();

    /*-----------------------------------------------------*\
    | Update the current color QColor using HSV             |
    \*-----------------------------------------------------*/
    current_color.setHsv(hue, sat, val);

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_LEDBox_currentIndexChanged(int /*index*/)
{
    /*-----------------------------------------------------*\
    | Update LED UI                                         |
    \*-----------------------------------------------------*/
    UpdateLEDUi();
}

void OpenRGBDevicePage::on_ModeBox_currentIndexChanged(int /*index*/)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Mark the pending mode update                          |
    \*-----------------------------------------------------*/
    ModeUpdatePending = true;

    /*-----------------------------------------------------*\
    | Update mode user interface elements                   |
    \*-----------------------------------------------------*/
    UpdateModeUi();

    /*-----------------------------------------------------*\
    | Update LED list                                       |
    \*-----------------------------------------------------*/
    UpdateLEDList();

    /*-----------------------------------------------------*\
    | Update LED UI                                         |
    \*-----------------------------------------------------*/
    UpdateLEDUi();

    /*-----------------------------------------------------*\
    | Change device mode                                    |
    \*-----------------------------------------------------*/
    UpdateMode();
}

void OpenRGBDevicePage::on_ModeSpecificCheck_clicked()
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Mark the pending mode update                          |
    \*-----------------------------------------------------*/
    ModeUpdatePending = true;

    /*-----------------------------------------------------*\
    | Change device mode                                    |
    \*-----------------------------------------------------*/
    UpdateMode();

    /*-----------------------------------------------------*\
    | Update mode user interface elements                   |
    \*-----------------------------------------------------*/
    UpdateModeUi();

    /*-----------------------------------------------------*\
    | Update LED list                                       |
    \*-----------------------------------------------------*/
    UpdateLEDList();

    /*-----------------------------------------------------*\
    | Update LED UI                                         |
    \*-----------------------------------------------------*/
    UpdateLEDUi();
}

void OpenRGBDevicePage::on_PerLEDCheck_clicked()
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Mark the pending mode update                          |
    \*-----------------------------------------------------*/
    ModeUpdatePending = true;

    /*-----------------------------------------------------*\
    | Change device mode                                    |
    \*-----------------------------------------------------*/
    UpdateMode();

    /*-----------------------------------------------------*\
    | Update mode user interface elements                   |
    \*-----------------------------------------------------*/
    UpdateModeUi();

    /*-----------------------------------------------------*\
    | Update LED list                                       |
    \*-----------------------------------------------------*/
    UpdateLEDList();

    /*-----------------------------------------------------*\
    | Update LED UI                                         |
    \*-----------------------------------------------------*/
    UpdateLEDUi();
}

void OpenRGBDevicePage::on_RandomCheck_clicked()
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Mark the pending mode update                          |
    \*-----------------------------------------------------*/
    ModeUpdatePending = true;

    /*-----------------------------------------------------*\
    | Change device mode                                    |
    \*-----------------------------------------------------*/
    UpdateMode();

    /*-----------------------------------------------------*\
    | Update mode user interface elements                   |
    \*-----------------------------------------------------*/
    UpdateModeUi();

    /*-----------------------------------------------------*\
    | Update LED list                                       |
    \*-----------------------------------------------------*/
    UpdateLEDList();

    /*-----------------------------------------------------*\
    | Update LED UI                                         |
    \*-----------------------------------------------------*/
    UpdateLEDUi();
}

void OpenRGBDevicePage::on_RedSpinBox_valueChanged(int red)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Update the current color QColor red channel           |
    \*-----------------------------------------------------*/
    current_color.setRed(red);

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_SatSpinBox_valueChanged(int sat)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Read the hue and value box values                     |
    \*-----------------------------------------------------*/
    int hue = current_color.hue();
    int val = current_color.value();

    /*-----------------------------------------------------*\
    | Update the current color QColor using HSV             |
    \*-----------------------------------------------------*/
    current_color.setHsv(hue, sat, val);

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_SelectAllLEDsButton_clicked()
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    unsigned int    color_mode;

    if(selected_zone_mode && (selected_mode >= 0))
    {
        color_mode = device->GetZoneModeColorMode(selected_zone, selected_mode);
    }
    else if(selected_zone_mode)
    {
        color_mode = device->GetModeColorMode(device->GetActiveMode());
    }
    else
    {
        color_mode = device->GetModeColorMode(selected_mode);
    }

    switch(color_mode)
    {
        case MODE_COLORS_PER_LED:
            ui->LEDBox->setCurrentIndex(0);
            on_LEDBox_currentIndexChanged(0);
            ui->DeviceViewBox->repaint();
            break;
    }
}

void OpenRGBDevicePage::on_SetAllButton_clicked()
{
    emit SetAllDevices(current_color.red(), current_color.green(), current_color.blue());
}

void OpenRGBDevicePage::on_SettingsUpdated()
{
    /*-----------------------------------------------------*\
    | Get the UserInterface settings and check the          |
    | numerical labels and hex format settings              |
    \*-----------------------------------------------------*/
    SettingsManager*    settings_manager    = ResourceManager::get()->GetSettingsManager();
    std::string         ui_string           = "UserInterface";
    json                ui_settings;

    ui_settings = settings_manager->GetSettings(ui_string);

    if(ui_settings.contains("numerical_labels"))
    {
        bool            numerical_labels    = ui_settings["numerical_labels"];

        ui->DeviceViewBox->SetNumericalLabels(numerical_labels);
    }

    if(ui_settings.contains("disable_key_expansion"))
    {
        bool            disable_expansion   = ui_settings["disable_key_expansion"];

        ui->DeviceViewBox->SetDisableKeyExpansion(disable_expansion);
    }

    if(ui_settings.contains("hide_empty_zones"))
    {
        bool            hide_empty_zones    = ui_settings["hide_empty_zones"];

        ui->DeviceViewBox->SetHideEmptyZones(hide_empty_zones);
    }

    if(ui_settings.contains("hex_format"))
    {
        if(ui_settings["hex_format"] == "RGB")
        {
            HexFormatRGB = true;
        }
        else if(ui_settings["hex_format"] == "BGR")
        {
            HexFormatRGB = false;
        }
    }
}

void OpenRGBDevicePage::on_SpeedSlider_valueChanged(int /*value*/)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Change device mode                                    |
    \*-----------------------------------------------------*/
    UpdateMode();
}

void OpenRGBDevicePage::on_SpinBoxModeColors_valueChanged(int count)
{
    /*-----------------------------------------------------*\
    | Determine the selected mode                           |
    \*-----------------------------------------------------*/
    bool            selected_zone_mode;
    int             selected_mode;

    GetSelectedMode(&selected_zone_mode, &selected_mode);

    /*-----------------------------------------------------*\
    | Determine what is selected, either all zones, a zone, |
    | or a segment                                          |
    \*-----------------------------------------------------*/
    bool            selected_all_zones;
    int             selected_zone;
    int             selected_segment;

    GetSelectedZone(&selected_all_zones, &selected_zone, &selected_segment);

    unsigned int    color_mode;

    if(selected_zone_mode && (selected_mode >= 0))
    {
        color_mode = device->GetZoneModeColorMode(selected_zone, selected_mode);
    }
    else if(selected_zone_mode)
    {
        color_mode = device->GetModeColorMode(device->GetActiveMode());
    }
    else
    {
        color_mode = device->GetModeColorMode(selected_mode);
    }

    switch(color_mode)
    {
        case MODE_COLORS_MODE_SPECIFIC:
            {
                /*-----------------------------------------*\
                | Get mode colors information               |
                \*-----------------------------------------*/
                unsigned int mode_colors_min;
                unsigned int mode_colors_max;

                if(selected_zone_mode && (selected_mode >= 0))
                {
                    mode_colors_min = device->GetZoneModeColorsMin(selected_zone, selected_mode);
                    mode_colors_max = device->GetZoneModeColorsMax(selected_zone, selected_mode);
                }
                else if(selected_zone_mode)
                {
                    mode_colors_min = device->GetModeColorsMin(device->GetActiveMode());
                    mode_colors_max = device->GetModeColorsMax(device->GetActiveMode());
                }
                else
                {
                    mode_colors_min = device->GetModeColorsMin(selected_mode);
                    mode_colors_max = device->GetModeColorsMax(selected_mode);
                }

                if(((unsigned int)count >= mode_colors_min) && ((unsigned int)count <= mode_colors_max))
                {
                    if(selected_zone_mode && (selected_mode >= 0))
                    {
                        device->SetZoneModeColorsCount(selected_zone, device->GetZoneActiveMode(selected_zone), (std::size_t)count);
                    }
                    else
                    {
                        device->SetModeColorsCount(device->GetActiveMode(), (std::size_t)count);
                    }
                }

                UpdateModeUi();
                UpdateLEDList();
                UpdateLEDUi();
                UpdateMode();
            }
            break;
    }
}

void OpenRGBDevicePage::on_SwatchBox_swatchChanged(const QColor color)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Store the swatch color to the current color QColor    |
    \*-----------------------------------------------------*/
    current_color = color;

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_ValSpinBox_valueChanged(int val)
{
    ResourceManager::get()->GetProfileManager()->ClearActiveProfile();

    /*-----------------------------------------------------*\
    | Read the hue and saturation box values                |
    \*-----------------------------------------------------*/
    int hue = current_color.hue();
    int sat = current_color.saturation();

    /*-----------------------------------------------------*\
    | Update the current color QColor using HSV             |
    \*-----------------------------------------------------*/
    current_color.setHsv(hue, sat, val);

    /*-----------------------------------------------------*\
    | Update the color UI                                   |
    \*-----------------------------------------------------*/
    ColorChanged();
}

void OpenRGBDevicePage::on_ZoneBox_currentIndexChanged(int /*index*/)
{
    /*-----------------------------------------------------*\
    | Update mode list                                      |
    \*-----------------------------------------------------*/
    UpdateModeList();

    /*-----------------------------------------------------*\
    | Update mode user interface elements                   |
    \*-----------------------------------------------------*/
    UpdateModeUi();

    /*-----------------------------------------------------*\
    | Update LED list                                       |
    \*-----------------------------------------------------*/
    UpdateLEDList();

    /*-----------------------------------------------------*\
    | Update LED UI                                         |
    \*-----------------------------------------------------*/
    UpdateLEDUi();
}

