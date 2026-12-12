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

#include "temps.hpp"
#include "../file/errors.hpp"

namespace hos::temps {

    namespace {
        enum TsDeviceCodeSoctherm : u32 {
            TsDeviceCode_Cpu  = 0x41000401u,
            TsDeviceCode_Gpu  = 0x41000402u,
            TsDeviceCode_Pllx = 0x41000417u, /* Soc0 BJT0 */
            TsDeviceCode_Ao   = 0x4100041fu, /* Soc1 BJT0 */
        };

        TsSession socSession;
        TsSession pcbSession;

        struct SocthermSensor {
            u32 code;
            TsSession session;
            bool open;
        };

        SocthermSensor socthermSensors[] = {
            { TsDeviceCode_Cpu, {}, false },
            { TsDeviceCode_Gpu, {}, false },
            { TsDeviceCode_Pllx, {}, false },
            { TsDeviceCode_Ao, {}, false },
        };
        enum { Cpu, Gpu, Pllx, Ao };

        s32 ReadSoctherm(SocthermSensor &sensor) {
            float temp = 0;
            if (!sensor.open || R_FAILED(tsSessionGetTemperature(&sensor.session, &temp)))
                return 0;
            return (s32)(temp * 1000);
        }
    }  // namespace

    Result Initialize() {
        Result rc = tsInitialize();
        ASSERT_RESULT_OK(rc, "tsInitialize");
        rc = tsOpenSession(&socSession, 0x41000002u);
        ASSERT_RESULT_OK(rc, "tsOpenSession");
        rc = tsOpenSession(&pcbSession, 0x41000001u);
        ASSERT_RESULT_OK(rc, "tsOpenSession");

        for (auto &sensor : socthermSensors)
            sensor.open = R_SUCCEEDED(tsOpenSession(&sensor.session, sensor.code));
        return rc;
    }

    void Exit() {
        for (auto &sensor : socthermSensors) {
            if (sensor.open)
                tsSessionClose(&sensor.session);
            sensor.open = false;
        }
        tsSessionClose(&socSession);
        tsSessionClose(&pcbSession);
        tsExit();
    }

    s32 GetPcb() {
        float temp = 0;
        tsSessionGetTemperature(&pcbSession, &temp);
        return (s32)(temp * 1000);
    }

    s32 GetSoc() {
        float temp = 0;
        tsSessionGetTemperature(&socSession, &temp);
        return (s32)(temp * 1000);
    }

    s32 GetCpu() { return ReadSoctherm(socthermSensors[Cpu]); }
    s32 GetGpu() { return ReadSoctherm(socthermSensors[Gpu]); }
    s32 GetPllx() { return ReadSoctherm(socthermSensors[Pllx]); }
    s32 GetAo() { return ReadSoctherm(socthermSensors[Ao]); }

}  // namespace hos::temps
