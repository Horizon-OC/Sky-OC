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

#define SKYCLK_IPC_API_VERSION 5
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
    SkyClkIpcCmd_GetConfigValues = 10,
    SkyClkIpcCmd_SetConfigValues = 11,
};

/* The config values are moved SKYCLK_CONFIG_CHUNK_MAX at a time, so each request
 * and reply fits in one 64 byte kaiHEN message. Values are addressed by
 * SkyClkConfigValue index: a request covers [start, start + count). */
#define SKYCLK_CONFIG_CHUNK_MAX 5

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

/* Reply: uint64_t values[count]. */
typedef struct
{
    uint32_t start;
    uint32_t count;
} SkyClkIpc_GetConfigValues_Args;

/* Every value is validated before any is applied; invalid input changes nothing. */
typedef struct
{
    uint32_t start;
    uint32_t count;
    uint64_t values[SKYCLK_CONFIG_CHUNK_MAX];
} SkyClkIpc_SetConfigValues_Args;
