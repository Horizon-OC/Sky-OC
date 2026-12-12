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
