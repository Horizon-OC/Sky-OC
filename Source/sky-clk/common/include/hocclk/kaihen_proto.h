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

/*
 * Wire protocol between hoc-clk's kaiHEN plugin and its clients.
 *
 * The plugin is a kaiHEN PluginService scalar handler: each request has a
 * command ID and at most KAIHEN_PLUGIN_MESSAGE_SIZE (64) bytes of input, and
 * each reply has at most 64 bytes of output. The legacy HocClkIpcCmd values
 * (ipc.h) keep their meaning:
 *
 *   - Direct commands (GetApiVersion, GetVersionString, Exit, GetProfileCount,
 *     SetEnabled, SetOverride) send their legacy input and get their legacy
 *     output in one call.
 *   - Staged commands (GetCurrentContext, GetProfiles, GetFreqList,
 *     SetProfiles) move more than 64 bytes. They run through a staging slot:
 *
 *       read:   ReadBegin(cmd, input)  -> slot, total
 *               ReadChunk(slot, off, len) ... until off + len == total
 *       write:  WriteBegin(cmd, total) -> slot
 *               WriteChunk(slot, off, len, data) ... until filled == total
 *               WriteCommit(slot)      -> result of cmd
 *
 *     A slot is released when its last read chunk is returned, when a write
 *     commits, or when it is evicted for a newer transfer. The plugin keeps
 *     HOCCLK_KAIHEN_SLOT_COUNT slots.
 *
 * The output of GetFreqList is [u32 count][u32 freq[count]].
 */
#pragma once

#include <stdint.h>

#include "ipc.h"

/* kaiHEN plugin name: the plugin's /kaihen/plugins/<name>.nso filename without .nso.
 * Must match the sysmodule's TARGET in sysmodule/Makefile. */
#define HOCCLK_KAIHEN_PLUGIN_NAME "sky-clk"

/* Largest scalar request and reply of kaiHEN PluginService. */
#define HOCCLK_KAIHEN_MSG_MAX 64

/* Staged transfers. */
enum HocClkKaihenOp
{
    HocClkKaihenOp_ReadBegin  = 0x100,
    HocClkKaihenOp_ReadChunk  = 0x101,
    HocClkKaihenOp_WriteBegin = 0x102,
    HocClkKaihenOp_WriteChunk = 0x103,
    HocClkKaihenOp_WriteCommit = 0x104,
};

#define HOCCLK_KAIHEN_SLOT_COUNT 4

/* Bytes one slot holds. Must cover HocClkContext, the profile arguments and
 * the frequency list reply; the asserts below check this. */
#define HOCCLK_KAIHEN_STAGE_MAX 0x500

/* Bytes of legacy input that ReadBegin can carry. */
#define HOCCLK_KAIHEN_READ_INPUT_MAX 56

/* Bytes of data that one WriteChunk can carry. */
#define HOCCLK_KAIHEN_WRITE_CHUNK_MAX 52

typedef struct
{
    uint32_t cmd;                              /* HocClkIpcCmd to run */
    uint32_t inSize;                           /* bytes of in[] used */
    uint8_t in[HOCCLK_KAIHEN_READ_INPUT_MAX];  /* legacy input of cmd */
} HocClkKaihenReadBegin_Args;

typedef struct
{
    uint32_t slot;
    uint32_t total;                            /* bytes the read returns */
} HocClkKaihenReadBegin_Reply;

typedef struct
{
    uint32_t slot;
    uint32_t offset;
    uint32_t len;                              /* at most 64 */
} HocClkKaihenReadChunk_Args;

typedef struct
{
    uint32_t cmd;                              /* HocClkIpcCmd to run at commit */
    uint32_t total;                            /* bytes of its legacy input */
} HocClkKaihenWriteBegin_Args;

typedef struct
{
    uint32_t slot;
    uint32_t offset;                           /* must equal bytes written so far */
    uint32_t len;
    uint8_t data[HOCCLK_KAIHEN_WRITE_CHUNK_MAX];
} HocClkKaihenWriteChunk_Args;

#ifdef __cplusplus
#define HOCCLK_KAIHEN_ASSERT(cond, msg) static_assert(cond, msg)
#else
#define HOCCLK_KAIHEN_ASSERT(cond, msg) _Static_assert(cond, msg)
#endif

HOCCLK_KAIHEN_ASSERT(sizeof(HocClkKaihenReadBegin_Args) == HOCCLK_KAIHEN_MSG_MAX, "ReadBegin request must fit one message");
HOCCLK_KAIHEN_ASSERT(sizeof(HocClkKaihenReadChunk_Args) <= HOCCLK_KAIHEN_MSG_MAX, "ReadChunk request must fit one message");
HOCCLK_KAIHEN_ASSERT(sizeof(HocClkKaihenWriteChunk_Args) == HOCCLK_KAIHEN_MSG_MAX, "WriteChunk request must fit one message");
HOCCLK_KAIHEN_ASSERT(sizeof(HocClkContext) <= HOCCLK_KAIHEN_STAGE_MAX, "slot must hold HocClkContext");
HOCCLK_KAIHEN_ASSERT(sizeof(HocClkIpc_SetProfiles_Args) <= HOCCLK_KAIHEN_STAGE_MAX, "slot must hold SetProfiles args");
HOCCLK_KAIHEN_ASSERT((1 + HOCCLK_FREQ_LIST_MAX) * sizeof(uint32_t) <= HOCCLK_KAIHEN_STAGE_MAX, "slot must hold the freq list reply");
