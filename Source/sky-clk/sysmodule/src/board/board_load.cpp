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

#include <battery.h>
#include <hocclk.h>
#include <minIni.h>
#include <switch.h>

#include "board.hpp"
#include "board_load.hpp"
#include "board_misc.hpp"

namespace board {

    void StartLoad() {}

    void ExitLoad() {}

    u32 GetPartLoad(HocClkPartLoad loadSource) {
        switch (loadSource) {
            case HocClkPartLoad_GPU:
            case HocClkPartLoad_CPUMax:
                return 0;
            case HocClkPartLoad_BAT: {
                BatteryChargeInfo info;
                batteryInfoGetChargeInfo(&info);
                return info.RawBatteryCharge;
            }
            case HocClkPartLoad_FAN:
                return GetFanLevel();
            default:
                ASSERT_ENUM_VALID(HocClkPartLoad, loadSource);
        }
        return 0;
    }

    void SetGpuSchedulingMode(GpuSchedulingMode mode, GpuSchedulingOverrideMethod method) {
        if (method == GpuSchedulingOverrideMethod_NvService) {
            return;
        }

        bool enabled = false;
        switch (mode) {
            case GpuSchedulingMode_DoNotOverride:
                break;
            case GpuSchedulingMode_Disabled:
                enabled = false;
                break;
            case GpuSchedulingMode_Enabled:
                enabled = true;
                break;
            default:
                ASSERT_ENUM_VALID(GpuSchedulingMode, mode);
        }

        if (method == GpuSchedulingOverrideMethod_Ini) {
            constexpr const char *IniPath = "sdmc:/atmosphere/config/system_settings.ini";
            constexpr const char *Section = "am.gpu";
            constexpr const char *Key = "gpu_scheduling_enabled";

            const char *value = enabled ? "u8!0x1" : "u8!0x0";

            ini_puts(Section, Key, value, IniPath);
        }
    }

}  // namespace board
