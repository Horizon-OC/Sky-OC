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

#pragma once
#include <skyclk.h>
#include <switch.h>

/* GPU undervolt disabled as it will race with AVFS governor/NAPLL */
#ifndef SKYCLK_ENABLE_GPU_UNDERVOLT
#define SKYCLK_ENABLE_GPU_UNDERVOLT 0
#endif


namespace board {

    constexpr u32 GpuVoltTableTempCount = 6;
    constexpr u32 GpuVoltFreqTempCount  = 32;
    constexpr size_t GpuVoltTableSize   = GpuVoltTableTempCount * GpuVoltFreqTempCount;

    struct GpuVoltData {
        u32 voltTableStock[GpuVoltTableTempCount][GpuVoltFreqTempCount] = {};
        u32 voltTableRamOc[GpuVoltTableTempCount][GpuVoltFreqTempCount] = {};
        u32 voltTableLive[GpuVoltTableTempCount][GpuVoltFreqTempCount]  = {};

        u32 ramVmin;
    };

    u32 GetVoltage(SkyClkVoltage voltage);
    void SetGpuVoltHz(u32 gpuHz);
    void RefreshGpuVoltConfig(u32 gpuHz);
    void OpenVoltageSessions();
    void CloseVoltageSessions();

}  // namespace board
