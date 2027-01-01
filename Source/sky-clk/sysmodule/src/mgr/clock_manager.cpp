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

/* --------------------------------------------------------------------------
 * "THE BEER-WARE LICENSE" (Revision 42):
 * <p-sam@d3vs.net>, <natinusala@gmail.com>, <m4x@m4xw.net>
 * wrote this file. As long as you retain this notice you can do whatever you
 * want with this stuff. If you meet any of us some day, and you think this
 * stuff is worth it, you can buy us a beer in return.  - The sys-clk authors
 * --------------------------------------------------------------------------
 */

#include <crc32.h>
#include <cstdio>
#include <cstring>

#include "../board/board.hpp"
#include "../board/board_load.hpp"
#include "../board/board_volt.hpp"
#include "../file/config.hpp"
#include "../file/errors.hpp"
#include "../file/file_utils.hpp"
#include "../hos/process_management.hpp"
#include "../util/lockable_mutex.h"
#include "clock_manager.hpp"
#include "governor.hpp"


#define HOSPPC_HAS_BOOST (hosversionAtLeast(7, 0, 0))

namespace mgr {

    constexpr std::uint32_t DisplayRefreshRateHz = 60;

    bool gRunning = false;
    LockableMutex gContextMutex;
    SkyClkContext gContext = {};
    FreqTable gFreqTable[SkyClkModule_EnumMax];
    std::uint64_t gLastTempLogNs = 0;
    std::uint64_t gLastFreqLogNs = 0;
    std::uint64_t gLastPowerLogNs = 0;
    std::uint64_t gLastCsvWriteNs = 0;

    bool IsAssignableHz(SkyClkModule module, std::uint32_t hz) {
        switch (module) {
            // case SkyClkModule_CPU:
            //     return hz >= 500000000;
            // case SkyClkModule_MEM:
            //     return hz >= 665600000;
            default:
                return true;
        }
    }

    std::uint32_t GetMaxAllowedHz(SkyClkModule module, SkyClkProfile profile) {
        constexpr std::uint32_t Uncapped = ~0u;

        if (file::config::GetConfigValue(SkyClkConfigValue_UncappedClocks)) {
            return Uncapped;
        }

        switch (profile) {
            case SkyClkProfile_Handheld:
                /* On battery */
                if (module == SkyClkModule_GPU) {
                    return 612000000;
                }
                if (module == SkyClkModule_CPU) {
                    return 1523200000;
                }
                break;
            case SkyClkProfile_HandheldCharging:
            case SkyClkProfile_HandheldChargingUSB:
                if (module == SkyClkModule_GPU) {
                    return 816000000;
                }
                break;
            default:
                break;
        }
        return Uncapped;
    }

    std::uint32_t GetNearestHz(SkyClkModule module, std::uint32_t inHz, std::uint32_t maxHz) {
        if (gFreqTable[module].count == 0) {
            return inHz;
        }

        std::uint32_t *freqs = &gFreqTable[module].list[0];
        size_t count = gFreqTable[module].count - 1;

        size_t i = 0;
        while (i < count) {
            if (maxHz > 0 && freqs[i] >= maxHz) {
                break;
            }
            if (inHz <= ((std::uint64_t)freqs[i] + freqs[i + 1]) / 2) {
                break;
            }
            i++;
        }

        return freqs[i];
    }

    void ResetToStockClocks() {
        board::ResetToStockCpu();

        board::ResetToStockGpu();
    }

    bool ConfigIntervalTimeout(SkyClkConfigValue intervalMsConfigValue, std::uint64_t ns, std::uint64_t *lastLogNs) {
        std::uint64_t logInterval = file::config::GetConfigValue(intervalMsConfigValue) * 1000000ULL;
        bool shouldLog = logInterval && ((ns - *lastLogNs) > logInterval);

        if (shouldLog) {
            *lastLogNs = ns;
        }

        return shouldLog;
    }

    void RefreshFreqTableRow(SkyClkModule module) {
        std::scoped_lock lock{ gContextMutex };

        std::uint32_t freqs[SKYCLK_FREQ_LIST_MAX];
        std::uint32_t count;

        file::utils::LogLine("[mgr] %s freq list refresh", board::GetModuleName(module, true));
        board::GetFreqList(module, &freqs[0], SKYCLK_FREQ_LIST_MAX, &count);

        std::uint32_t *hz = &gFreqTable[module].list[0];
        gFreqTable[module].count = 0;

        for (std::uint32_t i = 0; i < count; i++) {
            if (!IsAssignableHz(module, freqs[i])) {
                continue;
            }

            *hz = freqs[i];
            file::utils::LogLine("[mgr] %02u - %u - %u.%u MHz", gFreqTable[module].count, *hz, *hz / 1000000, *hz / 100000 - *hz / 1000000 * 10);

            gFreqTable[module].count++;
            hz++;
        }

        file::utils::LogLine("[mgr] count = %u", gFreqTable[module].count);
    }

    u32 ClampGpuVoltage(u32 voltage) {
        static const u32 maxGpuVoltage = 960;
        return std::min(voltage, maxGpuVoltage);
    }

    u32 GetCurrentNearestFrequency(SkyClkModule module) {
        /* Target freq may not match actual frequency so don't even bother with that. */
        u32 hz = board::GetHz(module);
        u32 maxHz = GetMaxAllowedHz(module, gContext.profile);
        return GetNearestHz(module, hz, maxHz);
    }

    u32 GetNearestOverrideHz(SkyClkModule module) {
        u32 targetHz = gContext.overrideFreqs[module];
        if (!targetHz) {
            targetHz = file::config::GetAutoClockHz(gContext.applicationId, module, gContext.profile, false);
            if (!targetHz) {
                targetHz = file::config::GetAutoClockHz(SKYCLK_GLOBAL_PROFILE_TID, module, gContext.profile, false);
            }
        }

        if (targetHz) {
            targetHz = GetNearestHz(module, targetHz, GetMaxAllowedHz(module, gContext.profile));
        }

        return targetHz;
    }

    void HandleFreqReset(SkyClkModule module, bool isBoost, bool didHijackPcv) {
        switch (module) {
            case SkyClkModule_CPU:
                if (!(isBoost || (file::config::GetConfigValue(SkyClkConfigValue_OverwriteBoostMode) && isBoost)))
                    board::ResetToStockCpu();
                break;
            case SkyClkModule_GPU:
                board::ResetToStockGpu();
                break;
            case SkyClkModule_MEM:
                board::ResetToStockMem();
                if (!didHijackPcv) {
                    didHijackPcv = true;
                }
                break;
            default:
                break;
        }
    }

    /* Memory frequency gets reset when starting a game during boost mode, this reapplies it. */
    void GameStartMemWar() {
        u32 targetRamHz = GetNearestOverrideHz(SkyClkModule_MEM);
        if (!targetRamHz) {
            return;
        }

        u32 nearestFreq = GetCurrentNearestFrequency(SkyClkModule_MEM);

        if (targetRamHz > nearestFreq) {
            board::SetHz(SkyClkModule_MEM, targetRamHz);
        } else if (targetRamHz < nearestFreq) {
            board::SetHz(SkyClkModule_MEM, targetRamHz);
        }
    }

    void SetClocks(bool isBoost) {
        std::uint32_t targetHz = 0;
        std::uint32_t maxHz = 0;
        std::uint32_t nearestHz = 0;
        static bool prepareBoostExit = false;

        bool didHijackPcv = false;
        bool skipCpuDueToBoost = isBoost && !file::config::GetConfigValue(SkyClkConfigValue_OverwriteBoostMode);
        if (skipCpuDueToBoost) {
            board::SetHz(SkyClkModule_CPU, board::GetHz(SkyClkModule_CPU));
            prepareBoostExit = true;
            GameStartMemWar();
            return;  // Return if we aren't overwriting boost mode
        }

        if (prepareBoostExit) {
            board::SetHz(SkyClkModule_CPU, board::GetHz(SkyClkModule_CPU));
            prepareBoostExit = false;
        }

        bool returnRaw = false;  // Return a value scaled to MHz instead of raw value
        for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
            u32 oldHz = board::GetHz((SkyClkModule)module);  // Get Old hz (used primarily for DVFS Logic)

            if (module > SkyClkModule_MEM)
                returnRaw = true;
            else
                returnRaw = false;
            targetHz = gContext.overrideFreqs[module];
            if (!targetHz) {
                targetHz = file::config::GetAutoClockHz(gContext.applicationId, (SkyClkModule)module, gContext.profile, returnRaw);
                if (!targetHz)
                    targetHz = file::config::GetAutoClockHz(SKYCLK_GLOBAL_PROFILE_TID, (SkyClkModule)module, gContext.profile, returnRaw);
            }

            if (module == SkyClkModule_Governor) {
                mgr::HandleGovernor(targetHz);
            }

            bool noCPU = mgr::isCpuGovernorEnabled;
            bool noGPU = mgr::isGpuGovernorEnabled;
            bool noDisp = mgr::isVRREnabled;
            if (noDisp && module == SkyClkModule_Display)
                continue;


            // The modules above MEM require special handling
            if (module > SkyClkModule_MEM) {
                continue;
            }

            if ((skipCpuDueToBoost || noCPU) && module == SkyClkModule_CPU)
                continue;
            if (noGPU && module == SkyClkModule_GPU)
                continue;

            if (targetHz) {
                maxHz = GetMaxAllowedHz((SkyClkModule)module, gContext.profile);
                nearestHz = GetNearestHz((SkyClkModule)module, targetHz, maxHz);

                if (nearestHz != gContext.freqs[module]) {
                    file::utils::LogLine("[mgr] %s clock set : %u.%u MHz (target = %u.%u MHz)", board::GetModuleName((SkyClkModule)module, true),
                                       nearestHz / 1000000, nearestHz / 100000 - nearestHz / 1000000 * 10, targetHz / 1000000,
                                       targetHz / 100000 - targetHz / 1000000 * 10);

                    // The logic MUST be done in this order otherwise you WILL get crashes
                    if (module == SkyClkModule_MEM && targetHz > oldHz) {
                    }

                    board::SetHz((SkyClkModule)module, nearestHz);
                    gContext.freqs[module] = nearestHz;

                    if (module < SkyClkModuleStable_EnumMax) {
                        gContext.stable.freqs[module] = nearestHz;
                    }

                    if (module == SkyClkModule_MEM && targetHz < oldHz) {
                    }

                }
            } else {
                HandleFreqReset((SkyClkModule)module, isBoost, didHijackPcv);
            }
        }
    }

    bool RefreshContext() {
        bool hasChanged = false;

        std::uint32_t mode = 0;
        Result rc = apmExtGetCurrentPerformanceConfiguration(&mode);
        ASSERT_RESULT_OK(rc, "apmExtGetCurrentPerformanceConfiguration");

        std::uint64_t applicationId = hos::GetCurrentApplicationId();
        if (applicationId != gContext.applicationId) {
            file::utils::LogLine("[mgr] TitleID change: %016lX", applicationId);
            gContext.applicationId = applicationId;
            hasChanged = true;
        }

        SkyClkProfile profile = board::GetProfile();
        if (profile != gContext.profile) {
            file::utils::LogLine("[mgr] Profile change: %s", board::GetProfileName(profile, true));
            gContext.profile = profile;
            hasChanged = true;
        }

        // restore clocks to stock values on app or profile change
        if (hasChanged) {
            board::ResetToStock();
            WaitForNextTick();
        }

        std::uint32_t hz = 0;
        for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
            hz = board::GetHz((SkyClkModule)module);
            if (hz != 0 && hz != gContext.freqs[module]) {
                file::utils::LogLine("[mgr] %s clock change: %u.%u MHz", board::GetModuleName((SkyClkModule)module, true), hz / 1000000,
                                   hz / 100000 - hz / 1000000 * 10);
                gContext.freqs[module] = hz;

                if (module < SkyClkModuleStable_EnumMax) {
                    gContext.stable.freqs[module] = hz;
                }
                hasChanged = true;
            }

            hz = file::config::GetOverrideHz((SkyClkModule)module);
            if (hz != gContext.overrideFreqs[module]) {
                if (hz) {
                    file::utils::LogLine("[mgr] %s override change: %u.%u MHz", board::GetModuleName((SkyClkModule)module, true), hz / 1000000,
                                       hz / 100000 - hz / 1000000 * 10);
                }
                gContext.overrideFreqs[module] = hz;

                if (module < SkyClkModuleStable_EnumMax) {
                    gContext.stable.overrideFreqs[module] = hz;
                }
                hasChanged = true;
            }
        }

        std::uint64_t ns = armTicksToNs(armGetSystemTick());

        // temperatures do not and should not force a refresh, hasChanged untouched
        std::uint32_t millis = 0;
        bool shouldLogTemp = ConfigIntervalTimeout(SkyClkConfigValue_TempLogIntervalMs, ns, &gLastTempLogNs);
        for (unsigned int sensor = 0; sensor < SkyClkThermalSensor_EnumMax; sensor++) {
            millis = board::GetTemperatureMilli((SkyClkThermalSensor)sensor);
            if (shouldLogTemp) {
                file::utils::LogLine("[mgr] %s temp: %u.%u °C", board::GetThermalSensorName((SkyClkThermalSensor)sensor, true), millis / 1000,
                                   (millis - millis / 1000 * 1000) / 100);
            }
            gContext.temps[sensor] = millis;

            if (sensor < SkyClkThermalSensorStable_EnumMax) {
                gContext.stable.temps[sensor] = millis;
            }
        }

        // power stats do not and should not force a refresh, hasChanged untouched
        std::int32_t mw = 0;
        bool shouldLogPower = ConfigIntervalTimeout(SkyClkConfigValue_PowerLogIntervalMs, ns, &gLastPowerLogNs);
        for (unsigned int sensor = 0; sensor < SkyClkPowerSensor_EnumMax; sensor++) {
            mw = board::GetPowerMw((SkyClkPowerSensor)sensor);
            if (shouldLogPower) {
                file::utils::LogLine("[mgr] Power %s: %d mW", board::GetPowerSensorName((SkyClkPowerSensor)sensor, false), mw);
            }
            gContext.power[sensor] = mw;

            if (sensor < SkyClkPowerSensorStable_EnumMax) {
                gContext.stable.power[sensor] = mw;
            }
        }

        // real freqs do not and should not force a refresh, hasChanged untouched
        std::uint32_t realHz = 0;
        bool shouldLogFreq = ConfigIntervalTimeout(SkyClkConfigValue_FreqLogIntervalMs, ns, &gLastFreqLogNs);
        for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
            const bool isDisplay = module == SkyClkModule_Display;
            if (isDisplay) {
                realHz = DisplayRefreshRateHz;
            } else {
                if (module == SkyClkModule_CPU)
                    realHz = board::GetMeasuredCpuHz();
                else
                    realHz = (module == SkyClkModule_GPU || module == SkyClkModule_MEM) ? board::GetHz((SkyClkModule)module) : 0;
            }
            if (shouldLogFreq) {
                if (isDisplay) {
                    file::utils::LogLine("[mgr] %s real freq: %u Hz", board::GetModuleName((SkyClkModule)module, true), realHz);
                } else {
                    file::utils::LogLine("[mgr] %s real freq: %u.%u MHz", board::GetModuleName((SkyClkModule)module, true), realHz / 1000000,
                                       realHz / 100000 - realHz / 1000000 * 10);
                }
            }
            gContext.realFreqs[module] = realHz;

            if (module < SkyClkModuleStable_EnumMax) {
                gContext.stable.realFreqs[module] = realHz;
            }
        }

        // ram load do not and should not force a refresh, hasChanged untouched
        for (unsigned int loadSource = 0; loadSource < SkyClkPartLoad_EnumMax; loadSource++) {
            gContext.partLoad[loadSource] = board::GetPartLoad((SkyClkPartLoad)loadSource);

            if (loadSource < SkyClkPartLoadStable_EnumMax) {
                gContext.stable.partLoad[loadSource] = board::GetPartLoad((SkyClkPartLoad)loadSource);
            }
        }

        for (unsigned int voltageSource = 0; voltageSource < SkyClkVoltage_EnumMax; voltageSource++) {
            gContext.voltages[voltageSource] = board::GetVoltage((SkyClkVoltage)voltageSource);

            if (voltageSource < SkyClkVoltageStable_EnumMax) {
                gContext.stable.voltages[voltageSource] = board::GetVoltage((SkyClkVoltage)voltageSource);
            }
        }

        if (ConfigIntervalTimeout(SkyClkConfigValue_CsvWriteIntervalMs, ns, &gLastCsvWriteNs)) {
            file::utils::WriteContextToCsv(&gContext);
        }

        // this->context->maxDisplayFreq = board::GetHighestDockedDisplayRate();
        u32 targetHz = gContext.overrideFreqs[SkyClkModule_Display];
        if (!targetHz) {
            targetHz = file::config::GetAutoClockHz(gContext.applicationId, SkyClkModule_Display, gContext.profile, true);
            if (!targetHz)
                targetHz = file::config::GetAutoClockHz(SKYCLK_GLOBAL_PROFILE_TID, SkyClkModule_Display, gContext.profile, true);
        }

        return hasChanged;
    }

    void Initialize() {
        gContext = {};
        gContext.applicationId = 0;
        gContext.profile = SkyClkProfile_Handheld;

        for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
            gContext.freqs[module] = 0;
            gContext.realFreqs[module] = 0;
            gContext.overrideFreqs[module] = 0;

            if (module < SkyClkModuleStable_EnumMax) {
                gContext.stable.freqs[module] = 0;
                gContext.stable.realFreqs[module] = 0;
                gContext.stable.overrideFreqs[module] = 0;
            }

            RefreshFreqTableRow((SkyClkModule)module);
        }

        gRunning = false;
        gLastTempLogNs = 0;
        gLastCsvWriteNs = 0;

        board::FuseData *fuse = board::GetFuseData();

        gContext.waferX = fuse->waferX;
        gContext.waferY = fuse->waferY;

        board::SetGpuSchedulingMode((GpuSchedulingMode)file::config::GetConfigValue(SkyClkConfigValue_GPUScheduling),
                                    GpuSchedulingOverrideMethod_Ini);
        gContext.gpuSchedulingMode = (GpuSchedulingMode)file::config::GetConfigValue(SkyClkConfigValue_GPUScheduling);

        mgr::StartThreads();
    }

    void Exit() {
        mgr::ExitThreads();
    }

    SkyClkContext GetCurrentContext() {
        SkyClkContext context;
        {
            std::scoped_lock lock{ gContextMutex };
            context = gContext;
        }

        /* Zero until the fuse words are read. */
        if (board::FuseLoaded()) {
            const board::FuseData *fuse = board::GetFuseData();
            context.speedos[SkyClkSpeedo_CPU] = fuse->cpuSpeedo;
            context.speedos[SkyClkSpeedo_GPU] = fuse->gpuSpeedo;
            context.speedos[SkyClkSpeedo_SOC] = fuse->socSpeedo;
            context.iddq[SkyClkSpeedo_CPU] = fuse->cpuIDDQ;
            context.iddq[SkyClkSpeedo_GPU] = fuse->gpuIDDQ;
            context.iddq[SkyClkSpeedo_SOC] = fuse->socIDDQ;
            context.dramID = (u8)fuse->dramId;
        }
        return context;
    }

    void SetRunning(bool running) {
        gRunning = running;
    }

    bool Running() {
        return gRunning;
    }

    void GetFreqList(SkyClkModule module, std::uint32_t *list, std::uint32_t maxCount, std::uint32_t *outCount) {
        ASSERT_ENUM_VALID(SkyClkModule, module);

        *outCount = std::min(maxCount, gFreqTable[module].count);
        memcpy(list, &gFreqTable[module].list[0], *outCount * sizeof(gFreqTable[0].list[0]));
    }

    void Tick() {
        std::scoped_lock lock{ gContextMutex };
        std::uint32_t mode = 0;
        Result rc = apmExtGetCurrentPerformanceConfiguration(&mode);
        ASSERT_RESULT_OK(rc, "apmExtGetCurrentPerformanceConfiguration");

        bool isBoost = apmExtIsBoostMode(mode);

        // GPU clock should always be the same unless PCV has overwriten our change, so reset it
        if (RefreshContext() || file::config::Refresh() || (board::GetHz(SkyClkModule_GPU) != gContext.freqs[SkyClkModule_GPU])) {
            SetClocks(isBoost);
        }

        board::RefreshGpuVoltConfig(board::GetHz(SkyClkModule_GPU));
    }

    void WaitForNextTick() {
        svcSleepThread(file::config::GetConfigValue(SkyClkConfigValue_PollingIntervalMs) * 1000000ULL);
    }
}  // namespace mgr
