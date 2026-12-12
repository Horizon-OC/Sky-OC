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

#include <skyclk.h>
#include <switch.h>

#include "../file/config.hpp"
#include "../file/errors.hpp"
#include "../file/file_utils.hpp"
#include "../hos/apm_ext.hpp"
#include "board.hpp"
#include "board_freq_table.hpp"
#include "board_volt.hpp"
#include "board_name.hpp"
#include <lockable_mutex.h>

namespace board {
    PcvModule GetPcvModule(SkyClkModule skyclkModule) {
        switch (skyclkModule) {
            case SkyClkModule_CPU:
                return PcvModule_CpuBus;
            case SkyClkModule_GPU:
                return PcvModule_GPU;
            case SkyClkModule_MEM:
                return PcvModule_EMC;
            default:
                ASSERT_ENUM_VALID(SkyClkModule, skyclkModule);
        }

        return static_cast<PcvModule>(0);
    }

    PcvModuleId GetPcvModuleId(SkyClkModule skyclkModule) {
        PcvModuleId pcvModuleId;
        Result rc = pcvGetModuleId(&pcvModuleId, GetPcvModule(skyclkModule));
        ASSERT_RESULT_OK(rc, "pcvGetModuleId");

        return pcvModuleId;
    }

    void ClkrstSetHz(ClkrstSession &session, u32 hz) {
        ASSERT_RESULT_OK(clkrstSetClockRate(&session, hz), "clkrstSetClockRate");
    }

    void SetHz(SkyClkModule module, u32 hz) {
        bool usesGovenor = module > SkyClkModule_MEM;

        if (usesGovenor) {
            return;
        }

        ClkrstSession session = {};
        Result rc = clkrstOpenSession(&session, GetPcvModuleId(module), 3);
        ASSERT_RESULT_OK(rc, "clkrstOpenSession");
        ClkrstSetHz(session, hz);

        /* Voltage bug workaround. */
        if (module == SkyClkModule_CPU) {
            svcSleepThread(300'000);
            ClkrstSetHz(session, hz);
        }
        clkrstCloseSession(&session);

        if (module == SkyClkModule_GPU) {
            SetGpuVoltHz(hz);
        }
    }

    u32 GetHz(SkyClkModule module) {
        u32 hz = 0;

        /* Governor and display are not clocks clkrst can read. */
        if (module > SkyClkModule_MEM) {
            return 0;
        }

        ClkrstSession session = {};
        Result rc = clkrstOpenSession(&session, GetPcvModuleId(module), 3);
        ASSERT_RESULT_OK(rc, "clkrstOpenSession");

        rc = clkrstGetClockRate(&session, &hz);
        ASSERT_RESULT_OK(rc, "clkrstGetClockRate");

        clkrstCloseSession(&session);
        return hz;
    }

    void GetFreqList(SkyClkModule module, u32 *outList, u32 maxCount, u32 *outCount) {
        Result rc = 0;
        PcvClockRatesListType type = PcvClockRatesListType_Invalid;
        s32 tmpInMaxCount = maxCount;
        s32 tmpOutCount = 0;

        ClkrstSession session = {};
        rc = clkrstOpenSession(&session, GetPcvModuleId(module), 3);
        ASSERT_RESULT_OK(rc, "clkrstOpenSession");

        rc = clkrstGetPossibleClockRates(&session, outList, tmpInMaxCount, &type, &tmpOutCount);
        ASSERT_RESULT_OK(rc, "clkrstGetPossibleClockRates");

        clkrstCloseSession(&session);

        if (type == PcvClockRatesListType_Range) {
            const u32 reportedMaxHz = (tmpOutCount > 1) ? outList[1] : 0;
            *outCount = HardcodedRangeFreqList(module, reportedMaxHz, outList, maxCount);
            return;
        }

        if (type != PcvClockRatesListType_Discrete) {
            ERROR_THROW("Unexpected PcvClockRatesListType: %u (module = %s)", type, GetModuleName(module, false));
        }

        *outCount = tmpOutCount;
    }

    void ResetToStock() {
        Result rc;
        if (hosversionAtLeast(9, 0, 0)) {
            std::uint32_t confId = 0;
            rc = apmExtGetCurrentPerformanceConfiguration(&confId);
            ASSERT_RESULT_OK(rc, "apmExtGetCurrentPerformanceConfiguration");

            SkyClkApmConfiguration *apmConfiguration = nullptr;
            for (size_t i = 0; skyclk_g_apm_configurations[i].id; ++i) {
                if (skyclk_g_apm_configurations[i].id == confId) {
                    apmConfiguration = &skyclk_g_apm_configurations[i];
                    break;
                }
            }

            if (!apmConfiguration) {
                file::utils::LogLine("[board] unknown apm configuration %x, keeping current clocks", confId);
                return;
            }

            SetHz(SkyClkModule_CPU, apmConfiguration->cpu_hz);
            SetHz(SkyClkModule_GPU, apmConfiguration->gpu_hz);
            SetHz(SkyClkModule_MEM, apmConfiguration->mem_hz);
        } else {
            u32 mode = 0;
            rc = apmExtGetPerformanceMode(&mode);
            ASSERT_RESULT_OK(rc, "apmExtGetPerformanceMode");

            rc = apmExtSysRequestPerformanceMode(mode);
            ASSERT_RESULT_OK(rc, "apmExtSysRequestPerformanceMode");
        }
    }

}  // namespace board
