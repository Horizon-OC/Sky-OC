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

#include <battery.h>
#include <skyclk.h>
#include <max17050.h>
#include <notification.h>
#include <switch.h>
#include <temps.hpp>

#include "../file/file_utils.hpp"
#include "../hos/apm_ext.hpp"
#include "../hos/rgltr.h"
#include "board.hpp"
#include "board_fuse.hpp"
#include "board_load.hpp"
#include "board_misc.hpp"
#include "board_volt.hpp"
#include <lockable_mutex.h>
#include "../mgr/clock_manager.hpp"
#include "../file/config.hpp"

namespace board {

    SkyClkConsoleType gConsoleType = SkyClkConsoleType_Icosa;
    FuseData fuseData;
    u8 speedoBracket;
    u8 cpuSpeedoBracket;


    /* TODO: Check for config */
    void Initialize() {
        Result rc = clkrstInitialize();
        ASSERT_RESULT_OK(rc, "clkrstInitialize");

        rc = apmExtInitialize();
        ASSERT_RESULT_OK(rc, "apmExtInitialize");

        rc = psmInitialize();
        ASSERT_RESULT_OK(rc, "psmInitialize");

        if (HOSSVC_HAS_TC) {
            rc = tcInitialize();
            ASSERT_RESULT_OK(rc, "tcInitialize");
        }

        rc = max17050Initialize();
        ASSERT_RESULT_OK(rc, "max17050Initialize");

        rc = hos::temps::Initialize();
        ASSERT_RESULT_OK(rc, "temps::Initialize");

        rc = rgltrInitialize();
        ASSERT_RESULT_OK(rc, "rgltrInitialize");
        OpenVoltageSessions();

        StartFuseRead();
        StartLoad();    

        batteryInfoInitialize();

        InitializeFan();
    }

    void Exit() {
        CloseVoltageSessions();
        rgltrExit();
        clkrstExit();

        max17050Exit();
        apmExtExit();
        psmExit();
        if (HOSSVC_HAS_TC) {
            tcExit();
        }

        hos::temps::Exit();

        ExitFuseRead();
        ExitLoad();

        ExitFan();

        batteryInfoExit();
    }

    SkyClkConsoleType GetConsoleType() {
        return gConsoleType;
    }

    FuseData *GetFuseData() {
        return &fuseData;
    }

    u8 GetGpuSpeedoBracket() {
        return speedoBracket;
    }

    u8 GetCpuSpeedoBracket() {
        return cpuSpeedoBracket;
    }

}  // namespace board
