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

#include <cstring>

#include <skyclk.h>

#include "../file/config.hpp"
#include "../mgr/clock_manager.hpp"
#include "compat.hpp"

namespace ipc::compat {

    namespace {

        Result Reply(void *out, size_t outCap, size_t *outSize, const void *src, size_t len) {
            if (len > outCap) {
                return SKYCLK_ERROR(Generic);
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

        bool ValidConfigRange(std::uint32_t start, std::uint32_t count) {
            return count > 0 && count <= SKYCLK_CONFIG_CHUNK_MAX && start < SkyClkConfigValue_EnumMax &&
                   count <= SkyClkConfigValue_EnumMax - start;
        }

    }  // namespace

    Result Execute(u32 cmd, const void *in, size_t inSize, void *out, size_t outCap, size_t *outSize) {
        *outSize = 0;

        switch (cmd) {
            case SkyClkIpcCmd_GetApiVersion: {
                const u32 version = SKYCLK_IPC_API_VERSION;
                return Reply(out, outCap, outSize, &version, sizeof(version));
            }

            case SkyClkIpcCmd_GetVersionString:
                /* Includes the terminating NUL. */
                return Reply(out, outCap, outSize, TARGET_VERSION, strlen(TARGET_VERSION) + 1);

            case SkyClkIpcCmd_GetCurrentContext: {
                const SkyClkContext ctx = mgr::GetCurrentContext();
                return Reply(out, outCap, outSize, &ctx, sizeof(ctx));
            }

            case SkyClkIpcCmd_Exit:
                mgr::SetRunning(false);
                return 0;

            case SkyClkIpcCmd_GetProfileCount: {
                std::uint64_t tid = 0;
                if (!ReadArg(in, inSize, &tid)) {
                    return SKYCLK_ERROR(Generic);
                }
                if (!file::config::HasProfilesLoaded()) {
                    return SKYCLK_ERROR(ConfigNotLoaded);
                }
                const std::uint8_t count = file::config::GetProfileCount(tid);
                return Reply(out, outCap, outSize, &count, sizeof(count));
            }

            case SkyClkIpcCmd_GetProfiles: {
                std::uint64_t tid = 0;
                if (!ReadArg(in, inSize, &tid)) {
                    return SKYCLK_ERROR(Generic);
                }
                if (!file::config::HasProfilesLoaded()) {
                    return SKYCLK_ERROR(ConfigNotLoaded);
                }
                SkyClkTitleProfileList profiles = {};
                file::config::GetProfiles(tid, &profiles);
                return Reply(out, outCap, outSize, &profiles, sizeof(profiles));
            }

            case SkyClkIpcCmd_SetProfiles: {
                SkyClkIpc_SetProfiles_Args args = {};
                if (!ReadArg(in, inSize, &args)) {
                    return SKYCLK_ERROR(Generic);
                }
                if (!file::config::HasProfilesLoaded()) {
                    return SKYCLK_ERROR(ConfigNotLoaded);
                }
                if (!file::config::SetProfiles(args.tid, &args.profiles, true)) {
                    return SKYCLK_ERROR(ConfigSaveFailed);
                }
                return 0;
            }

            case SkyClkIpcCmd_SetEnabled: {
                std::uint8_t enabled = 0;
                if (!ReadArg(in, inSize, &enabled)) {
                    return SKYCLK_ERROR(Generic);
                }
                file::config::SetEnabled(enabled);
                return 0;
            }

            case SkyClkIpcCmd_SetOverride: {
                SkyClkIpc_SetOverride_Args args = {};
                if (!ReadArg(in, inSize, &args)) {
                    return SKYCLK_ERROR(Generic);
                }
                if (!SKYCLK_ENUM_VALID(SkyClkModule, args.module)) {
                    return SKYCLK_ERROR(Generic);
                }
                file::config::SetOverrideHz(args.module, args.hz);
                return 0;
            }

            case SkyClkIpcCmd_GetFreqList: {
                SkyClkIpc_GetFreqList_Args args = {};
                if (!ReadArg(in, inSize, &args)) {
                    return SKYCLK_ERROR(Generic);
                }
                if (!SKYCLK_ENUM_VALID(SkyClkModule, args.module) || args.maxCount > SKYCLK_FREQ_LIST_MAX) {
                    return SKYCLK_ERROR(Generic);
                }

                std::uint32_t list[SKYCLK_FREQ_LIST_MAX] = {};
                std::uint32_t count = 0;
                mgr::GetFreqList(args.module, list, args.maxCount, &count);

                /* Reply: [count][freq[count]]. */
                std::uint32_t reply[1 + SKYCLK_FREQ_LIST_MAX] = {};
                reply[0] = count;
                memcpy(&reply[1], list, count * sizeof(std::uint32_t));
                return Reply(out, outCap, outSize, reply, (1 + count) * sizeof(std::uint32_t));
            }

            case SkyClkIpcCmd_GetConfigValues: {
                SkyClkIpc_GetConfigValues_Args args = {};
                if (!ReadArg(in, inSize, &args) || !ValidConfigRange(args.start, args.count)) {
                    return SKYCLK_ERROR(Generic);
                }

                std::uint64_t values[SKYCLK_CONFIG_CHUNK_MAX] = {};
                for (std::uint32_t i = 0; i < args.count; i++) {
                    values[i] = file::config::GetConfigValue((SkyClkConfigValue)(args.start + i));
                }
                return Reply(out, outCap, outSize, values, args.count * sizeof(std::uint64_t));
            }

            case SkyClkIpcCmd_SetConfigValues: {
                SkyClkIpc_SetConfigValues_Args args = {};
                if (!ReadArg(in, inSize, &args) || !ValidConfigRange(args.start, args.count)) {
                    return SKYCLK_ERROR(Generic);
                }

                /* Validate everything first so a bad value leaves the config untouched. */
                for (std::uint32_t i = 0; i < args.count; i++) {
                    if (!skyclkValidConfigValue((SkyClkConfigValue)(args.start + i), args.values[i])) {
                        return SKYCLK_ERROR(Generic);
                    }
                }
                for (std::uint32_t i = 0; i < args.count; i++) {
                    if (!file::config::SetConfigValue((SkyClkConfigValue)(args.start + i), args.values[i], true)) {
                        return SKYCLK_ERROR(ConfigSaveFailed);
                    }
                }
                return 0;
            }

            default:
                return SKYCLK_ERROR(Generic);
        }
    }

}  // namespace ipc::compat
