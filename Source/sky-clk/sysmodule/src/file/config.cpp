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

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <minIni.h>
#include <sstream>
#include <string>
#include <unistd.h>

#include "../board/board.hpp"
#include "../hos/apm_ext.hpp"
#include "config.hpp"
#include "errors.hpp"
#include "file_utils.hpp"
#include <initializer_list>
#include <lockable_mutex.h>
#include <sys/stat.h>
#include <sys/types.h>

namespace file::config {

    uint64_t configValues[SkyClkConfigValue_EnumMax];

    namespace {

        bool gLoaded = false;
        std::string gSettingsPath;
        std::string gProfilesDir;
        std::string gLegacyPath;
        time_t gSettingsMtime = 0;
        bool gSettingsSeen = false;
        std::atomic_bool gEnabled{ false };
        std::uint32_t gOverrideFreqs[SkyClkModule_EnumMax];
        std::map<std::tuple<std::uint64_t, SkyClkProfile, SkyClkModule>, std::uint32_t> gProfileMHzMap;
        std::map<std::uint64_t, std::uint8_t> gProfileCountMap;
        std::map<std::uint64_t, time_t> gProfileMtimes;

        bool gGlobalLoaded = false;
        std::uint64_t gCurrentGameTid = 0;
        bool gProfilesDirty = false;
        bool gMigrationHappened = false;
        LockableMutex gConfigMutex;
        LockableMutex gOverrideMutex;

        time_t CheckFileMtime(const char *path) {
            time_t mtime = 0;
            struct stat st;
            if (stat(path, &st) == 0) {
                mtime = st.st_mtime;
            }
            return mtime;
        }

        std::uint32_t FindClockMHz(std::uint64_t tid, SkyClkModule module, SkyClkProfile profile) {
            auto it = gProfileMHzMap.find(std::make_tuple(tid, profile, module));
            if (it != gProfileMHzMap.end()) {
                return it->second;
            }
            return 0;
        }

        std::uint32_t FindClockHzFromProfiles(std::uint64_t tid, SkyClkModule module, std::initializer_list<SkyClkProfile> profiles,
                                              u32 mhzMultiplier = 1000000) {
            std::uint32_t mhz = 0;

            if (gLoaded) {
                for (auto profile : profiles) {
                    mhz = FindClockMHz(tid, module, profile);
                    if (mhz) {
                        break;
                    }
                }
            }

            return std::max((std::uint32_t)0, mhz * mhzMultiplier);
        }

        int BrowseSettingsIni(const char *section, const char *key, const char *value, void *userdata) {
            (void)userdata;
            if (strcmp(section, CONFIG_VAL_SECTION) != 0) {
                return 1;
            }

            for (unsigned int kval = 0; kval < SkyClkConfigValue_EnumMax; kval++) {
                if (!strcmp(key, skyclkFormatConfigValue((SkyClkConfigValue)kval, false))) {
                    std::uint64_t input = strtoul(value, NULL, 0);
                    if (!skyclkValidConfigValue((SkyClkConfigValue)kval, input)) {
                        input = skyclkDefaultConfigValue((SkyClkConfigValue)kval);
                        file::utils::LogLine("[cfg] Invalid value for key '%s': using default %llu", key, input);
                    }
                    configValues[kval] = input;
                    return 1;
                }
            }

            file::utils::LogLine("[cfg] Skipping key '%s' in settings: Unrecognized config value", key);
            return 1;
        }

        int BrowseProfileIni(const char *section, const char *key, const char *value, void *userdata) {
            std::uint64_t tid = (std::uint64_t)(uintptr_t)userdata;

            SkyClkProfile parsedProfile = SkyClkProfile_EnumMax;
            SkyClkModule parsedModule = SkyClkModule_EnumMax;

            for (unsigned int profile = 0; profile < SkyClkProfile_EnumMax; profile++) {
                const char *profileCode = board::GetProfileName((SkyClkProfile)profile, false);
                size_t profileCodeLen = strlen(profileCode);

                if (!strncmp(key, profileCode, profileCodeLen) && key[profileCodeLen] == '_') {
                    const char *subkey = key + profileCodeLen + 1;

                    for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
                        const char *moduleCode = board::GetModuleName((SkyClkModule)module, false);
                        size_t moduleCodeLen = strlen(moduleCode);
                        if (!strncmp(subkey, moduleCode, moduleCodeLen) && subkey[moduleCodeLen] == '\0') {
                            parsedProfile = (SkyClkProfile)profile;
                            parsedModule = (SkyClkModule)module;
                        }
                    }
                }
            }

            if (parsedModule == SkyClkModule_EnumMax || parsedProfile == SkyClkProfile_EnumMax) {
                return 1;
            }

            std::uint32_t mhz = strtoul(value, NULL, 10);
            if (!mhz) {
                return 1;
            }

            gProfileMHzMap[std::make_tuple(tid, parsedProfile, parsedModule)] = mhz;
            auto it = gProfileCountMap.find(tid);
            if (it == gProfileCountMap.end()) {
                gProfileCountMap[tid] = 1;
            } else {
                it->second++;
            }

            return 1;
        }

        void Close() {
            gLoaded = false;
            gProfileMHzMap.clear();
            gProfileCountMap.clear();
            gProfileMtimes.clear();
            gGlobalLoaded = false;
            gCurrentGameTid = 0;
            gProfilesDirty = false;
            for (unsigned int i = 0; i < SkyClkConfigValue_EnumMax; i++) {
                configValues[i] = skyclkDefaultConfigValue((SkyClkConfigValue)i);
            }
        }

        void PersistSettingsLocked() {
            for (unsigned int i = 0; i < SkyClkConfigValue_EnumMax; i++) {
                std::string value = std::to_string(configValues[i]);
                ini_puts(CONFIG_VAL_SECTION, skyclkFormatConfigValue((SkyClkConfigValue)i, false), value.c_str(), gSettingsPath.c_str());
            }
            gSettingsMtime = CheckFileMtime(gSettingsPath.c_str());
        }

        void LoadSettings() {
            file::utils::LogLine("[cfg] Reading %s", gSettingsPath.c_str());
            gSettingsMtime = CheckFileMtime(gSettingsPath.c_str());
            if (!gSettingsMtime) {
                file::utils::LogLine("[cfg] Settings file not found, using defaults");
                return;
            }
            gSettingsSeen = true;
            if (!ini_browse(&BrowseSettingsIni, nullptr, gSettingsPath.c_str())) {
                file::utils::LogLine("[cfg] Error loading settings file");
            }
        }

        // "<profiles-dir>/<16-hex-tid>.ini" + NUL
        constexpr size_t PROFILE_PATH_MAX = 64;

        void ProfilePathForTid(std::uint64_t tid, char *outPath, size_t outSize) {
            snprintf(outPath, outSize, "%s/%016lX.ini", gProfilesDir.c_str(), tid);
        }

        bool IsProfileLoaded(std::uint64_t tid) {
            if (tid == SKYCLK_GLOBAL_PROFILE_TID) {
                return gGlobalLoaded;
            }
            return tid != 0 && tid == gCurrentGameTid;
        }

        void EvictCurrentGame() {
            if (gCurrentGameTid == 0) {
                return;
            }
            const std::uint64_t tid = gCurrentGameTid;
            for (unsigned int profile = 0; profile < SkyClkProfile_EnumMax; profile++) {
                for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
                    gProfileMHzMap.erase(std::make_tuple(tid, (SkyClkProfile)profile, (SkyClkModule)module));
                }
            }
            gProfileCountMap.erase(tid);
            gProfileMtimes.erase(tid);
            gCurrentGameTid = 0;
        }

        void DropGlobalProfile() {
            for (unsigned int profile = 0; profile < SkyClkProfile_EnumMax; profile++) {
                for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
                    gProfileMHzMap.erase(std::make_tuple(SKYCLK_GLOBAL_PROFILE_TID, (SkyClkProfile)profile, (SkyClkModule)module));
                }
            }
            gProfileCountMap.erase(SKYCLK_GLOBAL_PROFILE_TID);
            gProfileMtimes.erase(SKYCLK_GLOBAL_PROFILE_TID);
            gGlobalLoaded = false;
        }

        void LoadProfileTid(std::uint64_t tid) {
            if (tid == 0) {
                return;
            }

            const bool isGlobal = (tid == SKYCLK_GLOBAL_PROFILE_TID);
            if (IsProfileLoaded(tid)) {
                return;
            }

            if (!isGlobal) {
                EvictCurrentGame();
            }

            char path[PROFILE_PATH_MAX];
            ProfilePathForTid(tid, path, sizeof(path));

            struct stat st;
            if (stat(path, &st) == 0) {
                file::utils::LogLine("[cfg] Loading profile %s", path);
                ini_browse(&BrowseProfileIni, (void *)(uintptr_t)tid, path);
                gProfileMtimes[tid] = st.st_mtime;
            } else {
                gProfileMtimes.erase(tid);
            }
            if (isGlobal) {
                gGlobalLoaded = true;
            } else {
                gCurrentGameTid = tid;
            }
        }

        void Load() {
            gLoaded = false;
            std::uint64_t previous[SkyClkConfigValue_EnumMax];
            memcpy(previous, configValues, sizeof(previous));

            for (unsigned int i = 0; i < SkyClkConfigValue_EnumMax; i++) {
                configValues[i] = skyclkDefaultConfigValue((SkyClkConfigValue)i);
            }
            LoadSettings();

            if (!gSettingsMtime && gSettingsSeen) {
                file::utils::LogLine("[cfg] Settings file vanished, restoring values from memory");
                memcpy(configValues, previous, sizeof(previous));
                PersistSettingsLocked();
            }
            gLoaded = true;
        }

        struct MigrationData {
            std::vector<std::pair<std::string, std::string>> settingsKeys;
            std::vector<std::pair<std::uint64_t, std::pair<std::string, std::string>>> profileEntries;
        };

        int MigrationBrowseFunc(const char *section, const char *key, const char *value, void *userdata) {
            MigrationData *data = static_cast<MigrationData *>(userdata);

            if (!strcmp(section, CONFIG_VAL_SECTION)) {
                for (unsigned int kval = 0; kval < SkyClkConfigValue_EnumMax; kval++) {
                    if (!strcmp(key, skyclkFormatConfigValue((SkyClkConfigValue)kval, false))) {
                        data->settingsKeys.push_back({key, value});
                        return 1;
                    }
                }
                file::utils::LogLine("[cfg]   Skipping unrecognized key '%s'", key);
            } else {
                std::uint64_t tid = strtoul(section, NULL, 16);
                if (tid && strlen(section) == 16) {
                    data->profileEntries.push_back({tid, {key, value}});
                }
            }
            return 1;
        }

        void MigrateLegacyConfig() {
            struct stat st;
            if (stat(gLegacyPath.c_str(), &st) != 0) {
                return;
            }

            file::utils::LogLine("[cfg] Migrating legacy config.ini");
            file::utils::LogLine("[cfg] Legacy path: %s", gLegacyPath.c_str());
            file::utils::LogLine("[cfg] Settings path: %s", gSettingsPath.c_str());
            file::utils::LogLine("[cfg] Profiles dir: %s", gProfilesDir.c_str());

            MigrationData data;
            file::utils::LogLine("[cfg] Parsing legacy config.ini...");
            ini_browse(&MigrationBrowseFunc, &data, gLegacyPath.c_str());
            file::utils::LogLine("[cfg] Found %zu settings keys, %zu profile entries",
                               data.settingsKeys.size(), data.profileEntries.size());

            if (!data.settingsKeys.empty()) {
                file::utils::LogLine("[cfg] Writing %zu settings to %s", data.settingsKeys.size(), gSettingsPath.c_str());

                std::vector<std::string> sKeys;
                std::vector<std::string> sVals;
                sKeys.reserve(data.settingsKeys.size());
                sVals.reserve(data.settingsKeys.size());
                for (const auto &entry : data.settingsKeys) {
                    file::utils::LogLine("[cfg]   %s = %s", entry.first.c_str(), entry.second.c_str());
                    sKeys.push_back(entry.first);
                    sVals.push_back(entry.second);
                }

                std::vector<const char *> keyPtrs;
                std::vector<const char *> valPtrs;
                keyPtrs.reserve(sKeys.size() + 1);
                valPtrs.reserve(sVals.size() + 1);
                for (size_t i = 0; i < sKeys.size(); i++) {
                    keyPtrs.push_back(sKeys[i].c_str());
                    valPtrs.push_back(sVals[i].c_str());
                }
                keyPtrs.push_back(NULL);
                valPtrs.push_back(NULL);

                if (!ini_putsection(CONFIG_VAL_SECTION, keyPtrs.data(), valPtrs.data(), gSettingsPath.c_str())) {
                    file::utils::LogLine("[cfg] FAILED to write settings section");
                } else {
                    file::utils::LogLine("[cfg] Settings migration done");
                }
            } else {
                file::utils::LogLine("[cfg] No settings keys to migrate");
            }

            file::utils::LogLine("[cfg] Creating profiles directory: %s", FILE_PROFILES_DIR);
            mkdir(FILE_PROFILES_DIR, 0777);

            std::map<std::uint64_t, std::vector<std::pair<std::string, std::string>>> profileBuckets;
            for (const auto &entry : data.profileEntries) {
                profileBuckets[entry.first].push_back(entry.second);
            }

            file::utils::LogLine("[cfg] Writing %zu profiles (%zu TIDs)", data.profileEntries.size(), profileBuckets.size());
            for (const auto &bucket : profileBuckets) {
                char filename[32];
                snprintf(filename, sizeof(filename), "%016lX.ini", bucket.first);
                std::string profilePath = gProfilesDir + "/" + filename;

                file::utils::LogLine("[cfg]   TID=%016lX %zu keys -> %s", bucket.first, bucket.second.size(), profilePath.c_str());

                std::vector<std::string> pKeys;
                std::vector<std::string> pVals;
                pKeys.reserve(bucket.second.size());
                pVals.reserve(bucket.second.size());
                for (const auto &kv : bucket.second) {
                    file::utils::LogLine("[cfg]     %s = %s", kv.first.c_str(), kv.second.c_str());
                    pKeys.push_back(kv.first);
                    pVals.push_back(kv.second);
                }

                std::vector<const char *> keyPtrs;
                std::vector<const char *> valPtrs;
                keyPtrs.reserve(pKeys.size() + 1);
                valPtrs.reserve(pVals.size() + 1);
                for (size_t i = 0; i < pKeys.size(); i++) {
                    keyPtrs.push_back(pKeys[i].c_str());
                    valPtrs.push_back(pVals[i].c_str());
                }
                keyPtrs.push_back(NULL);
                valPtrs.push_back(NULL);

                if (!ini_putsection(CONFIG_VAL_SECTION, keyPtrs.data(), valPtrs.data(), profilePath.c_str())) {
                    file::utils::LogLine("[cfg]   FAILED to write profile for TID %016lX", bucket.first);
                }
            }
            file::utils::LogLine("[cfg] Profiles migration done");

            file::utils::LogLine("[cfg] Renaming legacy config to config.ini.migrated");
            if (rename(gLegacyPath.c_str(), (gLegacyPath + ".migrated").c_str()) != 0) {
                file::utils::LogLine("[cfg] WARNING: Failed to rename legacy config file");
            }
            gMigrationHappened = true;
            file::utils::LogLine("[cfg] Migration complete");
        }

    }  // namespace

    bool IsProfileDirty() {
        return gProfilesDirty;
    }

    void SetProfileDirty(bool dirty) {
        gProfilesDirty = dirty;
    }

    void Initialize() {
        gSettingsPath = FILE_SETTINGS_PATH;
        gProfilesDir = FILE_PROFILES_DIR;
        gLegacyPath = FILE_LEGACY_CONFIG_PATH;
        gLoaded = false;
        gMigrationHappened = false;
        gProfileMHzMap.clear();
        gProfileCountMap.clear();
        gProfileMtimes.clear();
        gGlobalLoaded = false;
        gCurrentGameTid = 0;
        gProfilesDirty = false;
        gSettingsMtime = 0;
        gEnabled = false;
        for (unsigned int i = 0; i < SkyClkModule_EnumMax; i++) {
            gOverrideFreqs[i] = 0;
        }
        for (unsigned int i = 0; i < SkyClkConfigValue_EnumMax; i++) {
            configValues[i] = skyclkDefaultConfigValue((SkyClkConfigValue)i);
        }

        mkdir(FILE_CONFIG_DIR, 0777);
        mkdir(FILE_PROFILES_DIR, 0777);

        MigrateLegacyConfig();

        gLoaded = true;
        LoadProfileTid(SKYCLK_GLOBAL_PROFILE_TID);
    }

    void Exit() {
        std::scoped_lock lock{ gConfigMutex };
        Close();
    }

    bool Refresh() {
        std::scoped_lock lock{ gConfigMutex };
        time_t settingsMtime = CheckFileMtime(gSettingsPath.c_str());
        if (!gLoaded || gSettingsMtime != settingsMtime) {
            Load();
            return true;
        }
        if (IsProfileDirty()) {
            SetProfileDirty(false);
            return true;
        }

        bool profilesChanged = false;
        char profilePath[PROFILE_PATH_MAX];
        if (gGlobalLoaded) {
            ProfilePathForTid(SKYCLK_GLOBAL_PROFILE_TID, profilePath, sizeof(profilePath));
            auto it = gProfileMtimes.find(SKYCLK_GLOBAL_PROFILE_TID);
            time_t known = (it != gProfileMtimes.end()) ? it->second : 0;
            if (CheckFileMtime(profilePath) != known) {
                file::utils::LogLine("[cfg] Global profile changed on disk, dropping cache");
                DropGlobalProfile();
                profilesChanged = true;
            }
        }
        if (gCurrentGameTid != 0) {
            ProfilePathForTid(gCurrentGameTid, profilePath, sizeof(profilePath));
            auto it = gProfileMtimes.find(gCurrentGameTid);
            time_t known = (it != gProfileMtimes.end()) ? it->second : 0;
            if (CheckFileMtime(profilePath) != known) {
                file::utils::LogLine("[cfg] Profile %016lX changed on disk, dropping cache", gCurrentGameTid);
                EvictCurrentGame();
                profilesChanged = true;
            }
        }
        return profilesChanged;
    }

    bool HasProfilesLoaded() {
        std::scoped_lock lock{ gConfigMutex };
        return gLoaded;
    }

    std::uint32_t GetAutoClockHz(std::uint64_t tid, SkyClkModule module, SkyClkProfile profile, bool returnRaw) {
        std::scoped_lock lock{ gConfigMutex };
        if (gLoaded && !IsProfileLoaded(tid)) {
            LoadProfileTid(tid);
        }
        switch (profile) {
            case SkyClkProfile_Handheld:
                return FindClockHzFromProfiles(tid, module, { SkyClkProfile_Handheld }, returnRaw ? 1 : 1000000);
            case SkyClkProfile_HandheldCharging:
            case SkyClkProfile_HandheldChargingUSB:
                return FindClockHzFromProfiles(tid, module,
                                               { SkyClkProfile_HandheldChargingUSB, SkyClkProfile_HandheldCharging, SkyClkProfile_Handheld },
                                               returnRaw ? 1 : 1000000);
            case SkyClkProfile_HandheldChargingOfficial:
                return FindClockHzFromProfiles(tid, module,
                                               { SkyClkProfile_HandheldChargingOfficial, SkyClkProfile_HandheldCharging, SkyClkProfile_Handheld },
                                               returnRaw ? 1 : 1000000);
            case SkyClkProfile_Docked:
                return FindClockHzFromProfiles(tid, module, { SkyClkProfile_Docked }, returnRaw ? 1 : 1000000);
            default:
                ERROR_THROW("Unhandled SkyClkProfile: %u", profile);
        }
        return 0;
    }

    void GetProfiles(std::uint64_t tid, SkyClkTitleProfileList *out_profiles) {
        std::scoped_lock lock{ gConfigMutex };
        LoadProfileTid(tid);
        for (unsigned int profile = 0; profile < SkyClkProfile_EnumMax; profile++) {
            for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
                out_profiles->mhzMap[profile][module] = FindClockMHz(tid, (SkyClkModule)module, (SkyClkProfile)profile);
            }
        }
    }

    bool SetProfiles(std::uint64_t tid, SkyClkTitleProfileList *profiles, bool immediate) {
        std::scoped_lock lock{ gConfigMutex };

        mkdir(FILE_PROFILES_DIR, 0777);

        char profilePath[PROFILE_PATH_MAX];
        ProfilePathForTid(tid, profilePath, sizeof(profilePath));

        uint8_t numProfiles = 0;

        std::vector<std::string> keys;
        std::vector<std::string> values;
        keys.reserve(+SkyClkProfile_EnumMax * +SkyClkModule_EnumMax);
        values.reserve(+SkyClkProfile_EnumMax * +SkyClkModule_EnumMax);

        std::uint32_t *mhz = &profiles->mhz[0];

        for (unsigned int profile = 0; profile < SkyClkProfile_EnumMax; profile++) {
            for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
                if (*mhz) {
                    numProfiles++;

                    std::string key =
                        std::string(board::GetProfileName((SkyClkProfile)profile, false)) + "_" + board::GetModuleName((SkyClkModule)module, false);
                    std::string value = std::to_string(*mhz);

                    keys.push_back(key);
                    values.push_back(value);
                }
                mhz++;
            }
        }

        std::vector<const char *> keyPointers;
        std::vector<const char *> valuePointers;
        keyPointers.reserve(keys.size() + 1);
        valuePointers.reserve(values.size() + 1);

        for (size_t i = 0; i < keys.size(); i++) {
            keyPointers.push_back(keys[i].c_str());
            valuePointers.push_back(values[i].c_str());
        }
        keyPointers.push_back(NULL);
        valuePointers.push_back(NULL);

        if (keys.empty()) {
            struct stat st;
            if (stat(profilePath, &st) == 0 && remove(profilePath) != 0) {
                file::utils::LogLine("[cfg] Failed to remove empty profile %s", profilePath);
                return false;
            }
        } else if (!ini_putsection(CONFIG_VAL_SECTION, keyPointers.data(), valuePointers.data(), profilePath)) {
            return false;
        }

        gProfileMtimes[tid] = CheckFileMtime(profilePath);

        if (immediate) {
            mhz = &profiles->mhz[0];
            gProfileCountMap[tid] = numProfiles;
            for (unsigned int profile = 0; profile < SkyClkProfile_EnumMax; profile++) {
                for (unsigned int module = 0; module < SkyClkModule_EnumMax; module++) {
                    if (*mhz) {
                        gProfileMHzMap[std::make_tuple(tid, (SkyClkProfile)profile, (SkyClkModule)module)] = *mhz;
                    } else {
                        gProfileMHzMap.erase(std::make_tuple(tid, (SkyClkProfile)profile, (SkyClkModule)module));
                    }
                    mhz++;
                }
            }
            if (tid == SKYCLK_GLOBAL_PROFILE_TID) {
                gGlobalLoaded = true;
            } else {
                if (tid != gCurrentGameTid) {
                    EvictCurrentGame();
                }
                gCurrentGameTid = tid;
            }

            SetProfileDirty(true);
        }

        return true;
    }

    std::uint8_t GetProfileCount(std::uint64_t tid) {
        std::scoped_lock lock{ gConfigMutex };
        if (tid != 0 && gLoaded && !IsProfileLoaded(tid)) {
            LoadProfileTid(tid);
        }
        auto it = gProfileCountMap.find(tid);
        if (it == gProfileCountMap.end()) {
            return 0;
        }
        return it->second;
    }

    void SetEnabled(bool enabled) {
        gEnabled = enabled;
    }

    bool Enabled() {
        return gEnabled;
    }

    bool MigrationHappened() {
        return gMigrationHappened;
    }

    void SetOverrideHz(SkyClkModule module, std::uint32_t hz) {
        ASSERT_ENUM_VALID(SkyClkModule, module);
        std::scoped_lock lock{ gOverrideMutex };
        gOverrideFreqs[module] = hz;
    }

    std::uint32_t GetOverrideHz(SkyClkModule module) {
        ASSERT_ENUM_VALID(SkyClkModule, module);
        std::scoped_lock lock{ gOverrideMutex };
        return gOverrideFreqs[module];
    }

    std::uint64_t GetConfigValue(SkyClkConfigValue kval) {
        ASSERT_ENUM_VALID(SkyClkConfigValue, kval);
        std::scoped_lock lock{ gConfigMutex };
        return configValues[kval];
    }

    const char *GetConfigValueName(SkyClkConfigValue kval, bool pretty) {
        ASSERT_ENUM_VALID(SkyClkConfigValue, kval);
        return skyclkFormatConfigValue(kval, pretty);
    }

    bool ResetConfigValue(SkyClkConfigValue kval) {
        if (!SKYCLK_ENUM_VALID(SkyClkConfigValue, kval)) {
            file::utils::LogLine("[cfg] Invalid SkyClkConfigValue: %u", kval);
            return false;
        }

        std::scoped_lock lock{ gConfigMutex };

        std::uint64_t defaultValue = skyclkDefaultConfigValue(kval);

        /* ini_puts replaces only this key; ini_putsection would rewrite the whole [Config] section and drop the others. */
        if (!ini_puts(CONFIG_VAL_SECTION, skyclkFormatConfigValue(kval, false), std::to_string(defaultValue).c_str(), gSettingsPath.c_str())) {
            file::utils::LogLine("[cfg] Failed to reset config value %u in INI", kval);
            return false;
        }

        configValues[kval] = defaultValue;
        file::utils::LogLine("[cfg] Reset config value %u to default: %llu", kval, defaultValue);
        SetProfileDirty(true);

        return true;
    }

    bool SetConfigValue(SkyClkConfigValue kval, std::uint64_t value, bool immediate) {
        if (!SKYCLK_ENUM_VALID(SkyClkConfigValue, kval)) {
            return false;
        }
        if (!skyclkValidConfigValue(kval, value)) {
            return false;
        }

        std::scoped_lock lock{ gConfigMutex };

        if (!ini_puts(CONFIG_VAL_SECTION, skyclkFormatConfigValue(kval, false), std::to_string(value).c_str(), gSettingsPath.c_str())) {
            return false;
        }

        const char *key = skyclkFormatConfigValue(kval, false);
        bool verified = false;
        for (int attempt = 0; attempt < 2 && !verified; attempt++) {
            char check[32] = {};
            ini_gets(CONFIG_VAL_SECTION, key, "", check, sizeof(check), gSettingsPath.c_str());
            verified = (std::strtoull(check, NULL, 0) == value);
            if (!verified) {
                ini_puts(CONFIG_VAL_SECTION, key, std::to_string(value).c_str(), gSettingsPath.c_str());
            }
        }
    
        if (!verified) {
            return false;
        }
        gSettingsSeen = true;

        if (immediate) {
            configValues[kval] = value;
            SetProfileDirty(true);
        }

        return true;
    }

    void DeleteKey(const char *section, const char *key) {
        std::scoped_lock lock{ gConfigMutex };
        ini_puts(section, key, NULL, gSettingsPath.c_str());
    }
}  // namespace file::config
