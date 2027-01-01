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
#include <switch.h>

#include "board.hpp"
#include "board_fuse.hpp"

#include <atomic>

#include <kaihen/plugin.h>
#include <skyclk/mmio.h>

#include "../file/file_utils.hpp"


namespace board {

    void SetGpuBracket(u16 speedo, u8 &gpuBracket) {
        switch (speedo) {
            case 1300 ... 1624:
                gpuBracket = 0;
                break;
            case 1625 ... 1689:
                gpuBracket = 1;
                break;
            case 1690 ... 1753:
                gpuBracket = 2;
                break;
            case 1754 ... 1849:
                gpuBracket = 3;
                break;
            default:
                gpuBracket = 0;
                break;
        }
    }

    void SetCpuBracket(u16 speedo, u8 &cpuBracket) {
        switch (speedo) {
            case 1451 ... 1500:
                cpuBracket = 6;
                break;
            case 1501 ... 1550:
                cpuBracket = 5;
                break;
            case 1551 ... 1600:
                cpuBracket = 4;
                break;
            case 1601 ... 1650:
                cpuBracket = 3;
                break;
            case 1651 ... 1700:
                cpuBracket = 2;
                break;
            case 1701 ... 1750:
                cpuBracket = 1;
                break;
            case 1751 ... 1800:
                cpuBracket = 0;
                break;
            default:
                cpuBracket = 6;
                break;
        }
    }

    namespace {
        constexpr char FusePluginFolder[] = "mmio-vi2";

        constexpr u64 CpuSpeedoAddr = 0x03810114ULL;
        constexpr u64 SocSpeedoAddr = 0x03810134ULL;
        constexpr u64 SocIddqAddr = 0x03810140ULL;
        constexpr u64 CpuIddqAddr = 0x03810478ULL;
        constexpr u64 DramIdAddr = 0x038101D8ULL;

        constexpr u64 FuseRetryNs = 500'000'000ull;
        constexpr u32 FuseLogEvery = 60;

        Thread fuseThread;
        bool fuseThreadRunning = false;
        std::atomic<bool> fuseExit{false};
        std::atomic<bool> fuseLoaded{false};

        Result ReadFuseWords(FuseData *out) {
            Service *hen = pluginRuntimeHen();
            if (hen == nullptr) {
                return MAKERESULT(Module_Libnx, LibnxError_NotFound);
            }

            MmioSession mm;
            Result rc = mmioOpen(hen, FusePluginFolder, &mm);
            if (R_FAILED(rc)) {
                return rc;
            }

            u32 cpuSpeedo = 0;
            u32 socSpeedo = 0;
            u32 cpuIddq = 0;
            u32 socIddq = 0;
            u32 dramId = 0;
            if (R_SUCCEEDED(rc)) rc = mmioRead32(&mm, CpuSpeedoAddr, &cpuSpeedo);
            if (R_SUCCEEDED(rc)) rc = mmioRead32(&mm, SocSpeedoAddr, &socSpeedo);
            if (R_SUCCEEDED(rc)) rc = mmioRead32(&mm, CpuIddqAddr, &cpuIddq);
            if (R_SUCCEEDED(rc)) rc = mmioRead32(&mm, SocIddqAddr, &socIddq);
            if (R_SUCCEEDED(rc)) rc = mmioRead32(&mm, DramIdAddr, &dramId);
            mmioClose(&mm);
            if (R_FAILED(rc)) {
                return rc;
            }

            out->cpuSpeedo = (u16)(cpuSpeedo & 0xFFFF);
            out->socSpeedo = (u16)(socSpeedo & 0xFFFF);
            out->cpuIDDQ = (u16)(cpuIddq & 0xFFFF);
            out->socIDDQ = (u16)(socIddq & 0xFFFF);
            out->dramId = dramId;
            return 0;
        }

        void FuseThreadFunc(void *) {
            u32 attempts = 0;
            while (!fuseExit.load(std::memory_order_relaxed)) {
                FuseData read = {};
                const Result rc = ReadFuseWords(&read);
                attempts++;

                if (R_SUCCEEDED(rc)) {
                    fuseData.cpuSpeedo = read.cpuSpeedo;
                    fuseData.socSpeedo = read.socSpeedo;
                    fuseData.cpuIDDQ = read.cpuIDDQ;
                    fuseData.socIDDQ = read.socIDDQ;
                    fuseData.dramId = read.dramId;
                    fuseLoaded.store(true, std::memory_order_release);
                    return;
                }

                if (attempts == 1 || attempts % FuseLogEvery == 0) {
                    file::utils::LogLine("[fuse] %s read failed (attempt %u): rc=%x", FusePluginFolder, attempts, rc);
                }
                svcSleepThread(FuseRetryNs);
            }
        }
    }  // namespace

    void StartFuseRead() {
        fuseExit.store(false, std::memory_order_relaxed);
        fuseLoaded.store(false, std::memory_order_relaxed);

        Result rc = threadCreate(&fuseThread, FuseThreadFunc, nullptr, nullptr, 0x1000, 0x3F, -2);
        if (R_SUCCEEDED(rc)) {
            rc = threadStart(&fuseThread);
        }
        if (R_FAILED(rc)) {
            threadClose(&fuseThread);
            file::utils::LogLine("[fuse] thread unavailable: rc=%x", rc);
            return;
        }
        fuseThreadRunning = true;
    }

    void ExitFuseRead() {
        if (!fuseThreadRunning) {
            return;
        }
        fuseExit.store(true, std::memory_order_relaxed);
        threadWaitForExit(&fuseThread);
        threadClose(&fuseThread);
        fuseThreadRunning = false;
    }

    bool FuseLoaded() {
        return fuseLoaded.load(std::memory_order_acquire);
    }

}  // namespace board
