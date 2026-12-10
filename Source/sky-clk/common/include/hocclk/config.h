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


#pragma once

#include <stdint.h>
#include <stddef.h>
#include "board.h"
typedef enum {
    HocClkConfigValue_PollingIntervalMs = 0,
    HocClkConfigValue_TempLogIntervalMs,
    HocClkConfigValue_FreqLogIntervalMs,
    HocClkConfigValue_PowerLogIntervalMs,
    HocClkConfigValue_CsvWriteIntervalMs,

    HocClkConfigValue_UncappedClocks,
    HocClkConfigValue_OverwriteBoostMode,

    HocClkConfigValue_GPUScheduling,

    HocClkConfigValue_CpuGovernorMinimumFreq,
    HocClkConfigValue_GovernorPollRateMs,
    HocClkConfigValue_GovernorDownHoldTicks,
    HocClkConfigValue_GovernorStepUtil,


    HocClkConfigValue_FileLogging,
    HocClkConfigValue_UartLogging,
    HocClkConfigValue_EnumMax,
} HocClkConfigValue;

static inline const char* hocclkFormatConfigValue(HocClkConfigValue val, bool pretty)
{
    switch(val)
    {
        case HocClkConfigValue_PollingIntervalMs:
            return pretty ? "Polling Interval (ms)" : "poll_interval_ms";
        case HocClkConfigValue_TempLogIntervalMs:
            return pretty ? "Temperature logging interval (ms)" : "temp_log_interval_ms";
        case HocClkConfigValue_FreqLogIntervalMs:
            return pretty ? "Frequency logging interval (ms)" : "freq_log_interval_ms";
        case HocClkConfigValue_PowerLogIntervalMs:
            return pretty ? "Power logging interval (ms)" : "power_log_interval_ms";
        case HocClkConfigValue_CsvWriteIntervalMs:
            return pretty ? "CSV write interval (ms)" : "csv_write_interval_ms";

        case HocClkConfigValue_UncappedClocks:
            return pretty ? "Uncapped Clocks" : "uncapped_clocks";
        case HocClkConfigValue_OverwriteBoostMode:
            return pretty ? "Overwrite Boost Mode" : "ow_boost";

        case HocClkConfigValue_GPUScheduling:
            return pretty ? "GPU Scheduling" : "gpu_scheduling";

        case HocClkConfigValue_CpuGovernorMinimumFreq:
            return pretty ? "CPU Governor Minimum Frequency" : "cpu_gov_min_freq";
        case HocClkConfigValue_GovernorPollRateMs:
            return pretty ? "Governor Poll Rate" : "gov_poll_rate_ms";
        case HocClkConfigValue_GovernorDownHoldTicks:
            return pretty ? "Governor Down Hold" : "gov_down_hold_ticks";
        case HocClkConfigValue_GovernorStepUtil:
            return pretty ? "Governor Step Divisor" : "gov_step_util";

        case HocClkConfigValue_FileLogging:
            return pretty ? "File Logging" : "file_logging";
        case HocClkConfigValue_UartLogging:
            return pretty ? "UART Logging" : "uart_logging";
        default:
            return pretty ? "[cfg] no enum format string" : "err_no_format_string";
    }
}

static inline uint64_t hocclkDefaultConfigValue(HocClkConfigValue val)
{
    switch(val)
    {
        case HocClkConfigValue_PollingIntervalMs:
            return 300ULL;
        case HocClkConfigValue_TempLogIntervalMs:
        case HocClkConfigValue_FreqLogIntervalMs:
        case HocClkConfigValue_PowerLogIntervalMs:
        case HocClkConfigValue_CsvWriteIntervalMs:
        case HocClkConfigValue_UncappedClocks:
        case HocClkConfigValue_OverwriteBoostMode:
        case HocClkConfigValue_GPUScheduling:
        case HocClkConfigValue_FileLogging:
        case HocClkConfigValue_UartLogging:
            return 0ULL;
        case HocClkConfigValue_CpuGovernorMinimumFreq:
            return 612000000ULL; // 612MHz
        case HocClkConfigValue_GovernorPollRateMs:
            return 5ULL; // 5ms
        case HocClkConfigValue_GovernorDownHoldTicks:
            return 10ULL; // 10 ticks (50ms at 5ms poll)
        case HocClkConfigValue_GovernorStepUtil:
            return 900ULL; // max freq at 90% load
        default:
            return 0ULL;
    }
}

static inline uint64_t hocclkValidConfigValue(HocClkConfigValue val, uint64_t input)
{
    switch(val)
    {
        case HocClkConfigValue_PollingIntervalMs:
            return input > 0;

        case HocClkConfigValue_TempLogIntervalMs:
        case HocClkConfigValue_FreqLogIntervalMs:
        case HocClkConfigValue_PowerLogIntervalMs:
        case HocClkConfigValue_CsvWriteIntervalMs:
        case HocClkConfigValue_UncappedClocks:
        case HocClkConfigValue_OverwriteBoostMode:
        case HocClkConfigValue_FileLogging:
        case HocClkConfigValue_UartLogging:
            return (input & 0x1) == input;

        case HocClkConfigValue_GPUScheduling:
        case HocClkConfigValue_CpuGovernorMinimumFreq:
            return true;

        case HocClkConfigValue_GovernorPollRateMs:
            return ((input >= 1) && (input <= 50));

        case HocClkConfigValue_GovernorDownHoldTicks:
            return (input <= 100);

        case HocClkConfigValue_GovernorStepUtil:
            return ((input >= 100) && (input <= 1500));

        default:
            return true;
    }
}
