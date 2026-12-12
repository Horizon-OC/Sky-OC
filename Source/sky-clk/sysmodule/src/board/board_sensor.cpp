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

#include <battery.h>
#include <cmath>
#include <skyclk.h>
#include <max17050.h>
#include <switch.h>
#include <temps.hpp>

#include "../file/config.hpp"
#include "../hos/apm_ext.hpp"
#include "board.hpp"
#include <lockable_mutex.h>


namespace board {

    s32 GetTemperatureMilli(SkyClkThermalSensor sensor) {
        s32 millis = 0;
        BatteryChargeInfo info;

        switch (sensor) {
            case SkyClkThermalSensor_SOC: {
                millis = hos::temps::GetSoc();
                break;
            }
            case SkyClkThermalSensor_PCB: {
                millis = hos::temps::GetPcb();
                break;
            }
            case SkyClkThermalSensor_Skin: {
                if (HOSSVC_HAS_TC) {
                    Result rc;
                    rc = tcGetSkinTemperatureMilliC(&millis);
                    ASSERT_RESULT_OK(rc, "tcGetSkinTemperatureMilliC");
                }
                break;
            }
            case SkyClkThermalSensor_Battery: {
                batteryInfoGetChargeInfo(&info);
                millis = batteryInfoGetTemperatureMiliCelsius(&info);
                break;
            }
            case SkyClkThermalSensor_PMIC: {
                millis = 50000;
                break;
            }
            case SkyClkThermalSensor_CPU: {
                millis = hos::temps::GetCpu();
                break;
            }
            case SkyClkThermalSensor_GPU: {
                millis = hos::temps::GetGpu();
                break;
            }
            case SkyClkThermalSensor_MEM:
            case SkyClkThermalSensor_PLLX:
            case SkyClkThermalSensor_DRAM: {
                millis = hos::temps::GetPllx();
                break;
            }
            case SkyClkThermalSensor_AO: {
                millis = hos::temps::GetAo();
                break;
            }
            case SkyClkThermalSensor_BQ24193:
                break;
            default: {
                ASSERT_ENUM_VALID(SkyClkThermalSensor, sensor);
            }
        }

        return std::max(0, millis);
    }

    s32 GetPowerMw(SkyClkPowerSensor sensor) {
        switch (sensor) {
            case SkyClkPowerSensor_Now:
                return max17050PowerNow();
            case SkyClkPowerSensor_Avg:
                return max17050PowerAvg();
            default:
                ASSERT_ENUM_VALID(SkyClkPowerSensor, sensor);
        }

        return 0;
    }

}  // namespace board
