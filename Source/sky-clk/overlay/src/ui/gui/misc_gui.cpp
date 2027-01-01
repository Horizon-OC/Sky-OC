/*
 *
 * Copyright (c) Souldbminer, Lightos_ and Sky OC Contributors
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include <cstdio>
#include <map>
#include <memory>
#include <vector>

#include "fatal_gui.h"
#include "main_gui.h"
#include "misc_gui.h"
#include "ult_ext.h"

MiscGui::MiscGui() {
}

MiscGui::~MiscGui() {
}

void MiscGui::addConfigToggle(SkyClkConfigValue configVal, const u64 *values) {
    const char *name = skyclkFormatConfigValue(configVal, true);

    tsl::elm::ToggleListItem *toggle = new tsl::elm::ToggleListItem(name, values[configVal] != 0);
    toggle->setStateChangedListener([configVal](bool state) {
        Result rc = skyclkIpcSetConfigValue(configVal, state ? 1 : 0);
        if (R_FAILED(rc)) {
            FatalGui::openWithResultCode("skyclkIpcSetConfigValue", rc);
        }
    });
    this->listElement->addItem(toggle);
}

void MiscGui::addConfigButton(SkyClkConfigValue configVal, const char *label, const ValueRange &range, const u64 *values,
                               const std::vector<NamedValue> &named, const ValueThresholds &thresholds) {
    auto format = [range, named](u64 value) {
        for (const NamedValue &nv : named) {
            if (nv.value == value)
                return nv.name;
        }
        char text[32];
        snprintf(text, sizeof(text), "%u %s", (unsigned)(value / range.divisor), range.suffix.c_str());
        return std::string(text);
    };

    tsl::elm::ListItem *item = new tsl::elm::ListItem(label);
    item->setValue(format(values[configVal]));

    auto current = std::make_shared<u32>((u32)values[configVal]);

    item->setClickListener([configVal, label, range, item, current, format, named, thresholds](u64 keys) {
        if (!(keys & HidNpadButton_A)) {
            return false;
        }

        tsl::changeTo<ValueChoiceGui>(
            *current, range, label,
            [configVal, item, current, format](u32 value) {
                Result rc = skyclkIpcSetConfigValue(configVal, value);
                if (R_FAILED(rc)) {
                    FatalGui::openWithResultCode("skyclkIpcSetConfigValue", rc);
                    return false;
                }
                *current = value;
                item->setValue(format(value));
                return true;
            },
            thresholds, thresholds.warning != 0, std::map<std::uint32_t, std::string>{}, named, false);
        return true;
    });
    this->listElement->addItem(item);
}

#define R_ARROW "\u2192"

class GeneralSettingsSubMenuGui : public MiscGui {
    public:
    GeneralSettingsSubMenuGui() {
    }

    bool handleInput(u64 keysDown, u64 keysHeld, const HidTouchState &touchPos, HidAnalogStickState leftJoyStick,
                      HidAnalogStickState rightJoyStick) override {
        if (keysDown & KEY_B) {
            triggerExitFeedback();
            lastItemName = "General Settings";
            tsl::swapTo<MiscGui>();
            return true;
        }
        return false;
    }

    protected:
    void listUI() override {
        BaseMenuGui::refresh();

        u64 values[SkyClkConfigValue_EnumMax] = {};
        Result rc = skyclkIpcGetConfigValues(values);
        if (R_FAILED(rc)) {
            FatalGui::openWithResultCode("skyclkIpcGetConfigValues", rc);
            return;
        }

        this->listElement->addItem(new CompactCategoryHeader("General Settings"));
        this->addConfigToggle(SkyClkConfigValue_UncappedClocks, values);
        this->addConfigToggle(SkyClkConfigValue_OverwriteBoostMode, values);
        this->addConfigButton(SkyClkConfigValue_PollingIntervalMs, "Polling Interval", ValueRange(50, 1000, 50, "ms", 1), values);
    }
};
#if 0
class GpuVoltTableSubMenuGui : public MiscGui {
    public:
    bool handleInput(u64 keysDown, u64 keysHeld, const HidTouchState &touchPos, HidAnalogStickState leftJoyStick,
                      HidAnalogStickState rightJoyStick) override {
        if (keysDown & KEY_B) {
            triggerExitFeedback();
            lastItemName = "GPU Voltage Table";
            tsl::swapTo<MiscGui>();
            return true;
        }
        return false;
    }

    protected:
    void listUI() override {
        BaseMenuGui::refresh();

        u64 values[SkyClkConfigValue_EnumMax] = {};
        Result rc = skyclkIpcGetConfigValues(values);
        if (R_FAILED(rc)) {
            FatalGui::openWithResultCode("skyclkIpcGetConfigValues", rc);
            return;
        }

        this->listElement->addItem(new CompactCategoryHeader("GPU Voltage Table (mV)"));

        tsl::elm::CustomDrawer *warning = new tsl::elm::CustomDrawer([](tsl::gfx::Renderer *renderer, s32 x, s32 y, s32 w, s32 h) {
            renderer->drawString("\uE150 Too low a voltage can crash", false, x + 20, y + 30, 18, tsl::style::color::ColorText);
            renderer->drawString("or corrupt data. Applied on the", false, x + 20, y + 50, 18, tsl::style::color::ColorText);
            renderer->drawString("next GPU clock change.", false, x + 20, y + 70, 18, tsl::style::color::ColorText);
        });
        warning->setBoundaries(0, 0, tsl::cfg::FramebufferWidth, 90);
        this->listElement->addItem(warning);

        std::vector<NamedValue> volts = {NamedValue("Auto", 0)};
        for (u32 mv = 480; mv <= SKYCLK_GPU_VOLT_MAX_MV; mv += 5) {
            volts.emplace_back(std::to_string(mv) + "mV", mv);
        }

        static char labels[SKYCLK_GPU_VOLT_COUNT][16];
        for (u32 i = 0; i < SKYCLK_GPU_VOLT_COUNT; i++) {
            snprintf(labels[i], sizeof(labels[i]), "%u MHz", (unsigned)skyclkGpuVoltFreqsMhz[i]);
            this->addConfigButton((SkyClkConfigValue)(SkyClkConfigValue_GpuVolt_306 + i), labels[i], ValueRange(0, 0, 0, "mV", 1), values, volts,
                                  ValueThresholds(800, 840));
        }
    }
};
#endif
void MiscGui::listUI() {
    BaseMenuGui::refresh();

    this->listElement->addItem(new CompactCategoryHeader("Settings"));

    tsl::elm::ListItem *generalSubmenu = new tsl::elm::ListItem("General Settings");
    generalSubmenu->setClickListener([](u64 keys) {
        if (keys & HidNpadButton_A) {
            tsl::swapTo<GeneralSettingsSubMenuGui>();
            return true;
        }
        return false;
    });
    generalSubmenu->setValue(R_ARROW);
    this->listElement->addItem(generalSubmenu);
    #if 0
    tsl::elm::ListItem *voltSubmenu = new tsl::elm::ListItem("GPU Voltage Table");
    voltSubmenu->setClickListener([](u64 keys) {
        if (keys & HidNpadButton_A) {
            tsl::swapTo<GpuVoltTableSubMenuGui>();
            return true;
        }
        return false;
    });
    voltSubmenu->setValue(R_ARROW);
    this->listElement->addItem(voltSubmenu);
    #endif
    if (!lastItemName.empty()) {
        this->listElement->jumpToItem(lastItemName);
    }
    lastItemName = "";
}

std::string MiscGui::getJumpToItemName() {
    return "Settings";
}
