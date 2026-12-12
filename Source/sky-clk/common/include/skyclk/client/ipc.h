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

#include "types.h"
#include "../config.h"
#include "../board.h"
#include "../ipc.h"

bool skyclkIpcRunning();
Result skyclkIpcInitialize(void);
void skyclkIpcExit(void);

Result skyclkIpcGetAPIVersion(u32* out_ver);
Result skyclkIpcGetVersionString(char* out, size_t len);
Result skyclkIpcGetCurrentContext(SkyClkContext* out_context);
Result skyclkIpcGetProfileCount(u64 tid, u8* out_count);
Result skyclkIpcSetEnabled(bool enabled);
Result skyclkIpcExitCmd();
Result skyclkIpcSetOverride(SkyClkModule module, u32 hz);
Result skyclkIpcGetProfiles(u64 tid, SkyClkTitleProfileList* out_profiles);
Result skyclkIpcSetProfiles(u64 tid, SkyClkTitleProfileList* profiles);
Result skyclkIpcGetFreqList(SkyClkModule module, u32* list, u32 maxCount, u32* outCount);

/* Config values are moved SKYCLK_CONFIG_CHUNK_MAX at a time; these loop over the chunks. */
Result skyclkIpcGetConfigValues(u64 out_values[SkyClkConfigValue_EnumMax]);
Result skyclkIpcSetConfigValues(SkyClkConfigValue first, const u64* values, u32 count);

static inline Result skyclkIpcSetConfigValue(SkyClkConfigValue val, u64 value)
{
    return skyclkIpcSetConfigValues(val, &value, 1);
}

static inline Result skyclkIpcRemoveOverride(SkyClkModule module)
{
    return skyclkIpcSetOverride(module, 0);
}
