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
#pragma once
#include <string>
#include <vector>

#include "base_menu_gui.h"
#include "value_choice_gui.h"

class MiscGui : public BaseMenuGui {
    public:
    MiscGui();
    ~MiscGui();
    void listUI() override;
    std::string getJumpToItemName() override;

    protected:
    void addConfigToggle(SkyClkConfigValue configVal, const u64 *values);
    void addConfigButton(SkyClkConfigValue configVal, const char *label, const ValueRange &range, const u64 *values,
                         const std::vector<NamedValue> &named = {}, const ValueThresholds &thresholds = ValueThresholds());
};
