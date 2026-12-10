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

#include <hocclk.h>
#include <switch.h>

#include "../file/config.hpp"
#include "../file/errors.hpp"
#include "../file/file_utils.hpp"
#include "../hos/apm_ext.h"
#include "board.hpp"
#include "board_name.hpp"
#include <lockable_mutex.h>

namespace board {
    PcvModule GetPcvModule(HocClkModule hocclkModule) {
        switch (hocclkModule) {
            case HocClkModule_CPU:
                return PcvModule_CpuBus;
            case HocClkModule_GPU:
                return PcvModule_GPU;
            case HocClkModule_MEM:
                return PcvModule_EMC;
            default:
                ASSERT_ENUM_VALID(HocClkModule, hocclkModule);
        }

        return static_cast<PcvModule>(0);
    }

    PcvModuleId GetPcvModuleId(HocClkModule hocclkModule) {
        PcvModuleId pcvModuleId;
        Result rc = pcvGetModuleId(&pcvModuleId, GetPcvModule(hocclkModule));
        ASSERT_RESULT_OK(rc, "pcvGetModuleId");

        return pcvModuleId;
    }

    void ClkrstSetHz(ClkrstSession &session, u32 hz) {
        ASSERT_RESULT_OK(clkrstSetClockRate(&session, hz), "clkrstSetClockRate");
    }

    void PcvSetHz(PcvModule moduleID, u32 hz) {
        ASSERT_RESULT_OK(pcvSetClockRate(moduleID, hz), "pcvSetClockRate");
    }

    void SetHz(HocClkModule module, u32 hz) {
        Result rc = 0;
        bool usesGovenor = module > HocClkModule_MEM;

        if (usesGovenor) {
            return;
        }

        u32 pcvHz = hz;

        if (HOSSVC_HAS_CLKRST) {
            ClkrstSession session = {};
            rc = clkrstOpenSession(&session, GetPcvModuleId(module), 3);
            ASSERT_RESULT_OK(rc, "clkrstOpenSession");
            ClkrstSetHz(session, pcvHz);

            /* Voltage bug workaround. */
            if (module == HocClkModule_CPU) {
                svcSleepThread(300'000);
                ClkrstSetHz(session, pcvHz);
            }
            clkrstCloseSession(&session);
        } else {
            PcvSetHz(GetPcvModule(module), pcvHz);

            if (module == HocClkModule_CPU) {
                svcSleepThread(300'000);
                PcvSetHz(GetPcvModule(module), pcvHz);
            }
        }
    }

    u32 GetHz(HocClkModule module) {
        Result rc = 0;
        u32 hz = 0;

        /* Governor and display are not clocks the PCV services can read. */
        if (module > HocClkModule_MEM) {
            return 0;
        }

        if (HOSSVC_HAS_CLKRST) {
            ClkrstSession session = {};

            rc = clkrstOpenSession(&session, GetPcvModuleId(module), 3);
            ASSERT_RESULT_OK(rc, "clkrstOpenSession");

            rc = clkrstGetClockRate(&session, &hz);
            ASSERT_RESULT_OK(rc, "clkrstGetClockRate");

            clkrstCloseSession(&session);
        } else {
            rc = pcvGetClockRate(GetPcvModule(module), &hz);
            ASSERT_RESULT_OK(rc, "pcvGetClockRate");
        }

        return hz;
    }

    static const u32 CpuFreqListMhz[] = { 204, 307, 409, 512, 614, 704, 806, 908, 998, 1011, 1113, 1203, 1305, 1408, 1510, 1612, 1702 };
    static const u32 GpuFreqListMhz[] = { 306, 408, 510, 561, 612, 714, 816, 918, 1007, 1109, 1211, 1313, 1389 };
    static const u32 MemFreqListMhz[] = { 204, 665, 1600, 1904, 2133, 2750, 3200 };

    static constexpr u32 MemFreqTopMhz = 3750;
    static constexpr u32 MemFreqTopReportedHz = 3750000000;

    static u32 CopyMhzList(const u32 *mhz, size_t count, u32 *outList, u32 maxCount) {
        size_t n = count < maxCount ? count : maxCount;
        for (size_t i = 0; i < n; i++) {
            outList[i] = mhz[i] * 1000000;
        }
        return static_cast<u32>(n);
    }

    static u32 HardcodedRangeFreqList(HocClkModule module, u32 reportedMaxHz, u32 *outList, u32 maxCount) {
        switch (module) {
            case HocClkModule_CPU:
                return CopyMhzList(CpuFreqListMhz, sizeof(CpuFreqListMhz) / sizeof(CpuFreqListMhz[0]), outList, maxCount);
            case HocClkModule_GPU:
                return CopyMhzList(GpuFreqListMhz, sizeof(GpuFreqListMhz) / sizeof(GpuFreqListMhz[0]), outList, maxCount);
            case HocClkModule_MEM: {
                u32 mhz[sizeof(MemFreqListMhz) / sizeof(MemFreqListMhz[0]) + 1] = {};
                size_t count = sizeof(MemFreqListMhz) / sizeof(MemFreqListMhz[0]);
                for (size_t i = 0; i < count; i++) {
                    mhz[i] = MemFreqListMhz[i];
                }
                if (reportedMaxHz == MemFreqTopReportedHz) {
                    mhz[count++] = MemFreqTopMhz;
                }
                return CopyMhzList(mhz, count, outList, maxCount);
            }
            default:
                return 0;
        }
    }

    void GetFreqList(HocClkModule module, u32 *outList, u32 maxCount, u32 *outCount) {
        Result rc = 0;
        PcvClockRatesListType type;
        s32 tmpInMaxCount = maxCount;
        s32 tmpOutCount = 0;

        if (HOSSVC_HAS_CLKRST) {
            ClkrstSession session = {};

            rc = clkrstOpenSession(&session, GetPcvModuleId(module), 3);
            ASSERT_RESULT_OK(rc, "clkrstOpenSession");

            rc = clkrstGetPossibleClockRates(&session, outList, tmpInMaxCount, &type, &tmpOutCount);
            ASSERT_RESULT_OK(rc, "clkrstGetPossibleClockRates");

            clkrstCloseSession(&session);
        } else {
            rc = pcvGetPossibleClockRates(GetPcvModule(module), outList, tmpInMaxCount, &type, &tmpOutCount);
            ASSERT_RESULT_OK(rc, "pcvGetPossibleClockRates");
        }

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

            HocClkApmConfiguration *apmConfiguration = nullptr;
            for (size_t i = 0; hocclk_g_apm_configurations[i].id; ++i) {
                if (hocclk_g_apm_configurations[i].id == confId) {
                    apmConfiguration = &hocclk_g_apm_configurations[i];
                    break;
                }
            }

            if (!apmConfiguration) {
                file::utils::LogLine("[board] unknown apm configuration %x, keeping current clocks", confId);
                return;
            }

            SetHz(HocClkModule_CPU, apmConfiguration->cpu_hz);
            SetHz(HocClkModule_GPU, apmConfiguration->gpu_hz);
            SetHz(HocClkModule_MEM, apmConfiguration->mem_hz);
        } else {
            u32 mode = 0;
            rc = apmExtGetPerformanceMode(&mode);
            ASSERT_RESULT_OK(rc, "apmExtGetPerformanceMode");

            rc = apmExtSysRequestPerformanceMode(mode);
            ASSERT_RESULT_OK(rc, "apmExtSysRequestPerformanceMode");
        }
    }

}  // namespace board
