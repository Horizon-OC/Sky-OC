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

/* --------------------------------------------------------------------------
 * "THE BEER-WARE LICENSE" (Revision 42):
 * <p-sam@d3vs.net>, <natinusala@gmail.com>, <m4x@m4xw.net>
 * wrote this file. As long as you retain this notice you can do whatever you
 * want with this stuff. If you meet any of us some day, and you think this
 * stuff is worth it, you can buy us a beer in return.  - The sys-clk authors
 * --------------------------------------------------------------------------
 */

#include "../format.h"
#include "fatal_gui.h"
#include "freq_choice_gui.h"
#include "ult_ext.h"

FreqChoiceGui::FreqChoiceGui(std::uint32_t selectedHz, std::uint32_t *hzList, std::uint32_t hzCount, HocClkModule module, FreqChoiceListener listener,
                             bool checkMax, std::map<uint32_t, std::string> labels) {
    this->selectedHz = selectedHz;
    this->hzList = hzList;
    this->hzCount = hzCount;
    this->module = module;
    this->listener = listener;
    this->checkMax = checkMax;
    this->labels = labels;
}

FreqChoiceGui::~FreqChoiceGui() {
}

tsl::elm::ListItem *FreqChoiceGui::createFreqListItem(std::uint32_t hz, bool selected) {
    std::string text;
    if (module == HocClkModule_MEM)
        text = formatListFreqHzMem(hz, RamDisplayUnit_MHz);
    else
        text = formatListFreqHz(hz);

    std::string rightText = "";
    auto it = labels.find(hz);
    if (it != labels.end())
        rightText = it->second;

    if (selected)
        const_cast<std::string &>(rightText) = "";

    tsl::elm::ListItem *listItem = new tsl::elm::ListItem(text, rightText, false);

    // Make annotation grey
    if (!rightText.empty() && !selected)
        listItem->setValueColor(tsl::Color(180, 180, 180, 255));
    else if (selected)
        listItem->setValueColor(tsl::infoTextColor);

    listItem->setClickListener([this, hz](u64 keys) {
        if ((keys & HidNpadButton_A) == HidNpadButton_A && this->listener) {
            if (this->listener(hz)) {
                tsl::goBack();
            }
            return true;
        }
        return false;
    });

    return listItem;
}

void FreqChoiceGui::listUI() {
    // Header based on CPU/GPU/MEM module
    std::string moduleName = hocclkFormatModule(this->module, false);
    this->listElement->addItem(new tsl::elm::CategoryHeader(moduleName));

    // Default option
    this->listElement->addItem(this->createFreqListItem(0, this->selectedHz == 0));

    for (std::uint32_t i = 0; i < this->hzCount; i++) {
        std::uint32_t hz = this->hzList[i];
        uint32_t mhz = hz / 1000000;

        // Per-SoC/config max-clock filtering was removed with the KIP/config payloads.
        // Safety coloring is disabled until the S2 limits are re-done.

        if (moduleName == "mem" && mhz <= 600)
            continue;

        this->listElement->addItem(this->createFreqListItem(hz, (mhz == this->selectedHz / 1000000)));
    }

    this->listElement->jumpToItem("", "");
}
