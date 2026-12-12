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

/* Client for hoc-clk's kaiHEN plugin. The public skyclkIpc* functions keep the
 * legacy hoc:clk signatures; the transport is the plugin's PluginService
 * scalar messages (see <skyclk/kaihen_proto.h>). */

#define NX_SERVICE_ASSUME_NON_DOMAIN
#include <switch.h>
#include <kaihen.h>
#include <string.h>
#include <stdatomic.h>
#include <skyclk/client/ipc.h>
#include <skyclk/kaihen_proto.h>

/* One scalar reply, always KAIHEN_PLUGIN_MESSAGE_SIZE bytes on the wire. */
typedef struct
{
    u8 bytes[SKYCLK_KAIHEN_MSG_MAX];
} SkyClkKaihenMsg;

static Service g_skyclkSrv;
static atomic_size_t g_refCnt;

#define SKYCLK_CLIENT_BAD_INPUT MAKERESULT(Module_Libnx, LibnxError_BadInput)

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
    strncpy(name.name, SKYCLK_KAIHEN_PLUGIN_NAME, sizeof(name.name) - 1);
    rc = henOpenPlugin(&hen, &name, out);
    serviceClose(&hen);
    return rc;
}

/* Runs a read through a staging slot: ReadBegin, then ReadChunk until the
 * whole reply is copied. The reply must fit in outCap. */
static Result StagedRead(u32 cmd, const void *in, size_t inSize, void *out, size_t outCap, size_t *outSize)
{
    SkyClkKaihenReadBegin_Args begin;
    SkyClkKaihenReadBegin_Reply reply;
    Result rc;

    if (inSize > sizeof(begin.in))
        return SKYCLK_CLIENT_BAD_INPUT;

    memset(&begin, 0, sizeof(begin));
    begin.cmd = cmd;
    begin.inSize = (u32)inSize;
    if (inSize)
        memcpy(begin.in, in, inSize);

    rc = serviceDispatchInOut(&g_skyclkSrv, SkyClkKaihenOp_ReadBegin, begin, reply);
    if (R_FAILED(rc))
        return rc;
    if (reply.total > outCap)
        return SKYCLK_CLIENT_BAD_INPUT;

    for (u32 off = 0; off < reply.total;)
    {
        u32 len = reply.total - off;
        if (len > SKYCLK_KAIHEN_MSG_MAX)
            len = SKYCLK_KAIHEN_MSG_MAX;

        SkyClkKaihenReadChunk_Args chunk = { reply.slot, off, len };
        SkyClkKaihenMsg msg;
        rc = serviceDispatchInOut(&g_skyclkSrv, SkyClkKaihenOp_ReadChunk, chunk, msg);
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
    SkyClkKaihenWriteBegin_Args begin = { cmd, (u32)total };
    u32 slot = 0;
    Result rc;

    if (total == 0 || total > SKYCLK_KAIHEN_STAGE_MAX)
        return SKYCLK_CLIENT_BAD_INPUT;

    rc = serviceDispatchInOut(&g_skyclkSrv, SkyClkKaihenOp_WriteBegin, begin, slot);
    if (R_FAILED(rc))
        return rc;

    for (u32 off = 0; off < total;)
    {
        u32 len = (u32)total - off;
        if (len > SKYCLK_KAIHEN_WRITE_CHUNK_MAX)
            len = SKYCLK_KAIHEN_WRITE_CHUNK_MAX;

        SkyClkKaihenWriteChunk_Args chunk;
        memset(&chunk, 0, sizeof(chunk));
        chunk.slot = slot;
        chunk.offset = off;
        chunk.len = len;
        memcpy(chunk.data, (const u8 *)data + off, len);

        rc = serviceDispatchIn(&g_skyclkSrv, SkyClkKaihenOp_WriteChunk, chunk);
        if (R_FAILED(rc))
            return rc;

        off += len;
    }

    return serviceDispatchIn(&g_skyclkSrv, SkyClkKaihenOp_WriteCommit, slot);
}

bool skyclkIpcRunning()
{
    Service probe;
    if (R_FAILED(OpenPlugin(&probe)))
        return false;

    serviceClose(&probe);
    return true;
}

Result skyclkIpcInitialize(void)
{
    Result rc = 0;

    g_refCnt++;

    if (serviceIsActive(&g_skyclkSrv))
        return 0;

    rc = OpenPlugin(&g_skyclkSrv);

    if (R_FAILED(rc)) skyclkIpcExit();

    return rc;
}

void skyclkIpcExit(void)
{
    if (--g_refCnt == 0)
    {
        serviceClose(&g_skyclkSrv);
    }
}

Result skyclkIpcGetAPIVersion(u32* out_ver)
{
    return serviceDispatchOut(&g_skyclkSrv, SkyClkIpcCmd_GetApiVersion, *out_ver);
}

Result skyclkIpcGetVersionString(char* out, size_t len)
{
    SkyClkKaihenMsg msg;
    Result rc = serviceDispatchOut(&g_skyclkSrv, SkyClkIpcCmd_GetVersionString, msg);
    if (R_FAILED(rc))
        return rc;

    size_t n = len < sizeof(msg.bytes) ? len : sizeof(msg.bytes);
    memcpy(out, msg.bytes, n);
    /* The string was cut short: end it in the caller's buffer. */
    if (len && n == len)
        out[len - 1] = '\0';
    return 0;
}

Result skyclkIpcGetCurrentContext(SkyClkContext* out_context)
{
    size_t size = 0;
    return StagedRead(SkyClkIpcCmd_GetCurrentContext, NULL, 0, out_context, sizeof(SkyClkContext), &size);
}

Result skyclkIpcGetProfileCount(u64 tid, u8* out_count)
{
    return serviceDispatchInOut(&g_skyclkSrv, SkyClkIpcCmd_GetProfileCount, tid, *out_count);
}

Result skyclkIpcSetEnabled(bool enabled)
{
    u8 enabledRaw = (u8)enabled;
    return serviceDispatchIn(&g_skyclkSrv, SkyClkIpcCmd_SetEnabled, enabledRaw);
}

Result skyclkIpcExitCmd()
{
    return serviceDispatch(&g_skyclkSrv, SkyClkIpcCmd_Exit);
}

Result skyclkIpcSetOverride(SkyClkModule module, u32 hz)
{
    SkyClkIpc_SetOverride_Args args = {
        .module = module,
        .hz = hz
    };
    return serviceDispatchIn(&g_skyclkSrv, SkyClkIpcCmd_SetOverride, args);
}

Result skyclkIpcGetProfiles(u64 tid, SkyClkTitleProfileList* out_profiles)
{
    size_t size = 0;
    return StagedRead(SkyClkIpcCmd_GetProfiles, &tid, sizeof(tid), out_profiles, sizeof(SkyClkTitleProfileList), &size);
}

Result skyclkIpcSetProfiles(u64 tid, SkyClkTitleProfileList* profiles)
{
    SkyClkIpc_SetProfiles_Args args;
    memset(&args, 0, sizeof(args));
    args.tid = tid;
    memcpy(&args.profiles, profiles, sizeof(SkyClkTitleProfileList));
    return StagedWrite(SkyClkIpcCmd_SetProfiles, &args, sizeof(args));
}

Result skyclkIpcGetFreqList(SkyClkModule module, u32* list, u32 maxCount, u32* outCount)
{
    SkyClkIpc_GetFreqList_Args args = {
        .module = module,
        .maxCount = maxCount
    };
    /* Reply: [u32 count][u32 freq[count]]. */
    u32 reply[1 + SKYCLK_FREQ_LIST_MAX];
    size_t size = 0;

    Result rc = StagedRead(SkyClkIpcCmd_GetFreqList, &args, sizeof(args), reply, sizeof(reply), &size);
    if (R_FAILED(rc))
        return rc;

    if (size < sizeof(u32))
        return SKYCLK_CLIENT_BAD_INPUT;

    u32 count = reply[0];
    if (count > maxCount || size != sizeof(u32) * (1 + (size_t)count))
        return SKYCLK_CLIENT_BAD_INPUT;

    memcpy(list, &reply[1], count * sizeof(u32));
    *outCount = count;
    return 0;
}

Result skyclkIpcGetConfigValues(u64 out_values[SkyClkConfigValue_EnumMax])
{
    for (u32 start = 0; start < SkyClkConfigValue_EnumMax; start += SKYCLK_CONFIG_CHUNK_MAX)
    {
        u32 count = SkyClkConfigValue_EnumMax - start;
        if (count > SKYCLK_CONFIG_CHUNK_MAX)
            count = SKYCLK_CONFIG_CHUNK_MAX;

        SkyClkIpc_GetConfigValues_Args args = { start, count };
        SkyClkKaihenMsg msg;
        Result rc = serviceDispatchInOut(&g_skyclkSrv, SkyClkIpcCmd_GetConfigValues, args, msg);
        if (R_FAILED(rc))
            return rc;

        memcpy(&out_values[start], msg.bytes, count * sizeof(u64));
    }
    return 0;
}

Result skyclkIpcSetConfigValues(SkyClkConfigValue first, const u64* values, u32 count)
{
    if ((u32)first >= SkyClkConfigValue_EnumMax || count > SkyClkConfigValue_EnumMax - (u32)first)
        return SKYCLK_CLIENT_BAD_INPUT;

    for (u32 done = 0; done < count; done += SKYCLK_CONFIG_CHUNK_MAX)
    {
        u32 n = count - done;
        if (n > SKYCLK_CONFIG_CHUNK_MAX)
            n = SKYCLK_CONFIG_CHUNK_MAX;

        SkyClkIpc_SetConfigValues_Args args;
        memset(&args, 0, sizeof(args));
        args.start = (u32)first + done;
        args.count = n;
        memcpy(args.values, &values[done], n * sizeof(u64));

        Result rc = serviceDispatchIn(&g_skyclkSrv, SkyClkIpcCmd_SetConfigValues, args);
        if (R_FAILED(rc))
            return rc;
    }
    return 0;
}
