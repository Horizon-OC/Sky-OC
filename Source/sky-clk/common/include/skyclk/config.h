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


#pragma once

#include <stdint.h>
#include <stddef.h>
#include "board.h"
#define SKYCLK_GPU_VOLT_COUNT 13
#define SKYCLK_GPU_VOLT_MAX_MV 850

typedef enum {
    SkyClkConfigValue_PollingIntervalMs = 0,
    SkyClkConfigValue_TempLogIntervalMs,
    SkyClkConfigValue_FreqLogIntervalMs,
    SkyClkConfigValue_PowerLogIntervalMs,
    SkyClkConfigValue_CsvWriteIntervalMs,

    SkyClkConfigValue_UncappedClocks,
    SkyClkConfigValue_OverwriteBoostMode,

    SkyClkConfigValue_GPUScheduling,

    SkyClkConfigValue_CpuGovernorMinimumFreq,
    SkyClkConfigValue_GovernorPollRateMs,
    SkyClkConfigValue_GovernorDownHoldTicks,
    SkyClkConfigValue_GovernorStepUtil,


    SkyClkConfigValue_FileLogging,
    SkyClkConfigValue_UartLogging,

    /* GPU voltage per frequency in mV; 0 = auto (stock). Keep contiguous. */
    SkyClkConfigValue_GpuVolt_306,
    SkyClkConfigValue_GpuVolt_408,
    SkyClkConfigValue_GpuVolt_510,
    SkyClkConfigValue_GpuVolt_561,
    SkyClkConfigValue_GpuVolt_612,
    SkyClkConfigValue_GpuVolt_714,
    SkyClkConfigValue_GpuVolt_816,
    SkyClkConfigValue_GpuVolt_918,
    SkyClkConfigValue_GpuVolt_1007,
    SkyClkConfigValue_GpuVolt_1109,
    SkyClkConfigValue_GpuVolt_1211,
    SkyClkConfigValue_GpuVolt_1313,
    SkyClkConfigValue_GpuVolt_1389,
    SkyClkConfigValue_EnumMax,
} SkyClkConfigValue;

static inline const char* skyclkFormatConfigValue(SkyClkConfigValue val, bool pretty)
{
    switch(val)
    {
        case SkyClkConfigValue_PollingIntervalMs:
            return pretty ? "Polling Interval (ms)" : "poll_interval_ms";
        case SkyClkConfigValue_TempLogIntervalMs:
            return pretty ? "Temperature logging interval (ms)" : "temp_log_interval_ms";
        case SkyClkConfigValue_FreqLogIntervalMs:
            return pretty ? "Frequency logging interval (ms)" : "freq_log_interval_ms";
        case SkyClkConfigValue_PowerLogIntervalMs:
            return pretty ? "Power logging interval (ms)" : "power_log_interval_ms";
        case SkyClkConfigValue_CsvWriteIntervalMs:
            return pretty ? "CSV write interval (ms)" : "csv_write_interval_ms";

        case SkyClkConfigValue_UncappedClocks:
            return pretty ? "Uncapped Clocks" : "uncapped_clocks";
        case SkyClkConfigValue_OverwriteBoostMode:
            return pretty ? "Overwrite Boost Mode" : "ow_boost";

        case SkyClkConfigValue_GPUScheduling:
            return pretty ? "GPU Scheduling" : "gpu_scheduling";

        case SkyClkConfigValue_CpuGovernorMinimumFreq:
            return pretty ? "CPU Governor Minimum Frequency" : "cpu_gov_min_freq";
        case SkyClkConfigValue_GovernorPollRateMs:
            return pretty ? "Governor Poll Rate" : "gov_poll_rate_ms";
        case SkyClkConfigValue_GovernorDownHoldTicks:
            return pretty ? "Governor Down Hold" : "gov_down_hold_ticks";
        case SkyClkConfigValue_GovernorStepUtil:
            return pretty ? "Governor Step Divisor" : "gov_step_util";

        case SkyClkConfigValue_FileLogging:
            return pretty ? "File Logging" : "file_logging";
        case SkyClkConfigValue_UartLogging:
            return pretty ? "UART Logging" : "uart_logging";
        case SkyClkConfigValue_GpuVolt_306:
            return pretty ? "GPU 306 MHz Voltage" : "gpu_volt_306";
        case SkyClkConfigValue_GpuVolt_408:
            return pretty ? "GPU 408 MHz Voltage" : "gpu_volt_408";
        case SkyClkConfigValue_GpuVolt_510:
            return pretty ? "GPU 510 MHz Voltage" : "gpu_volt_510";
        case SkyClkConfigValue_GpuVolt_561:
            return pretty ? "GPU 561 MHz Voltage" : "gpu_volt_561";
        case SkyClkConfigValue_GpuVolt_612:
            return pretty ? "GPU 612 MHz Voltage" : "gpu_volt_612";
        case SkyClkConfigValue_GpuVolt_714:
            return pretty ? "GPU 714 MHz Voltage" : "gpu_volt_714";
        case SkyClkConfigValue_GpuVolt_816:
            return pretty ? "GPU 816 MHz Voltage" : "gpu_volt_816";
        case SkyClkConfigValue_GpuVolt_918:
            return pretty ? "GPU 918 MHz Voltage" : "gpu_volt_918";
        case SkyClkConfigValue_GpuVolt_1007:
            return pretty ? "GPU 1007 MHz Voltage" : "gpu_volt_1007";
        case SkyClkConfigValue_GpuVolt_1109:
            return pretty ? "GPU 1109 MHz Voltage" : "gpu_volt_1109";
        case SkyClkConfigValue_GpuVolt_1211:
            return pretty ? "GPU 1211 MHz Voltage" : "gpu_volt_1211";
        case SkyClkConfigValue_GpuVolt_1313:
            return pretty ? "GPU 1313 MHz Voltage" : "gpu_volt_1313";
        case SkyClkConfigValue_GpuVolt_1389:
            return pretty ? "GPU 1389 MHz Voltage" : "gpu_volt_1389";
        default:
            return pretty ? "[cfg] no enum format string" : "err_no_format_string";
    }
}

static inline uint64_t skyclkDefaultConfigValue(SkyClkConfigValue val)
{
    switch(val)
    {
        case SkyClkConfigValue_PollingIntervalMs:
            return 300ULL;
        case SkyClkConfigValue_TempLogIntervalMs:
        case SkyClkConfigValue_FreqLogIntervalMs:
        case SkyClkConfigValue_PowerLogIntervalMs:
        case SkyClkConfigValue_CsvWriteIntervalMs:
        case SkyClkConfigValue_UncappedClocks:
        case SkyClkConfigValue_OverwriteBoostMode:
        case SkyClkConfigValue_GPUScheduling:
        case SkyClkConfigValue_FileLogging:
        case SkyClkConfigValue_UartLogging:
            return 0ULL;
        case SkyClkConfigValue_CpuGovernorMinimumFreq:
            return 612000000ULL; // 612MHz
        case SkyClkConfigValue_GovernorPollRateMs:
            return 5ULL; // 5ms
        case SkyClkConfigValue_GovernorDownHoldTicks:
            return 10ULL; // 10 ticks (50ms at 5ms poll)
        case SkyClkConfigValue_GovernorStepUtil:
            return 900ULL; // max freq at 90% load
        default:
            return 0ULL;
    }
}

static inline uint64_t skyclkValidConfigValue(SkyClkConfigValue val, uint64_t input)
{
    switch(val)
    {
        case SkyClkConfigValue_PollingIntervalMs:
            return input > 0;

        case SkyClkConfigValue_TempLogIntervalMs:
        case SkyClkConfigValue_FreqLogIntervalMs:
        case SkyClkConfigValue_PowerLogIntervalMs:
        case SkyClkConfigValue_CsvWriteIntervalMs:
        case SkyClkConfigValue_UncappedClocks:
        case SkyClkConfigValue_OverwriteBoostMode:
        case SkyClkConfigValue_FileLogging:
        case SkyClkConfigValue_UartLogging:
            return (input & 0x1) == input;

        case SkyClkConfigValue_GPUScheduling:
        case SkyClkConfigValue_CpuGovernorMinimumFreq:
            return true;

        case SkyClkConfigValue_GpuVolt_306:
        case SkyClkConfigValue_GpuVolt_408:
        case SkyClkConfigValue_GpuVolt_510:
        case SkyClkConfigValue_GpuVolt_561:
        case SkyClkConfigValue_GpuVolt_612:
        case SkyClkConfigValue_GpuVolt_714:
        case SkyClkConfigValue_GpuVolt_816:
        case SkyClkConfigValue_GpuVolt_918:
        case SkyClkConfigValue_GpuVolt_1007:
        case SkyClkConfigValue_GpuVolt_1109:
        case SkyClkConfigValue_GpuVolt_1211:
        case SkyClkConfigValue_GpuVolt_1313:
        case SkyClkConfigValue_GpuVolt_1389:
            return input == 0 || (input >= 480 && input <= SKYCLK_GPU_VOLT_MAX_MV);

        case SkyClkConfigValue_GovernorPollRateMs:
            return ((input >= 1) && (input <= 50));

        case SkyClkConfigValue_GovernorDownHoldTicks:
            return (input <= 100);

        case SkyClkConfigValue_GovernorStepUtil:
            return ((input >= 100) && (input <= 1500));

        default:
            return true;
    }
}


static const uint32_t skyclkGpuVoltFreqsMhz[SKYCLK_GPU_VOLT_COUNT] = { 306, 408, 510, 561, 612, 714, 816, 918, 1007, 1109, 1211, 1313, 1389 };
