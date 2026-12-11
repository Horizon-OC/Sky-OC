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

#include "tmp451.hpp"
#include "../file/errors.hpp"

TsSession socSession;
TsSession pcbSession;


Result tmp451Initialize(void) {
    Result rc = tsInitialize();
    ASSERT_RESULT_OK(rc, "tsInitialize");
    rc = tsOpenSession(&socSession, 0x41000002u);
    ASSERT_RESULT_OK(rc, "tsOpenSession");
    rc = tsOpenSession(&pcbSession, 0x41000001u);
    ASSERT_RESULT_OK(rc, "tsOpenSession")
    return rc;
}

void tmp451Exit(void) {
    tsSessionClose(&socSession);
    tsSessionClose(&pcbSession);
    tsExit();
}

s32 tmp451TempPcb(void) {
    float temp = 0;
    tsSessionGetTemperature(&pcbSession, &temp);
    return (s32)(temp * 1000);
}

s32 tmp451TempSoc(void) {
    float temp = 0;
    tsSessionGetTemperature(&socSession, &temp);
    return (s32)(temp * 1000);
}
