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

#include <atomic>

#include "../file/errors.hpp"
#include "../hos/nvdrv_s2.h"
#include "board.hpp"
#include "board_load.hpp"
#include "board_misc.hpp"

namespace board {

    namespace {
        constexpr u32 NvgpuIoctlPmuGetGpuLoad = 0x80044715;
        constexpr u32 GpuLoadSamples = 8;
        constexpr u64 GpuLoadPollNs = 16'666'000;

        Thread gpuLoadThread;
        bool gpuLoadThreadRunning = false;
        std::atomic<bool> gpuLoadExit{false};
        std::atomic<u32> gpuLoad{0};
        u32 gpuCtrlFd = 0;

        void GpuLoadThreadFunc(void *) {
            u32 samples[GpuLoadSamples] = { 0 };
            u32 index = 0;
            while (!gpuLoadExit.load(std::memory_order_relaxed)) {
                u32 sample = 0;
                if (R_SUCCEEDED(nvdrvS2Ioctl(gpuCtrlFd, NvgpuIoctlPmuGetGpuLoad, &sample))) {
                    samples[index++ % GpuLoadSamples] = sample;
                    u32 sum = 0;
                    for (u32 s : samples)
                        sum += s;
                    gpuLoad.store(sum / GpuLoadSamples, std::memory_order_relaxed);
                }
                svcSleepThread(GpuLoadPollNs);
            }
        }

        void StartGpuLoad() {
            Result rc = nvdrvS2Initialize();
            ASSERT_RESULT_OK(rc, "nvdrvS2Initialize");

            rc = nvdrvS2Open(&gpuCtrlFd, "/dev/nvhost-ctrl-gpu");
            ASSERT_RESULT_OK(rc, "nvdrvS2Open /dev/nvhost-ctrl-gpu");

            gpuLoadExit.store(false, std::memory_order_relaxed);
            rc = threadCreate(&gpuLoadThread, GpuLoadThreadFunc, nullptr, nullptr, 0x1000, 0x3F, -2);
            ASSERT_RESULT_OK(rc, "threadCreate");

            rc = threadStart(&gpuLoadThread);
            ASSERT_RESULT_OK(rc, "threadStart");
            gpuLoadThreadRunning = true;
        }

        void ExitGpuLoad() {
            if (!gpuLoadThreadRunning) {
                return;
            }
            
            gpuLoadExit.store(true, std::memory_order_relaxed);
            threadWaitForExit(&gpuLoadThread);
            threadClose(&gpuLoadThread);

            gpuLoadThreadRunning = false;
            
            nvdrvS2Close(gpuCtrlFd);
            nvdrvS2Exit();
        }
    }  // namespace

    void StartLoad() {
        StartGpuLoad();
    }

    void ExitLoad() {
        ExitGpuLoad();
    }

    u32 GetPartLoad(HocClkPartLoad loadSource) {
        switch (loadSource) {
            case HocClkPartLoad_GPU:
                return gpuLoad.load(std::memory_order_relaxed);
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
