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

#include <cstdlib>
#include <cstring>
#include <switch.h>
#include <kaihen/plugin.h>

#include "board/board.hpp"
#include "file/config.hpp"
#include "file/errors.hpp"
#include "file/file_utils.hpp"
#include "hos/process_management.hpp"
#include "ipc/kaihen_service.hpp"
#include "mgr/clock_manager.hpp"

namespace {
    bool gUtilsUp = false;
}  // namespace

extern "C" {
u32 __nx_applet_type = AppletType_None;
// kaihen wont launch unless this is an exact mutliple
size_t __nx_heap_size = 0x200000;
u32 __nx_fs_num_sessions = 3;

// Ty to MasaGratoR for this!
// This is done to save some space as they have no practical use in our case
void *__real___cxa_throw(void *thrown_exception, void *pvar, void (*dest)(void *));
void *__real__Unwind_Resume();
void *__real___gxx_personality_v0();

void __wrap___cxa_throw(void *thrown_exception, void *pvar, void (*dest)(void *)) {
    abort();
}

void __wrap__Unwind_Resume() {
    return;
}

void __wrap___gxx_personality_v0() {
    return;
}

void __appInit(void) {}
void __appExit(void) {}
}

static Result Setup() {
    Result rc = file::utils::Initialize();
    if (R_FAILED(rc)) {
        return rc;
    }
    gUtilsUp = true;

    SetSysFirmwareVersion fw;
    if (R_SUCCEEDED(setsysInitialize())) {
        if (R_SUCCEEDED(setsysGetFirmwareVersion(&fw))) {
            hosversionSet(MAKEHOSVERSION(fw.major, fw.minor, fw.micro));
        }
        setsysExit();
    }

    file::config::Initialize();
    file::config::Refresh();
    file::utils::InitializeLogging();

    board::Initialize();
    hos::InitializeProcessManagement();
    mgr::Initialize();
    return 0;
}

static void Teardown() {
    if (gUtilsUp) {
        file::utils::Exit();
        gUtilsUp = false;
    }
}

int main(int argc, char **argv) {
    Handle ready = INVALID_HANDLE;
    Handle control = INVALID_HANDLE;
    Result rc = pluginRuntimeInitializeWithService(&ready, &control);
    if (R_FAILED(rc)) {
        return rc;
    }

    rc = ipc::kaihen::Start(control);
    if (R_FAILED(rc)) {
        pluginRuntimeExit();
        return rc;
    }

    Handle exitEvent = INVALID_HANDLE;
    rc = ipc::kaihen::AcceptExit(&exitEvent);
    if (R_FAILED(rc)) {
        ipc::kaihen::Stop();
        pluginRuntimeExit();
        return rc;
    }

    rc = Setup();
    if (R_FAILED(rc)) {
        Teardown();
        ipc::kaihen::Stop();
        pluginRuntimeExit();
        return rc;
    }

    mgr::SetRunning(true);
    file::config::SetEnabled(true);
    ipc::kaihen::SetReady(true);

    svcSignalEvent(ready);
    
    while (mgr::Running()) {
        if (R_SUCCEEDED(svcWaitSynchronizationSingle(exitEvent, 0))) {
            file::utils::LogLine("HEN requested exit");
            break;
        }
        mgr::Tick();
        mgr::WaitForNextTick();
    }

    ipc::kaihen::SetReady(false);
    ipc::kaihen::Stop();
    mgr::SetRunning(false);
    mgr::Exit();
    hos::ExitProcessManagement();
    board::Exit();
    file::config::Exit();
    file::utils::LogLine("Exiting sky-clk");
    svcSleepThread(1000000ULL);

    Teardown();
    pluginRuntimeExit();
    return 0;
}
