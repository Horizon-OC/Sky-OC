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
#include "clock_manager.h"

#define SKYCLK_IPC_API_VERSION 3
#define SKYCLK_IPC_SERVICE_NAME "hoc:clk"

enum SkyClkIpcCmd
{
    SkyClkIpcCmd_GetApiVersion = 0,
    SkyClkIpcCmd_GetVersionString = 1,
    SkyClkIpcCmd_GetCurrentContext = 2,
    SkyClkIpcCmd_Exit = 3,
    SkyClkIpcCmd_GetProfileCount = 4,
    SkyClkIpcCmd_GetProfiles = 5,
    SkyClkIpcCmd_SetProfiles = 6,
    SkyClkIpcCmd_SetEnabled = 7,
    SkyClkIpcCmd_SetOverride = 8,
    SkyClkIpcCmd_GetFreqList = 9,
};

typedef struct
{
    uint64_t tid;
    SkyClkTitleProfileList profiles;
} SkyClkIpc_SetProfiles_Args;

typedef struct
{
    SkyClkModule module;
    uint32_t hz;
} SkyClkIpc_SetOverride_Args;

typedef struct
{
    SkyClkModule module;
    uint32_t maxCount;
} SkyClkIpc_GetFreqList_Args;

