/*
 * SOC/PCB temperature reader for Nintendo Switch's TI TMP451, read through the
 * ts service instead of I2C.
 *
 * Copyright (c) 2018-2024 CTCaer
 * Copyright (c) 2024 p-sam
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
 */

#include "tmp451.h"

/* The cached values are refreshed at most once a second. */
#define TMP451_WAIT_NS 1000000000UL

static bool g_tsUp = false;
static u64 g_update_ticks = 0;
static s32 g_temp_pcb = 0;
static s32 g_temp_soc = 0;

/* Reads one location in millidegrees Celsius. Switch 2 firmware always has the milliC call. */
static Result _tmp451_get_temp(TsLocation location, s32 *out) {
    s32 milli = 0;
    Result rc = tsGetTemperatureMilliC(location, &milli);
    if (R_SUCCEEDED(rc)) {
        *out = milli;
    }
    return rc;
}

static void _tmp451_update() {
    u64 ticks = armGetSystemTick();
    if (armTicksToNs(ticks - g_update_ticks) <= TMP451_WAIT_NS) {
        return;
    }

    g_update_ticks = ticks;

    if (!g_tsUp) {
        return;
    }

    _tmp451_get_temp(TsLocation_Internal, &g_temp_pcb);
    _tmp451_get_temp(TsLocation_External, &g_temp_soc);
}

Result tmp451Initialize(void) {
    Result rc = tsInitialize();
    g_tsUp = R_SUCCEEDED(rc);
    return rc;
}

void tmp451Exit(void) {
    if (g_tsUp) {
        tsExit();
        g_tsUp = false;
    }
}

s32 tmp451TempPcb(void) {
    _tmp451_update();
    return g_temp_pcb;
}

s32 tmp451TempSoc(void) {
    _tmp451_update();
    return g_temp_soc;
}
