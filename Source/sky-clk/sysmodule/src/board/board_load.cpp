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
 *
 */

#include <battery.h>
#include <skyclk.h>
#include <minIni.h>
#include <switch.h>

#include <algorithm>
#include <atomic>

#include "../file/errors.hpp"
#include "../file/file_utils.hpp"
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

        constexpr u64 CpuSamplePeriodNs = 500'000'000;
        constexpr u32 CpuLoadMaxSlots = 8;

        constexpr u32 CpuLoadMaxCores = 6;
        constexpr u32 CpuLoadUnpinned = CpuLoadMaxSlots;

        Thread cpuLoadThreads[CpuLoadMaxSlots];
        u32 cpuLoadCoreIds[CpuLoadMaxSlots] = {};
        u32 cpuLoadThreadCount = 0;
        bool cpuLoadPinned = false;
        bool cpuLoadHasCore[CpuLoadMaxSlots] = {};
        std::atomic<bool> cpuLoadExit{false};
        std::atomic<u32> cpuLoadPerCore[CpuLoadUnpinned + 1];

        void CpuLoadThreadFunc(void *arg) {
            const u32 core = *static_cast<u32 *>(arg);
            while (!cpuLoadExit.load(std::memory_order_relaxed)) {
                u64 idleBefore = 0, idleAfter = 0;
                svcGetInfo(&idleBefore, InfoType_IdleTickCount, INVALID_HANDLE, -1);
                const u64 tickBefore = armGetSystemTick();
                svcSleepThread(CpuSamplePeriodNs);
                const u64 tickAfter = armGetSystemTick();
                svcGetInfo(&idleAfter, InfoType_IdleTickCount, INVALID_HANDLE, -1);

                const u64 total = tickAfter - tickBefore;
                const u64 idle = idleAfter - idleBefore;
                if (total == 0)
                    continue;

                const double busy = 1.0 - (static_cast<double>(idle) / static_cast<double>(total));
                cpuLoadPerCore[core].store(static_cast<u32>(std::clamp(busy * 1000.0, 0.0, 1000.0)), std::memory_order_relaxed);
            }
        }

        void StartCpuLoad() {
            cpuLoadExit.store(false, std::memory_order_relaxed);
            for (u32 i = 0; i <= CpuLoadUnpinned; i++)
                cpuLoadPerCore[i].store(0, std::memory_order_relaxed);
            for (u32 i = 0; i < CpuLoadMaxSlots; i++)
                cpuLoadHasCore[i] = false;
            cpuLoadPinned = false;
            cpuLoadThreadCount = 0;

            u64 coreMask = 0;
            if (R_FAILED(svcGetInfo(&coreMask, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0)))
                coreMask = 0;

            for (u32 core = 0; core < CpuLoadMaxSlots; core++) {
                if (!((coreMask >> core) & 1))
                    continue;
                
                cpuLoadCoreIds[cpuLoadThreadCount] = core;
                Result rc = threadCreate(&cpuLoadThreads[cpuLoadThreadCount], CpuLoadThreadFunc, &cpuLoadCoreIds[cpuLoadThreadCount], nullptr,
                                         0x1000, 0x20, static_cast<s32>(core));
                if (R_FAILED(rc))
                    continue;
                
                rc = threadStart(&cpuLoadThreads[cpuLoadThreadCount]);
                if (R_FAILED(rc)) {
                    threadClose(&cpuLoadThreads[cpuLoadThreadCount]);
                    continue;
                }
                
                cpuLoadHasCore[core] = true;
                cpuLoadThreadCount++;
            }
            cpuLoadPinned = cpuLoadThreadCount > 0;

            if (cpuLoadThreadCount == 0) {
                cpuLoadCoreIds[0] = CpuLoadUnpinned;
                Result rc = threadCreate(&cpuLoadThreads[0], CpuLoadThreadFunc, &cpuLoadCoreIds[0], nullptr, 0x1000, 0x20, -2);
                if (R_SUCCEEDED(rc))
                    rc = threadStart(&cpuLoadThreads[0]);
                if (R_FAILED(rc)) {
                    threadClose(&cpuLoadThreads[0]);
                    file::utils::LogLine("[load] cpu load unavailable: rc=%x", rc);
                    return;
                }
                cpuLoadThreadCount = 1;
            }
            file::utils::LogLine("[load] cpu load: %u sampler thread(s)", cpuLoadThreadCount);
        }

        void ExitCpuLoad() {
            if (!cpuLoadThreadCount) {
                return;
            }

            cpuLoadExit.store(true, std::memory_order_relaxed);
            for (u32 i = 0; i < cpuLoadThreadCount; i++) {
                threadWaitForExit(&cpuLoadThreads[i]);
                threadClose(&cpuLoadThreads[i]);
            }
            cpuLoadThreadCount = 0;
        }

        u32 CpuLoadMax() {
            if (!cpuLoadPinned)
                return cpuLoadPerCore[CpuLoadUnpinned].load(std::memory_order_relaxed);
            u32 busiest = 0;
            for (u32 core = 0; core < CpuLoadMaxCores; core++) {
                if (cpuLoadHasCore[core])
                    busiest = std::max(busiest, cpuLoadPerCore[core].load(std::memory_order_relaxed));
            }
            return busiest;
        }

        u32 CpuLoadCore(u32 core) {
            if (core >= CpuLoadMaxSlots || !cpuLoadHasCore[core])
                return SKYCLK_PART_LOAD_UNAVAILABLE;
            return cpuLoadPerCore[core].load(std::memory_order_relaxed);
        }
        constexpr u64 CpuHzPeriodNs = 1'000'000'000;
        Thread cpuHzThread;
        bool cpuHzRunning = false;
        std::atomic<bool> cpuHzExit{false};
        std::atomic<u32> cpuHzMeasured{0};

        u32 MeasureCpuHz() {
            u64 best = ~0ull;
            for (int t = 0; t < 3; ++t) {
                u64 x = 0, n = 5000;
                const u64 t0 = armGetSystemTick();
                __asm__ volatile(
                    "1:\n\t"
                    ".rept 40\n\t"
                    "add %0, %0, #1\n\t"
                    ".endr\n\t"
                    "subs %1, %1, #1\n\t"
                    "b.ne 1b"
                    : "+r"(x), "+r"(n) : : "cc");
                const u64 d = armGetSystemTick() - t0;
                if (d && d < best)
                    best = d;
            }
            return best == ~0ull ? 0u : static_cast<u32>(200000ull * armGetSystemTickFreq() / best);
        }

        void CpuHzThreadFunc(void *) {
            while (!cpuHzExit.load(std::memory_order_relaxed)) {
                cpuHzMeasured.store(MeasureCpuHz(), std::memory_order_relaxed);
                svcSleepThread(CpuHzPeriodNs);
            }
        }

        void StartCpuHz() {
            cpuHzExit.store(false, std::memory_order_relaxed);
            Result rc = threadCreate(&cpuHzThread, CpuHzThreadFunc, nullptr, nullptr, 0x1000, 0x20, -2);
            if (R_SUCCEEDED(rc))
                rc = threadStart(&cpuHzThread);
            if (R_FAILED(rc)) {
                threadClose(&cpuHzThread);
                file::utils::LogLine("[load] cpu hz unavailable: rc=%x", rc);
                return;
            }
            cpuHzRunning = true;
        }

        void ExitCpuHz() {
            if (!cpuHzRunning)
                return;
            cpuHzExit.store(true, std::memory_order_relaxed);
            threadWaitForExit(&cpuHzThread);
            threadClose(&cpuHzThread);
            cpuHzRunning = false;
        }
    }  // namespace

    void StartLoad() {
        StartGpuLoad();
        StartCpuLoad();
        StartCpuHz();
    }

    void ExitLoad() {
        ExitCpuHz();
        ExitCpuLoad();
        ExitGpuLoad();
    }

    u32 GetMeasuredCpuHz() {
        return cpuHzMeasured.load(std::memory_order_relaxed);
    }

    u32 GetPartLoad(SkyClkPartLoad loadSource) {
        if (loadSource >= SkyClkPartLoad_CPUCore0 && loadSource <= SkyClkPartLoad_CPUCore7)
            return CpuLoadCore(loadSource - SkyClkPartLoad_CPUCore0);

        switch (loadSource) {
            case SkyClkPartLoad_GPU:
                return gpuLoad.load(std::memory_order_relaxed);
            case SkyClkPartLoad_CPUMax:
                return CpuLoadMax();
            case SkyClkPartLoad_BAT: {
                BatteryChargeInfo info;
                batteryInfoGetChargeInfo(&info);
                return info.RawBatteryCharge;
            }
            case SkyClkPartLoad_FAN:
                return GetFanLevel();
            default:
                ASSERT_ENUM_VALID(SkyClkPartLoad, loadSource);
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
