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

#include <switch.h>

namespace board {

    namespace {
        constexpr u32 FanDeviceCode = 0x3D000001u;

        FanController fanController;
        bool fanOpen = false;
    }  // namespace

    void InitializeFan() {
        if (R_SUCCEEDED(fanInitialize())) {
            fanOpen = R_SUCCEEDED(fanOpenController(&fanController, FanDeviceCode));
        }
    }

    void ExitFan() {
        if (fanOpen) {
            fanControllerClose(&fanController);
            fanOpen = false;
        }
        fanExit();
    }

    u8 GetFanLevel() {
        float level = 0.0f;
        if (!fanOpen || R_FAILED(fanControllerGetRotationSpeedLevel(&fanController, &level)))
            return 255;

        if (level < 0.0f) level = 0.0f;
        if (level > 1.0f) level = 1.0f;
        return static_cast<u8>(level * 100.0f);
    }

}  // namespace board
