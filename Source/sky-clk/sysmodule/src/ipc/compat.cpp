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

#include <cstring>

#include <hocclk.h>

#include "../file/config.hpp"
#include "../mgr/clock_manager.hpp"
#include "compat.hpp"

namespace ipc::compat {

    namespace {

        Result Reply(void *out, size_t outCap, size_t *outSize, const void *src, size_t len) {
            if (len > outCap) {
                return HOCCLK_ERROR(Generic);
            }
            if (len) {
                memcpy(out, src, len);
            }
            *outSize = len;
            return 0;
        }

        template <typename T>
        bool ReadArg(const void *in, size_t inSize, T *dst) {
            if (inSize < sizeof(T)) {
                return false;
            }
            memcpy(dst, in, sizeof(T));
            return true;
        }

    }  // namespace

    Result Execute(u32 cmd, const void *in, size_t inSize, void *out, size_t outCap, size_t *outSize) {
        *outSize = 0;

        switch (cmd) {
            case HocClkIpcCmd_GetApiVersion: {
                const u32 version = HOCCLK_IPC_API_VERSION;
                return Reply(out, outCap, outSize, &version, sizeof(version));
            }

            case HocClkIpcCmd_GetVersionString:
                /* Includes the terminating NUL. */
                return Reply(out, outCap, outSize, TARGET_VERSION, strlen(TARGET_VERSION) + 1);

            case HocClkIpcCmd_GetCurrentContext: {
                const HocClkContext ctx = mgr::GetCurrentContext();
                return Reply(out, outCap, outSize, &ctx, sizeof(ctx));
            }

            case HocClkIpcCmd_Exit:
                mgr::SetRunning(false);
                return 0;

            case HocClkIpcCmd_GetProfileCount: {
                std::uint64_t tid = 0;
                if (!ReadArg(in, inSize, &tid)) {
                    return HOCCLK_ERROR(Generic);
                }
                if (!file::config::HasProfilesLoaded()) {
                    return HOCCLK_ERROR(ConfigNotLoaded);
                }
                const std::uint8_t count = file::config::GetProfileCount(tid);
                return Reply(out, outCap, outSize, &count, sizeof(count));
            }

            case HocClkIpcCmd_GetProfiles: {
                std::uint64_t tid = 0;
                if (!ReadArg(in, inSize, &tid)) {
                    return HOCCLK_ERROR(Generic);
                }
                if (!file::config::HasProfilesLoaded()) {
                    return HOCCLK_ERROR(ConfigNotLoaded);
                }
                HocClkTitleProfileList profiles = {};
                file::config::GetProfiles(tid, &profiles);
                return Reply(out, outCap, outSize, &profiles, sizeof(profiles));
            }

            case HocClkIpcCmd_SetProfiles: {
                HocClkIpc_SetProfiles_Args args = {};
                if (!ReadArg(in, inSize, &args)) {
                    return HOCCLK_ERROR(Generic);
                }
                if (!file::config::HasProfilesLoaded()) {
                    return HOCCLK_ERROR(ConfigNotLoaded);
                }
                if (!file::config::SetProfiles(args.tid, &args.profiles, true)) {
                    return HOCCLK_ERROR(ConfigSaveFailed);
                }
                return 0;
            }

            case HocClkIpcCmd_SetEnabled: {
                std::uint8_t enabled = 0;
                if (!ReadArg(in, inSize, &enabled)) {
                    return HOCCLK_ERROR(Generic);
                }
                file::config::SetEnabled(enabled);
                return 0;
            }

            case HocClkIpcCmd_SetOverride: {
                HocClkIpc_SetOverride_Args args = {};
                if (!ReadArg(in, inSize, &args)) {
                    return HOCCLK_ERROR(Generic);
                }
                if (!HOCCLK_ENUM_VALID(HocClkModule, args.module)) {
                    return HOCCLK_ERROR(Generic);
                }
                file::config::SetOverrideHz(args.module, args.hz);
                return 0;
            }

            case HocClkIpcCmd_GetFreqList: {
                HocClkIpc_GetFreqList_Args args = {};
                if (!ReadArg(in, inSize, &args)) {
                    return HOCCLK_ERROR(Generic);
                }
                if (!HOCCLK_ENUM_VALID(HocClkModule, args.module) || args.maxCount > HOCCLK_FREQ_LIST_MAX) {
                    return HOCCLK_ERROR(Generic);
                }

                std::uint32_t list[HOCCLK_FREQ_LIST_MAX] = {};
                std::uint32_t count = 0;
                mgr::GetFreqList(args.module, list, args.maxCount, &count);

                /* Reply: [count][freq[count]]. */
                std::uint32_t reply[1 + HOCCLK_FREQ_LIST_MAX] = {};
                reply[0] = count;
                memcpy(&reply[1], list, count * sizeof(std::uint32_t));
                return Reply(out, outCap, outSize, reply, (1 + count) * sizeof(std::uint32_t));
            }

            default:
                return HOCCLK_ERROR(Generic);
        }
    }

}  // namespace ipc::compat
