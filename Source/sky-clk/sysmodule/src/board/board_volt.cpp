/*
 * Copyright (c) Souldbminer, Lightos_ and Sky OC Contributors
 *
 * Copyright (c) B3711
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
#include <algorithm>
#include <atomic>
#include <cstring>
#include <skyclk.h>
#include <memmem.h>
#include <switch.h>

#include "../file/file_utils.hpp"
#include "../hos/rgltr.h"
#include "board.hpp"
#include "board_freq.hpp"
#include "board_volt.hpp"
#include "../file/config.hpp"

namespace board {

    GpuVoltData voltData = {};

    /*
    * Switch Power domains (max77620):
    * Name  | Usage         | uV step | uV min | uV default | uV max  | Init
    *-------+---------------+---------+--------+------------+---------+------------------
    *  sd0  | SoC           | 12500   | 600000 |  625000    | 1400000 | 1.125V (pkg1.1)
    *  sd1  | SDRAM         | 12500   | 600000 | 1125000    | 1125000 | 1.1V   (pkg1.1)
    *  sd2  | ldo{0-1, 7-8} | 12500   | 600000 | 1325000    | 1350000 | 1.325V (pcv)
    *  sd3  | 1.8V general  | 12500   | 600000 | 1800000    | 1800000 |
    *  ldo0 | Display Panel | 25000   | 800000 | 1200000    | 1200000 | 1.2V   (pkg1.1)
    *  ldo1 | XUSB, PCIE    | 25000   | 800000 | 1050000    | 1050000 | 1.05V  (pcv)
    *  ldo2 | SDMMC1        | 50000   | 800000 | 1800000    | 3300000 |
    *  ldo3 | GC ASIC       | 50000   | 800000 | 3100000    | 3100000 | 3.1V   (pcv)
    *  ldo4 | RTC           | 12500   | 800000 |  850000    |  850000 | 0.85V  (AO, pcv)
    *  ldo5 | GC Card       | 50000   | 800000 | 1800000    | 1800000 | 1.8V   (pcv)
    *  ldo6 | Touch, ALS    | 50000   | 800000 | 2900000    | 2900000 | 2.9V   (pcv)
    *  ldo7 | XUSB          | 50000   | 800000 | 1050000    | 1050000 | 1.05V  (pcv)
    *  ldo8 | XUSB, DP, MCU | 50000   | 800000 | 1050000    | 2800000 | 1.05V/2.8V (pcv)

    typedef enum {
        PcvPowerDomainId_Max77620_Sd0  = 0x3A000080,
        PcvPowerDomainId_Max77620_Sd1  = 0x3A000081, // vdd2
        PcvPowerDomainId_Max77620_Sd2  = 0x3A000082,
        PcvPowerDomainId_Max77620_Sd3  = 0x3A000083,
        PcvPowerDomainId_Max77620_Ldo0 = 0x3A0000A0,
        PcvPowerDomainId_Max77620_Ldo1 = 0x3A0000A1,
        PcvPowerDomainId_Max77620_Ldo2 = 0x3A0000A2,
        PcvPowerDomainId_Max77620_Ldo3 = 0x3A0000A3,
        PcvPowerDomainId_Max77620_Ldo4 = 0x3A0000A4,
        PcvPowerDomainId_Max77620_Ldo5 = 0x3A0000A5,
        PcvPowerDomainId_Max77620_Ldo6 = 0x3A0000A6,
        PcvPowerDomainId_Max77620_Ldo7 = 0x3A0000A7,
        PcvPowerDomainId_Max77620_Ldo8 = 0x3A0000A8,
        PcvPowerDomainId_Max77621_Cpu  = 0x3A000003,
        PcvPowerDomainId_Max77621_Gpu  = 0x3A000004,
        PcvPowerDomainId_Max77812_Cpu  = 0x3A000003,
        PcvPowerDomainId_Max77812_Gpu  = 0x3A000004,
        PcvPowerDomainId_Max77812_Dram = 0x3A000005, // vddq
    } PowerDomainId;
    */

    namespace {
        RgltrSession rgltrGpuSession;
        RgltrSession rgltrCpuSession;
        RgltrSession rgltrSocSession;
        RgltrSession rgltrVdd2Session;
        RgltrSession rgltrVddqSession;

    }

#if SKYCLK_ENABLE_GPU_UNDERVOLT
    static Result RequestVoltageForced(RgltrSession *session, u32 microvolt) {
        /* max 1025mV */
        Result rc = rgltrRequestVoltage(session, microvolt + 25'000, microvolt + 25'000);
        if (R_FAILED(rc))
            return rc;
        return rgltrRequestVoltage(session, microvolt, microvolt);
    }
#endif

    static void StartGpuVoltThread();
    static void StopGpuVoltThread();

    void OpenVoltageSessions() {
        Result rc = rgltrOpenSession(&rgltrCpuSession, PcvPowerDomainId_Da9092_Cpu);
        ASSERT_RESULT_OK(rc, "rgltrOpenSession");
        rc = rgltrOpenSession(&rgltrGpuSession, PcvPowerDomainId_Da9092_Gpu);
        ASSERT_RESULT_OK(rc, "rgltrOpenSession");
        rc = rgltrOpenSession(&rgltrSocSession, (PowerDomainId)0x3a00000b);
        ASSERT_RESULT_OK(rc, "rgltrOpenSession");
        rc = rgltrOpenSession(&rgltrVdd2Session, (PowerDomainId)0x3a000405);
        ASSERT_RESULT_OK(rc, "rgltrOpenSession");
        rc = rgltrOpenSession(&rgltrVddqSession, (PowerDomainId)0x3a000406);
        ASSERT_RESULT_OK(rc, "rgltrOpenSession");

        StartGpuVoltThread();
    }

    void CloseVoltageSessions() {
        StopGpuVoltThread();
        rgltrCloseSession(&rgltrCpuSession);
        rgltrCloseSession(&rgltrGpuSession);
        rgltrCloseSession(&rgltrSocSession);
        rgltrCloseSession(&rgltrVdd2Session);
        rgltrCloseSession(&rgltrVddqSession);

    }

#if SKYCLK_ENABLE_GPU_UNDERVOLT
    namespace {
        constexpr u64 GpuVoltPollNs = 500'000; /* 0.5 ms */

        RgltrSession rgltrGpuForceSession;
        Thread gpuVoltThread;
        std::atomic<bool> gpuVoltRunning{false};
        std::atomic<u32> gpuVoltHz{0};
        std::atomic<u32> gpuVoltTableMv[SKYCLK_GPU_VOLT_COUNT];

        u32 GpuTargetMv(u32 gpuHz) {
            const u32 mhz = gpuHz / 1'000'000;
            for (u32 i = 0; i < SKYCLK_GPU_VOLT_COUNT; i++) {
                if (skyclkGpuVoltFreqsMhz[i] == mhz)
                    return std::min(gpuVoltTableMv[i].load(std::memory_order_relaxed), (u32)SKYCLK_GPU_VOLT_MAX_MV);
            }
            return 0;
        }

        void GpuVoltThreadFunc(void *) {
            u32 mismatches = 0;
            u32 lastLoggedMv = 0;
            bool requestActive = false;

            while (gpuVoltRunning.load(std::memory_order_relaxed)) {
                const u32 hz = gpuVoltHz.load(std::memory_order_relaxed);
                const u32 mv = GpuTargetMv(hz);

                if (mv == 0) {
                    /* Auto: a standing request acts as a voltage floor, so drop it and let PCV drive the rail. */
                    if (requestActive) {
                        rgltrCancelVoltageRequest(&rgltrGpuForceSession);
                        requestActive = false;
                    }
                } else {
                    requestActive = true;
                    const u32 uv = mv * 1000;
                    u32 now = 0;

                    rgltrGetVoltage(&rgltrGpuForceSession, &now);

                    Result rc = rgltrRequestVoltage(&rgltrGpuForceSession, uv, uv);
                    now = 0;
                    Result rcGet = rgltrGetVoltage(&rgltrGpuForceSession, &now);

                    if (R_FAILED(rc) || R_FAILED(rcGet) || now != uv) {
                        rc = RequestVoltageForced(&rgltrGpuForceSession, uv);
                        now = 0;
                        rcGet = rgltrGetVoltage(&rgltrGpuForceSession, &now);

                        if (R_FAILED(rc) || R_FAILED(rcGet) || now != uv) {
                            mismatches++;
                            if (mismatches <= 5 || mv != lastLoggedMv) {
                                lastLoggedMv = mv;
                            }
                        }
                    }
                }

                svcSleepThread(GpuVoltPollNs);
            }

            if (requestActive)
                rgltrCancelVoltageRequest(&rgltrGpuForceSession);
        }
    }

    void SetGpuVoltHz(u32 gpuHz) {
        gpuVoltHz.store(gpuHz, std::memory_order_relaxed);
    }

    void RefreshGpuVoltConfig(u32 gpuHz) {
        for (u32 i = 0; i < SKYCLK_GPU_VOLT_COUNT; i++) {
            gpuVoltTableMv[i].store((u32)file::config::GetConfigValue((SkyClkConfigValue)(SkyClkConfigValue_GpuVolt_306 + i)),
                                    std::memory_order_relaxed);
        }
        if (gpuHz)
            gpuVoltHz.store(gpuHz, std::memory_order_relaxed);
    }

    static void StartGpuVoltThread() {
        Result rc = rgltrOpenSession(&rgltrGpuForceSession, PcvPowerDomainId_Da9092_Gpu);
        if (R_FAILED(rc)) {
            return;
        }

        RefreshGpuVoltConfig(0);
        gpuVoltRunning.store(true);
        rc = threadCreate(&gpuVoltThread, GpuVoltThreadFunc, nullptr, nullptr, 0x2000, 0x3F, -2);
        if (R_SUCCEEDED(rc))
            rc = threadStart(&gpuVoltThread);
        if (R_FAILED(rc)) {
            gpuVoltRunning.store(false);
            rgltrCloseSession(&rgltrGpuForceSession);
        }
    }

    static void StopGpuVoltThread() {
        if (!gpuVoltRunning.exchange(false))
            return;
        threadWaitForExit(&gpuVoltThread);
        threadClose(&gpuVoltThread);
        rgltrCloseSession(&rgltrGpuForceSession);
    }
#else  /* !SKYCLK_ENABLE_GPU_UNDERVOLT */
    void SetGpuVoltHz(u32) {}
    void RefreshGpuVoltConfig(u32) {}
    static void StartGpuVoltThread() {}
    static void StopGpuVoltThread() {}
#endif

    u32 GetVoltage(SkyClkVoltage voltage) {
        u32 out = 0;
        BatteryChargeInfo info;
        switch (voltage) {
            case SkyClkVoltage_SOC:
                rgltrGetVoltage(&rgltrSocSession, &out);
                break;
            case SkyClkVoltage_EMCVDD2:
                rgltrGetVoltage(&rgltrVdd2Session, &out);
                break;
            case SkyClkVoltage_CPU:
                rgltrGetVoltage(&rgltrCpuSession, &out);
                break;
            case SkyClkVoltage_GPU:
                rgltrGetVoltage(&rgltrGpuSession, &out);
                break;
            case SkyClkVoltage_EMCVDDQ:
                rgltrGetVoltage(&rgltrVddqSession, &out);
                break;
            case SkyClkVoltage_Display:
                break;
            case SkyClkVoltage_Battery:
                batteryInfoGetChargeInfo(&info);
                out = info.VoltageAvg;
                break;
            default:
                ASSERT_ENUM_VALID(SkyClkVoltage, voltage);
        }

        return out > 0 ? out : 0;
    }
}
