/*
 *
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

#include <cstdio>

#include "misc_gui.h"

MiscGui::MiscGui() {
}

MiscGui::~MiscGui() {
}

void MiscGui::listUI() {
    BaseMenuGui::refresh();

    this->listElement->addItem(new tsl::elm::CategoryHeader("Safety"));

    /* Safety limits (thermal and voltage guards) are disabled on Switch 2 until
     * they are rebuilt for the new platform. */
    tsl::elm::ListItem *safetyItem = new tsl::elm::ListItem("Safety limits");
    safetyItem->setValue("Disabled");
    this->listElement->addItem(safetyItem);

    this->listElement->addItem(new tsl::elm::CategoryHeader("Plugin"));

    char version[64] = {};
    if (R_SUCCEEDED(hocclkIpcGetVersionString(version, sizeof(version)))) {
        tsl::elm::ListItem *versionItem = new tsl::elm::ListItem("Version:");
        versionItem->setValue(version);
        this->listElement->addItem(versionItem);
    }

    u32 apiVersion = 0;
    if (R_SUCCEEDED(hocclkIpcGetAPIVersion(&apiVersion))) {
        char apiBuf[16];
        snprintf(apiBuf, sizeof(apiBuf), "%u", apiVersion);
        tsl::elm::ListItem *apiItem = new tsl::elm::ListItem("API version:");
        apiItem->setValue(apiBuf);
        this->listElement->addItem(apiItem);
    }

}

std::string MiscGui::getJumpToItemName() {
    return "Settings";
}
