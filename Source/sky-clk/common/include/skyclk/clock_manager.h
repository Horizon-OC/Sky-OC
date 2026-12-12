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
#include "board.h"

typedef struct {

    /*
     * This "stable struct" must never be modified. It provides a fixed memory layout so external clients can safely read the expected fields even
     * if SkyClkContext changes in newer versions and the client is not recompiled.
     */
    struct {
        #define SkyClkModuleStable_EnumMax 5
        #define SkyClkThermalSensorStable_EnumMax 11
        #define SkyClkPowerSensorStable_EnumMax 2
        #define SkyClkPartLoadStable_EnumMax 10
        #define SkyClkVoltageStable_EnumMax 7

        u32 freqs[SkyClkModuleStable_EnumMax];
        u32 realFreqs[SkyClkModuleStable_EnumMax];
        u32 overrideFreqs[SkyClkModuleStable_EnumMax];
        s32 temps[SkyClkThermalSensorStable_EnumMax];
        s32 power[SkyClkPowerSensorStable_EnumMax];
        u32 partLoad[SkyClkPartLoadStable_EnumMax];
        u32 voltages[SkyClkVoltageStable_EnumMax];
    } stable;

    uint64_t applicationId;
    SkyClkProfile profile;
    uint32_t freqs[SkyClkModule_EnumMax];
    uint32_t realFreqs[SkyClkModule_EnumMax];
    uint32_t overrideFreqs[SkyClkModule_EnumMax];
    int32_t temps[SkyClkThermalSensor_EnumMax];
    int32_t power[SkyClkPowerSensor_EnumMax];
    uint32_t partLoad[SkyClkPartLoad_EnumMax];
    uint32_t voltages[SkyClkVoltage_EnumMax];
    u16 speedos[SkyClkSpeedo_EnumMax];
    u16 iddq[SkyClkSpeedo_EnumMax];
    s16 waferX;
    s16 waferY;

    // Misc stuff
    GpuSchedulingMode gpuSchedulingMode;
    u8 dramID;
    bool isDram8GB;

    // Reserved for future use
    u8 reserved[0x358];
} SkyClkContext;

typedef struct
{
    union {
        uint32_t mhz[+SkyClkProfile_EnumMax * +SkyClkModule_EnumMax];
        uint32_t mhzMap[+SkyClkProfile_EnumMax][+SkyClkModule_EnumMax];
    };
} SkyClkTitleProfileList;

#define SKYCLK_FREQ_LIST_MAX 64

#define SKYCLK_GLOBAL_PROFILE_TID 0xA111111111111111

static_assert(sizeof(SkyClkContext) == 0x4F0);
