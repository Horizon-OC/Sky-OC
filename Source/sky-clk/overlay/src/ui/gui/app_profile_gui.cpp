/*
 * Copyright (c) Souldbminer, Lightos_ and Horizon OC Contributors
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


#include "ult_ext.h"
#include "app_profile_gui.h"

#include "../format.h"
#include "fatal_gui.h"
#include "labels.h"
AppProfileGui::AppProfileGui(std::uint64_t applicationId, HocClkTitleProfileList* profileList)
{
    this->applicationId = applicationId;
    this->profileList = profileList;
}

AppProfileGui::~AppProfileGui()
{
    delete this->profileList;
}

void AppProfileGui::openFreqChoiceGui(tsl::elm::ListItem* listItem, HocClkProfile profile, HocClkModule module)
{
    std::uint32_t hzList[HOCCLK_FREQ_LIST_MAX];
    std::uint32_t hzCount;
    Result rc = hocclkIpcGetFreqList(module, &hzList[0], HOCCLK_FREQ_LIST_MAX, &hzCount);
    if(R_FAILED(rc))
    {
        FatalGui::openWithResultCode("hocclkIpcGetFreqList", rc);
        return;
    }
    // Per-SoC voltage labels were tied to the KIP config payload; none are shown on S2 for now.
    std::map<uint32_t, std::string> labels = {};
    const RamDisplayUnit memUnit = RamDisplayUnit_MHz;

    tsl::changeTo<FreqChoiceGui>(this->profileList->mhzMap[profile][module] * 1000000, hzList, hzCount, module, [this, listItem, profile, module, memUnit](std::uint32_t hz) {
        this->profileList->mhzMap[profile][module] = hz / 1000000;
        std::uint32_t mhz = this->profileList->mhzMap[profile][module];
        listItem->setValue(module == HocClkModule_MEM ? formatListFreqMem(mhz, memUnit) : formatListFreqMHz(mhz));
        Result rc = hocclkIpcSetProfiles(this->applicationId, this->profileList);
        if(R_FAILED(rc))
        {
            FatalGui::openWithResultCode("hocclkIpcSetProfiles", rc);
            return false;
        }

        return true;
    }, true, labels
    );
}

void AppProfileGui::openValueChoiceGui(
    tsl::elm::ListItem* listItem,
    std::uint32_t currentValue,
    const ValueRange& range,
    const std::string& categoryName,
    ValueChoiceListener listener,
    const ValueThresholds& thresholds,
    bool enableThresholds,
    const std::map<std::uint32_t, std::string>& labels,
    const std::vector<NamedValue>& namedValues,
    bool showDefaultValue
)
{
    tsl::changeTo<ValueChoiceGui>(
        currentValue,
        range,
        categoryName,
        listener,
        thresholds,
        enableThresholds,
        labels,
        namedValues,
        showDefaultValue,
        true
    );
}

void AppProfileGui::addModuleListItem(HocClkProfile profile, HocClkModule module)
{
    tsl::elm::ListItem* listItem = new tsl::elm::ListItem(hocclkFormatModule(module, true));
    const RamDisplayUnit memUnit = RamDisplayUnit_MHz;
    std::uint32_t mhz = this->profileList->mhzMap[profile][module];
    listItem->setValue(module == HocClkModule_MEM ? formatListFreqMem(mhz, memUnit) : formatListFreqMHz(mhz));
    listItem->setClickListener([this, listItem, profile, module, memUnit](u64 keys) {
        if((keys & HidNpadButton_A) == HidNpadButton_A)
        {
            this->openFreqChoiceGui(listItem, profile, module);
            return true;
        }
        else if((keys & HidNpadButton_Y) == HidNpadButton_Y)
        {
            // Reset to "Default" (0 MHz)
            this->profileList->mhzMap[profile][module] = 0;
            listItem->setValue(module == HocClkModule_MEM ? formatListFreqMem(0, memUnit) : formatListFreqMHz(0));

            Result rc = hocclkIpcSetProfiles(this->applicationId, this->profileList);
            if(R_FAILED(rc))
            {
                FatalGui::openWithResultCode("hocclkIpcSetProfiles", rc);
                return false;
            }
            return true;
        }
        return false;
    });
    this->listElement->addItem(listItem);
}

void AppProfileGui::addModuleListItemToggle(HocClkProfile profile, HocClkModule module)
{
    const char* moduleName = hocclkFormatModule(module, true);
    std::uint32_t currentValue = this->profileList->mhzMap[profile][module];

    tsl::elm::ToggleListItem* toggle = new tsl::elm::ToggleListItem(moduleName, currentValue != 0);

    toggle->setStateChangedListener([this, profile, module](bool state) {
        this->profileList->mhzMap[profile][module] = state ? 1 : 0;

        Result rc = hocclkIpcSetProfiles(this->applicationId, this->profileList);
        if(R_FAILED(rc))
        {
            FatalGui::openWithResultCode("hocclkIpcSetProfiles", rc);
        }
    });

    this->listElement->addItem(toggle);
}

std::string AppProfileGui::formatValueDisplay(
    std::uint32_t value,
    const std::vector<NamedValue>& namedValues,
    const std::string& suffix,
    std::uint32_t divisor,
    int decimalPlaces
)
{
    if (value == 0) {
        return FREQ_DEFAULT_TEXT;
    }

    if (!namedValues.empty()) {
        for (const auto& namedValue : namedValues) {
            if (namedValue.value == value) {
                return namedValue.name;
            }
        }
    }

    char buf[32];
    if (decimalPlaces > 0) {
        double displayValue = (double)value / divisor;
        snprintf(buf, sizeof(buf), "%.*f%s", decimalPlaces, displayValue, suffix.c_str());
    } else {
        snprintf(buf, sizeof(buf), "%u%s", value / divisor, suffix.c_str());
    }
    return std::string(buf);
}

void AppProfileGui::addModuleListItemValue(
    HocClkProfile profile,
    HocClkModule module,
    const std::string& categoryName,
    std::uint32_t min,
    std::uint32_t max,
    std::uint32_t step,
    const std::string& suffix,
    std::uint32_t divisor,
    int decimalPlaces,
    ValueThresholds thresholds,
    std::vector<NamedValue> namedValues,
    bool showDefaultValue
)
{
    tsl::elm::ListItem* listItem =
        new tsl::elm::ListItem(hocclkFormatModule(module, true));
    std::uint32_t storedValue = this->profileList->mhzMap[profile][module];

    listItem->setValue(this->formatValueDisplay(storedValue, namedValues, suffix, divisor, decimalPlaces));

    listItem->setClickListener(
        [this,
         listItem,
         profile,
         module,
         categoryName,
         min,
         max,
         step,
         suffix,
         divisor,
         decimalPlaces,
         thresholds,
         namedValues,
         showDefaultValue](u64 keys)
        {
            if ((keys & HidNpadButton_A) == HidNpadButton_A)
            {
                std::uint32_t currentValue =
                    this->profileList->mhzMap[profile][module] * divisor;
                ValueRange range(
                    min,
                    max,
                    step,
                    suffix,
                    divisor,
                    decimalPlaces
                );
                this->openValueChoiceGui(
                    listItem,
                    currentValue,
                    range,
                    categoryName,
                    [this, listItem, profile, module, divisor, suffix, decimalPlaces, thresholds, namedValues](std::uint32_t value) -> bool
                    {
                        this->profileList->mhzMap[profile][module] = value / divisor;
                        listItem->setValue(this->formatValueDisplay(value / divisor, namedValues, suffix, divisor, decimalPlaces));

                        Result rc =
                            hocclkIpcSetProfiles(this->applicationId,
                                                 this->profileList);
                        if (R_FAILED(rc))
                        {
                            FatalGui::openWithResultCode(
                                "hocclkIpcSetProfiles", rc);
                            return false;
                        }
                        return true;
                    },
                    thresholds,
                    false,
                    {},
                    namedValues,
                    showDefaultValue
                );
                return true;
            }
            else if ((keys & HidNpadButton_Y) == HidNpadButton_Y)
            {
                this->profileList->mhzMap[profile][module] = 0;
                listItem->setValue(FREQ_DEFAULT_TEXT);
                Result rc =
                    hocclkIpcSetProfiles(this->applicationId,
                                         this->profileList);
                if (R_FAILED(rc))
                {
                    FatalGui::openWithResultCode("hocclkIpcSetProfiles", rc);
                    return false;
                }
                return true;
            }
            return false;
        });
    this->listElement->addItem(listItem);
}

class GovernorProfileSubMenuGui : public BaseMenuGui {
    uint64_t applicationId;
    HocClkTitleProfileList* profileList;
    HocClkProfile profile;
public:
    GovernorProfileSubMenuGui(uint64_t appId, HocClkTitleProfileList* pList, HocClkProfile prof)
        : applicationId(appId), profileList(pList), profile(prof) {}

    bool handleInput(u64 keysDown, u64 keysHeld, const HidTouchState &touchPos, HidAnalogStickState leftJoyStick,
                      HidAnalogStickState rightJoyStick) override {
        return false;
    }

    void listUI() override {
        BaseMenuGui::refresh(); // get latest context
        if(!this->context)
            return;
        this->listElement->addItem(new tsl::elm::CategoryHeader("Governor"));

        static constexpr struct { const char* label; int shift; } kAll[] = {
            {"CPU", 0}, {"GPU", 8}, {"VRR", 16}
        };
        // VRR governor row needs the display overwrite config, which is not available on S2 yet.
        int count = 2;

        for (int i = 0; i < count; i++) {
            u8 cur = (this->profileList->mhzMap[this->profile][HocClkModule_Governor] >> kAll[i].shift) & 0xFF;
            auto* bar = new tsl::elm::NamedStepTrackBar(
                "", {"Do Not Override", "Disabled", "Enabled"},
                true, kAll[i].label
            );
            bar->setProgress(cur);
            int shift = kAll[i].shift;
            bar->setValueChangedListener([this, shift](u8 value) {
                u32& packed = this->profileList->mhzMap[this->profile][HocClkModule_Governor];
                packed = (packed & ~(0xFFu << shift)) | ((u32)value << shift);
                Result rc = hocclkIpcSetProfiles(this->applicationId, this->profileList);
                if (R_FAILED(rc)) FatalGui::openWithResultCode("hocclkIpcSetProfiles", rc);
            });
            this->listElement->addItem(bar);
        }
    }
};

void AppProfileGui::addGovernorSection(HocClkProfile profile) {
    auto* item = new tsl::elm::ListItem("Governor");
    item->setValue("→"); // Right arrow
    item->setClickListener([this, profile](u64 keys) {
        if (keys & HidNpadButton_A) {
            tsl::changeTo<GovernorProfileSubMenuGui>(
                this->applicationId, this->profileList, profile
            );
            return true;
        }
        return false;
    });
    this->listElement->addItem(item);
}

void AppProfileGui::addProfileUI(HocClkProfile profile)
{
    BaseMenuGui::refresh();
    if(!this->context)
        return;
    if(profile == HocClkProfile_HandheldCharging)
        return;
    this->listElement->addItem(new tsl::elm::CategoryHeader(hocclkFormatProfile(profile, true) + std::string(" ") + ult::DIVIDER_SYMBOL + "  Reset"));
    this->addModuleListItem(profile, HocClkModule_CPU);
    this->addModuleListItem(profile, HocClkModule_GPU);
    this->addModuleListItem(profile, HocClkModule_MEM);
    // Display refresh-rate overrides were removed with the config payload (MaxDisplayClockH / OverwriteRefreshRate).
    this->addGovernorSection(profile);
}

void AppProfileGui::listUI()
{
    this->addProfileUI(HocClkProfile_Docked);
    this->addProfileUI(HocClkProfile_Handheld);
    this->addProfileUI(HocClkProfile_HandheldCharging);
    this->addProfileUI(HocClkProfile_HandheldChargingOfficial);
    this->addProfileUI(HocClkProfile_HandheldChargingUSB);
}

void AppProfileGui::changeTo(std::uint64_t applicationId)
{
    HocClkTitleProfileList* profileList = new HocClkTitleProfileList;
    Result rc = hocclkIpcGetProfiles(applicationId, profileList);
    if(R_FAILED(rc))
    {
        delete profileList;
        FatalGui::openWithResultCode("hocclkIpcGetProfiles", rc);
        return;
    }

    tsl::swapTo<AppProfileGui>(applicationId, profileList);
}

void AppProfileGui::update()
{
    BaseMenuGui::update();

    if((this->context && this->applicationId != this->context->applicationId) &&  this->applicationId != HOCCLK_GLOBAL_PROFILE_TID)
    {
        tsl::changeTo<FatalGui>(
            "Application changed\n\n"
            "\n"
            "The running application changed\n\n"
            "while editing was going on.",
            ""
        );
    }
}

std::string AppProfileGui::getJumpToItemName() {
    return this->applicationId == HOCCLK_GLOBAL_PROFILE_TID ? "Edit Global Profile" : "Edit App Profile";
}
