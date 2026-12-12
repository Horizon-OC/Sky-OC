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

    [[maybe_unused]] static Result RequestVoltageForced(RgltrSession *session, u32 microvolt) {
        Result rc = rgltrRequestVoltage(session, microvolt + 5'000, microvolt + 5'000);
        if (R_FAILED(rc))
            return rc;
        return rgltrRequestVoltage(session, microvolt, microvolt);
    }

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

    }

    void CloseVoltageSessions() {
        rgltrCloseSession(&rgltrCpuSession);
        rgltrCloseSession(&rgltrGpuSession);
        rgltrCloseSession(&rgltrSocSession);
        rgltrCloseSession(&rgltrVdd2Session);
        rgltrCloseSession(&rgltrVddqSession);

    }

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
                // RequestVoltageForced(&rgltrGpuSession, 750'000);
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
