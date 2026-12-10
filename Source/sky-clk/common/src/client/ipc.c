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

/* Client for hoc-clk's kaiHEN plugin. The public hocclkIpc* functions keep the
 * legacy hoc:clk signatures; the transport is the plugin's PluginService
 * scalar messages (see <hocclk/kaihen_proto.h>). */

#define NX_SERVICE_ASSUME_NON_DOMAIN
#include <switch.h>
#include <kaihen.h>
#include <string.h>
#include <stdatomic.h>
#include <hocclk/client/ipc.h>
#include <hocclk/kaihen_proto.h>

/* One scalar reply, always KAIHEN_PLUGIN_MESSAGE_SIZE bytes on the wire. */
typedef struct
{
    u8 bytes[HOCCLK_KAIHEN_MSG_MAX];
} HocClkKaihenMsg;

static Service g_hocclkSrv;
static atomic_size_t g_refCnt;

#define HOCCLK_CLIENT_BAD_INPUT MAKERESULT(Module_Libnx, LibnxError_BadInput)

/* Opens a session to the hoc-clk plugin through kaiHEN. The caller owns *out. */
static Result OpenPlugin(Service *out)
{
    Service ro;
    Service hen;
    HenPluginName name;

    /* ro is borrowed from hbloader; it is not closed. */
    Result rc = kaihenGetRoSession(&ro);
    if (R_FAILED(rc))
        return rc;

    rc = kaihenOpenHomebrewSession(&ro, &hen);
    if (R_FAILED(rc))
        return rc;

    memset(&name, 0, sizeof(name));
    strncpy(name.name, HOCCLK_KAIHEN_PLUGIN_NAME, sizeof(name.name) - 1);
    rc = henOpenPlugin(&hen, &name, out);
    serviceClose(&hen);
    return rc;
}

/* Runs a read through a staging slot: ReadBegin, then ReadChunk until the
 * whole reply is copied. The reply must fit in outCap. */
static Result StagedRead(u32 cmd, const void *in, size_t inSize, void *out, size_t outCap, size_t *outSize)
{
    HocClkKaihenReadBegin_Args begin;
    HocClkKaihenReadBegin_Reply reply;
    Result rc;

    if (inSize > sizeof(begin.in))
        return HOCCLK_CLIENT_BAD_INPUT;

    memset(&begin, 0, sizeof(begin));
    begin.cmd = cmd;
    begin.inSize = (u32)inSize;
    if (inSize)
        memcpy(begin.in, in, inSize);

    rc = serviceDispatchInOut(&g_hocclkSrv, HocClkKaihenOp_ReadBegin, begin, reply);
    if (R_FAILED(rc))
        return rc;
    if (reply.total > outCap)
        return HOCCLK_CLIENT_BAD_INPUT;

    for (u32 off = 0; off < reply.total;)
    {
        u32 len = reply.total - off;
        if (len > HOCCLK_KAIHEN_MSG_MAX)
            len = HOCCLK_KAIHEN_MSG_MAX;

        HocClkKaihenReadChunk_Args chunk = { reply.slot, off, len };
        HocClkKaihenMsg msg;
        rc = serviceDispatchInOut(&g_hocclkSrv, HocClkKaihenOp_ReadChunk, chunk, msg);
        if (R_FAILED(rc))
            return rc;

        memcpy((u8 *)out + off, msg.bytes, len);
        off += len;
    }

    *outSize = reply.total;
    return 0;
}

/* Runs a write through a staging slot: WriteBegin, WriteChunk until the data is
 * sent, then WriteCommit, which runs cmd on the plugin. */
static Result StagedWrite(u32 cmd, const void *data, size_t total)
{
    HocClkKaihenWriteBegin_Args begin = { cmd, (u32)total };
    u32 slot = 0;
    Result rc;

    if (total == 0 || total > HOCCLK_KAIHEN_STAGE_MAX)
        return HOCCLK_CLIENT_BAD_INPUT;

    rc = serviceDispatchInOut(&g_hocclkSrv, HocClkKaihenOp_WriteBegin, begin, slot);
    if (R_FAILED(rc))
        return rc;

    for (u32 off = 0; off < total;)
    {
        u32 len = (u32)total - off;
        if (len > HOCCLK_KAIHEN_WRITE_CHUNK_MAX)
            len = HOCCLK_KAIHEN_WRITE_CHUNK_MAX;

        HocClkKaihenWriteChunk_Args chunk;
        memset(&chunk, 0, sizeof(chunk));
        chunk.slot = slot;
        chunk.offset = off;
        chunk.len = len;
        memcpy(chunk.data, (const u8 *)data + off, len);

        rc = serviceDispatchIn(&g_hocclkSrv, HocClkKaihenOp_WriteChunk, chunk);
        if (R_FAILED(rc))
            return rc;

        off += len;
    }

    return serviceDispatchIn(&g_hocclkSrv, HocClkKaihenOp_WriteCommit, slot);
}

bool hocclkIpcRunning()
{
    Service probe;
    if (R_FAILED(OpenPlugin(&probe)))
        return false;

    serviceClose(&probe);
    return true;
}

Result hocclkIpcInitialize(void)
{
    Result rc = 0;

    g_refCnt++;

    if (serviceIsActive(&g_hocclkSrv))
        return 0;

    rc = OpenPlugin(&g_hocclkSrv);

    if (R_FAILED(rc)) hocclkIpcExit();

    return rc;
}

void hocclkIpcExit(void)
{
    if (--g_refCnt == 0)
    {
        serviceClose(&g_hocclkSrv);
    }
}

Result hocclkIpcGetAPIVersion(u32* out_ver)
{
    return serviceDispatchOut(&g_hocclkSrv, HocClkIpcCmd_GetApiVersion, *out_ver);
}

Result hocclkIpcGetVersionString(char* out, size_t len)
{
    HocClkKaihenMsg msg;
    Result rc = serviceDispatchOut(&g_hocclkSrv, HocClkIpcCmd_GetVersionString, msg);
    if (R_FAILED(rc))
        return rc;

    size_t n = len < sizeof(msg.bytes) ? len : sizeof(msg.bytes);
    memcpy(out, msg.bytes, n);
    /* The string was cut short: end it in the caller's buffer. */
    if (len && n == len)
        out[len - 1] = '\0';
    return 0;
}

Result hocclkIpcGetCurrentContext(HocClkContext* out_context)
{
    size_t size = 0;
    return StagedRead(HocClkIpcCmd_GetCurrentContext, NULL, 0, out_context, sizeof(HocClkContext), &size);
}

Result hocclkIpcGetProfileCount(u64 tid, u8* out_count)
{
    return serviceDispatchInOut(&g_hocclkSrv, HocClkIpcCmd_GetProfileCount, tid, *out_count);
}

Result hocclkIpcSetEnabled(bool enabled)
{
    u8 enabledRaw = (u8)enabled;
    return serviceDispatchIn(&g_hocclkSrv, HocClkIpcCmd_SetEnabled, enabledRaw);
}

Result hocclkIpcExitCmd()
{
    return serviceDispatch(&g_hocclkSrv, HocClkIpcCmd_Exit);
}

Result hocclkIpcSetOverride(HocClkModule module, u32 hz)
{
    HocClkIpc_SetOverride_Args args = {
        .module = module,
        .hz = hz
    };
    return serviceDispatchIn(&g_hocclkSrv, HocClkIpcCmd_SetOverride, args);
}

Result hocclkIpcGetProfiles(u64 tid, HocClkTitleProfileList* out_profiles)
{
    size_t size = 0;
    return StagedRead(HocClkIpcCmd_GetProfiles, &tid, sizeof(tid), out_profiles, sizeof(HocClkTitleProfileList), &size);
}

Result hocclkIpcSetProfiles(u64 tid, HocClkTitleProfileList* profiles)
{
    HocClkIpc_SetProfiles_Args args;
    memset(&args, 0, sizeof(args));
    args.tid = tid;
    memcpy(&args.profiles, profiles, sizeof(HocClkTitleProfileList));
    return StagedWrite(HocClkIpcCmd_SetProfiles, &args, sizeof(args));
}

Result hocclkIpcGetFreqList(HocClkModule module, u32* list, u32 maxCount, u32* outCount)
{
    HocClkIpc_GetFreqList_Args args = {
        .module = module,
        .maxCount = maxCount
    };
    /* Reply: [u32 count][u32 freq[count]]. */
    u32 reply[1 + HOCCLK_FREQ_LIST_MAX];
    size_t size = 0;

    Result rc = StagedRead(HocClkIpcCmd_GetFreqList, &args, sizeof(args), reply, sizeof(reply), &size);
    if (R_FAILED(rc))
        return rc;

    if (size < sizeof(u32))
        return HOCCLK_CLIENT_BAD_INPUT;

    u32 count = reply[0];
    if (count > maxCount || size != sizeof(u32) * (1 + (size_t)count))
        return HOCCLK_CLIENT_BAD_INPUT;

    memcpy(list, &reply[1], count * sizeof(u32));
    *outCount = count;
    return 0;
}
