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

#include <atomic>
#include <cstring>

#include <skyclk/kaihen_proto.h>
#include <kaihen/plugin.h>

#include "../file/errors.hpp"
#include "../file/file_utils.hpp"
#include "compat.hpp"
#include "kaihen_service.hpp"

namespace ipc::kaihen {

    namespace {

        /* kaiHEN's worker thread is the only caller of Handler, so the slot table
         * needs no lock. */

        enum SlotKind : u8 {
            SlotKind_Free = 0,
            SlotKind_Read,
            SlotKind_Write,
        };

        struct Slot {
            SlotKind kind;
            u32 id;        /* (seq << 8) | (index + 1); never 0 */
            u64 seq;       /* allocation order, for eviction */
            u32 cmd;       /* write slots: the command to run at commit */
            u32 total;     /* bytes in data[] */
            u32 filled;    /* write slots: bytes written so far */
            u8 data[SKYCLK_KAIHEN_STAGE_MAX];
        };

        PluginService g_service = {};
        bool g_started = false;
        std::atomic_bool g_ready{ false };

        Slot g_slots[SKYCLK_KAIHEN_SLOT_COUNT];
        u64 g_seq = 0;

        /* Takes a free slot, or evicts the oldest transfer when all are busy. */
        Slot *AllocSlot(SlotKind kind) {
            Slot *pick = nullptr;
            for (auto &slot : g_slots) {
                if (slot.kind == SlotKind_Free) {
                    pick = &slot;
                    break;
                }
            }
            if (!pick) {
                pick = &g_slots[0];
                for (auto &slot : g_slots) {
                    if (slot.seq < pick->seq) {
                        pick = &slot;
                    }
                }
            }

            const u64 seq = ++g_seq;
            pick->kind = kind;
            pick->seq = seq;
            pick->id = (u32)((seq & 0xFFFFFFu) << 8) | (u32)((pick - g_slots) + 1);
            pick->cmd = 0;
            pick->total = 0;
            pick->filled = 0;
            return pick;
        }

        /* Finds the slot of a live transfer, or nullptr for a stale or unknown id. */
        Slot *FindSlot(u32 id, SlotKind kind) {
            const u32 index = id & 0xFFu;
            if (index == 0 || index > SKYCLK_KAIHEN_SLOT_COUNT) {
                return nullptr;
            }
            Slot *slot = &g_slots[index - 1];
            return (slot->kind == kind && slot->id == id) ? slot : nullptr;
        }

        template <typename T>
        bool ReadRequest(const void *input, size_t input_size, T *dst) {
            if (input_size < sizeof(T)) {
                return false;
            }
            memcpy(dst, input, sizeof(T));
            return true;
        }

        Result ReadBegin(const void *input, size_t input_size, void *output, size_t *output_size) {
            SkyClkKaihenReadBegin_Args args = {};
            if (!ReadRequest(input, input_size, &args) || args.inSize > sizeof(args.in)) {
                return SKYCLK_ERROR(Generic);
            }

            /* Only commands that reply with more than one message are staged. */
            switch (args.cmd) {
                case SkyClkIpcCmd_GetCurrentContext:
                case SkyClkIpcCmd_GetProfiles:
                case SkyClkIpcCmd_GetFreqList:
                    break;
                default:
                    return SKYCLK_ERROR(Generic);
            }

            Slot *slot = AllocSlot(SlotKind_Read);
            size_t total = 0;
            Result rc = compat::Execute(args.cmd, args.in, args.inSize, slot->data, sizeof(slot->data), &total);
            if (R_FAILED(rc)) {
                slot->kind = SlotKind_Free;
                return rc;
            }
            slot->total = (u32)total;
            if (total == 0) {
                /* Nothing to read, so no ReadChunk will release the slot. */
                slot->kind = SlotKind_Free;
            }

            const SkyClkKaihenReadBegin_Reply reply = { slot->id, (u32)total };
            memcpy(output, &reply, sizeof(reply));
            *output_size = sizeof(reply);
            return 0;
        }

        Result ReadChunk(const void *input, size_t input_size, void *output, size_t *output_size) {
            SkyClkKaihenReadChunk_Args args = {};
            if (!ReadRequest(input, input_size, &args) || args.len > SKYCLK_KAIHEN_MSG_MAX) {
                return SKYCLK_ERROR(Generic);
            }

            Slot *slot = FindSlot(args.slot, SlotKind_Read);
            if (!slot || args.offset > slot->total || args.len > slot->total - args.offset) {
                return SKYCLK_ERROR(Generic);
            }

            /* Always a full message, so the client's fixed-size reply matches.
             * It copies only args.len bytes. */
            memset(output, 0, SKYCLK_KAIHEN_MSG_MAX);
            memcpy(output, slot->data + args.offset, args.len);
            *output_size = SKYCLK_KAIHEN_MSG_MAX;
            if (args.offset + args.len == slot->total) {
                slot->kind = SlotKind_Free;
            }
            return 0;
        }

        Result WriteBegin(const void *input, size_t input_size, void *output, size_t *output_size) {
            SkyClkKaihenWriteBegin_Args args = {};
            if (!ReadRequest(input, input_size, &args)) {
                return SKYCLK_ERROR(Generic);
            }
            /* Only SetProfiles takes a staged input, and its size is fixed. */
            if (args.cmd != SkyClkIpcCmd_SetProfiles || args.total != sizeof(SkyClkIpc_SetProfiles_Args)) {
                return SKYCLK_ERROR(Generic);
            }

            Slot *slot = AllocSlot(SlotKind_Write);
            slot->cmd = args.cmd;
            slot->total = args.total;

            const u32 id = slot->id;
            memcpy(output, &id, sizeof(id));
            *output_size = sizeof(id);
            return 0;
        }

        Result WriteChunk(const void *input, size_t input_size, void *output, size_t *output_size) {
            (void)output;
            SkyClkKaihenWriteChunk_Args args = {};
            if (!ReadRequest(input, input_size, &args) || args.len > sizeof(args.data)) {
                return SKYCLK_ERROR(Generic);
            }

            Slot *slot = FindSlot(args.slot, SlotKind_Write);
            /* Chunks arrive in order: offset must be the bytes written so far. */
            if (!slot || args.offset != slot->filled || args.len > slot->total - slot->filled) {
                return SKYCLK_ERROR(Generic);
            }

            memcpy(slot->data + args.offset, args.data, args.len);
            slot->filled += args.len;
            *output_size = 0;
            return 0;
        }

        Result WriteCommit(const void *input, size_t input_size, void *output, size_t *output_size) {
            (void)output;
            u32 id = 0;
            if (!ReadRequest(input, input_size, &id)) {
                return SKYCLK_ERROR(Generic);
            }

            Slot *slot = FindSlot(id, SlotKind_Write);
            if (!slot || slot->filled != slot->total) {
                return SKYCLK_ERROR(Generic);
            }

            /* The slot is released whatever the command returns, so a failed commit
             * cannot leave a half-written transfer behind. */
            const u32 cmd = slot->cmd;
            const u32 total = slot->total;
            slot->kind = SlotKind_Free;

            size_t outSize = 0;
            Result rc = compat::Execute(cmd, slot->data, total, nullptr, 0, &outSize);
            *output_size = 0;
            return rc;
        }

        Result Handler(u32 command_id, const void *input, size_t input_size, void *output, size_t *output_size, void *context) {
            (void)context;
            *output_size = 0;

            if (!g_ready.load()) {
                return SKYCLK_ERROR(NotReady);
            }

            switch (command_id) {
                /* Legacy commands whose request and reply both fit in one message. */
                case SkyClkIpcCmd_GetApiVersion:
                case SkyClkIpcCmd_GetVersionString:
                case SkyClkIpcCmd_Exit:
                case SkyClkIpcCmd_GetProfileCount:
                case SkyClkIpcCmd_SetEnabled:
                case SkyClkIpcCmd_SetOverride:
                case SkyClkIpcCmd_GetConfigValues:
                case SkyClkIpcCmd_SetConfigValues: {
                    size_t outSize = 0;
                    Result rc = compat::Execute(command_id, input, input_size, output, SKYCLK_KAIHEN_MSG_MAX, &outSize);
                    if (R_SUCCEEDED(rc)) {
                        if (command_id == SkyClkIpcCmd_GetVersionString || command_id == SkyClkIpcCmd_GetConfigValues) {
                            /* The client reads a fixed 64-byte reply for these. */
                            memset((u8 *)output + outSize, 0, SKYCLK_KAIHEN_MSG_MAX - outSize);
                            outSize = SKYCLK_KAIHEN_MSG_MAX;
                        }
                        *output_size = outSize;
                    }
                    return rc;
                }

                case SkyClkKaihenOp_ReadBegin:
                    return ReadBegin(input, input_size, output, output_size);
                case SkyClkKaihenOp_ReadChunk:
                    return ReadChunk(input, input_size, output, output_size);
                case SkyClkKaihenOp_WriteBegin:
                    return WriteBegin(input, input_size, output, output_size);
                case SkyClkKaihenOp_WriteChunk:
                    return WriteChunk(input, input_size, output, output_size);
                case SkyClkKaihenOp_WriteCommit:
                    return WriteCommit(input, input_size, output, output_size);

                default:
                    return KAIHEN_RESULT_UNKNOWN_COMMAND;
            }
        }

    }  // namespace

    Result Start(Handle control_session) {
        Result rc = pluginServiceStart(&g_service, control_session, Handler, nullptr);
        if (R_SUCCEEDED(rc)) {
            g_started = true;
        }
        return rc;
    }

    Result AcceptExit(Handle *out_exit_event) {
        return pluginServiceAcceptExit(&g_service, out_exit_event);
    }

    void SetReady(bool ready) {
        g_ready.store(ready);
    }

    void Stop() {
        g_ready.store(false);
        if (!g_started) {
            return;
        }
        g_started = false;

        Result rc = pluginServiceStop(&g_service);
        if (R_FAILED(rc)) {
            file::utils::LogLine("pluginServiceStop failed: 0x%x", rc);
        }
        for (auto &slot : g_slots) {
            slot.kind = SlotKind_Free;
        }
    }

}  // namespace ipc::kaihen
