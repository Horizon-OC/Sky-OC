/*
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
 */


#include "about_gui.h"
#include "../format.h"
#include <tesla.hpp>
#include <string>
#include "cat.h"
#include "main_gui.h"
#include "ult_ext.h"

tsl::elm::ListItem* SpeedoItem = NULL;
tsl::elm::ListItem* IddqItem = NULL;
tsl::elm::ListItem* DramModule = NULL;
tsl::elm::ListItem* waferCordsItem = NULL;
tsl::elm::ListItem* creditsItem = NULL;
tsl::elm::ListItem* CpuCoreItems[8] = {};

#define R_ARROW "\u2192"

class CreditsSubMenu;

AboutGui::AboutGui()
{
    memset(strings, 0, sizeof(strings));
}

AboutGui::~AboutGui()
{
}

void AboutGui::listUI()
{
    BaseMenuGui::refresh();

    if (!this->context)
        return;


    this->listElement->addItem(
        new tsl::elm::CategoryHeader("Hardware Info")
    );

    SpeedoItem =
        new tsl::elm::ListItem("Speedo:");
    this->listElement->addItem(SpeedoItem);

    IddqItem =
        new tsl::elm::ListItem("IDDQ:");
    this->listElement->addItem(IddqItem);

    DramModule =
        new tsl::elm::ListItem("DRAM Module: ");
    this->listElement->addItem(DramModule);

    waferCordsItem =
        new tsl::elm::ListItem("Wafer Position:");
    this->listElement->addItem(waferCordsItem);

    this->listElement->addItem(
        new tsl::elm::CategoryHeader("CPU Load")
    );

    for (u32 core = 0; core < 8; core++) {
        char label[16];
        snprintf(label, sizeof(label), "Core %u", core);
        CpuCoreItems[core] = new tsl::elm::ListItem(label);
        this->listElement->addItem(CpuCoreItems[core]);
    }

    this->listElement->addItem(
        new tsl::elm::CategoryHeader("General Info")
    );

    char version[64] = {};
    if (R_SUCCEEDED(skyclkIpcGetVersionString(version, sizeof(version)))) {
        tsl::elm::ListItem *versionItem = new tsl::elm::ListItem("Plugin version:");
        versionItem->setValue(version);
        this->listElement->addItem(versionItem);
    }

    u32 apiVersion = 0;
    if (R_SUCCEEDED(skyclkIpcGetAPIVersion(&apiVersion))) {
        char apiBuf[16];
        snprintf(apiBuf, sizeof(apiBuf), "%u", apiVersion);
        tsl::elm::ListItem *apiItem = new tsl::elm::ListItem("API version:");
        apiItem->setValue(apiBuf);
        this->listElement->addItem(apiItem);
    }

    creditsItem = new tsl::elm::ListItem("Credits");
    creditsItem->setClickListener([](u64 keys) {
        if (keys & HidNpadButton_A) {
            tsl::swapTo<CreditsSubMenu>();
            return true;
        }
        return false;
    });
    creditsItem->setValue(R_ARROW);
    this->listElement->addItem(creditsItem);

    if (!lastItemName.empty()) {
        this->listElement->jumpToItem(lastItemName);
    }
    lastItemName = "";
}

void AboutGui::update()
{
    BaseMenuGui::update();
}

std::string AboutGui::getJumpToItemName() {
    return "About";
}

void AboutGui::refresh()
{
    BaseMenuGui::refresh();

    if (!this->context)
        return;
    // Format strings once per refresh. CPU/SOC only: the GPU words are not read yet.
    // The sysmodule leaves the fuse fields at zero until it has read them.
    if (this->context->speedos[SkyClkSpeedo_CPU] != 0) {
        sprintf(strings[0], "%u/%u", this->context->speedos[SkyClkSpeedo_CPU], this->context->speedos[SkyClkSpeedo_SOC]);
        sprintf(strings[1], "%u/%u", this->context->iddq[SkyClkSpeedo_CPU], this->context->iddq[SkyClkSpeedo_SOC]);
    } else {
        snprintf(strings[0], sizeof(strings[0]), "N/A");
        snprintf(strings[1], sizeof(strings[1]), "N/A");
    }
    SpeedoItem->setValue(strings[0]);
    IddqItem->setValue(strings[1]);
    DramModule->setValue(this->context->speedos[SkyClkSpeedo_CPU] != 0
        ? formatRamModule(this->context->dramID) : std::string("N/A"));

    sprintf(strings[2], "X: %d Y: %d", this->context->waferX, this->context->waferY);
    waferCordsItem->setValue(strings[2]);

    for (u32 core = 0; core < 8; core++) {
        const u32 load = this->context->partLoad[SkyClkPartLoad_CPUCore0 + core];
        if (load == SKYCLK_PART_LOAD_UNAVAILABLE) {
            CpuCoreItems[core]->setValue("N/A");
        } else {
            sprintf(strings[3 + core], "%u%%", load / 10);
            CpuCoreItems[core]->setValue(strings[3 + core]);
        }
    }

}

class CreditsSubMenu : public AboutGui {
    public:
        CreditsSubMenu() { }

        bool handleInput(u64 keysDown, u64 keysHeld, const HidTouchState &touchPos, HidAnalogStickState leftJoyStick,
                          HidAnalogStickState rightJoyStick) override {
            if (keysDown & KEY_B) {
                triggerExitFeedback();
                lastItemName = "Credits";
                tsl::swapTo<AboutGui>();
                return true;
            }
            return false;
        }

        /* This is needed because AboutGui::Refresh() dereferences pointers that get freed after swapTo is called. */
        void refresh() override {
            BaseMenuGui::refresh();
        }

    protected:
        ImageElement* CatImage = NULL;
        HideableCategoryHeader* CatHeader = NULL;
        HideableCustomDrawer* CatSpacer = NULL;
        int lightosClickCount = 0;

        void listUI() override {
            this->listElement->addItem(
                new tsl::elm::CategoryHeader("Developers")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Souldbminer")
            );

            // Create special clickable item for Lightos
            auto lightosItem = new tsl::elm::ListItem("Lightos_");
            lightosItem->setClickListener([this](u64 keys) -> bool {
                if (keys & HidNpadButton_A) {
                    lightosClickCount++;
                    if (lightosClickCount >= 10) {
                        if (CatImage != NULL) CatImage->setVisible(true);
                        if (CatHeader != NULL) CatHeader->setVisible(true);
                        if (CatSpacer != NULL) CatSpacer->setVisible(true);
                    }
                    return true;
                }
                return false;
            });
            this->listElement->addItem(lightosItem);

            // ---- Contributors ----
            this->listElement->addItem(
                new tsl::elm::CategoryHeader("Contributors")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Dom")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Blaise25")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("tetetete-ctrl")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("B3711")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("TDRR")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("MasaGratoR")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Miki1305")
            );

            // ---- Testers ----
            this->listElement->addItem(
                new tsl::elm::CategoryHeader("Testers")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Samybigio2011")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("arcdelta")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Happy")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Winnerboi77")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Blaise25")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("WE1ZARD")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Alvise")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("agjeococh")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("Frost")
            );

            // ---- Special Thanks ----
            this->listElement->addItem(
                new tsl::elm::CategoryHeader("Special Thanks")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("SciresM, hexkyz and Alula - Atmosphere CFW")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("KazushiMe - Switch OC Suite")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("hanai3Bi - Switch OC Suite & EOS")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("RetroNX - sys-clk")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("ppkantorski - Ultrahand")
            );

            this->listElement->addItem(
                new tsl::elm::ListItem("CtCaer - Hekate, L4T and Proper Timings")
            );

            // Create cat elements but hide them initially
            CatHeader = new HideableCategoryHeader("Cat");
            CatHeader->setVisible(false);
            this->listElement->addItem(CatHeader);

            CatImage = new ImageElement(CAT_DATA, CAT_WIDTH, CAT_HEIGHT);
            CatImage->setVisible(false);
            this->listElement->addItem(CatImage);

            CatSpacer = new HideableCustomDrawer(75);
            CatSpacer->setVisible(false);
            this->listElement->addItem(CatSpacer);
        }

};
