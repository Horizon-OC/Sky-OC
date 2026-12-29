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


#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <switch/types.h>

typedef enum
{
    SkyClkSocType_Drake = 0,      // T239, found in Switch 2. Maybe someday... THAT DAY IS TODAY!
    SkyClkSocType_EnumMax
} SkyClkSocType;

typedef enum
{
    SkyClkConsoleType_Icosa = 0, // V1
    SkyClkConsoleType_Iowa,      // V2
    SkyClkConsoleType_Hoag,      // Lite
    SkyClkConsoleType_Aula,      // OLED
    SkyClkConsoleType_EnumMax,
} SkyClkConsoleType;

typedef enum {
    SkyClkVoltage_SOC = 0, // VDD_SOC rail. 
    SkyClkVoltage_EMCVDD2, // DRAM VDD2 rail
    SkyClkVoltage_CPU,     // CPU rail
    SkyClkVoltage_GPU,     // GPU rail
    SkyClkVoltage_EMCVDDQ, // DRAM VDDQ rail
    SkyClkVoltage_Display, // Display rail
    SkyClkVoltage_Battery, // Battery voltage
    SkyClkVoltage_EnumMax,
} SkyClkVoltage;

typedef enum
{
    SkyClkProfile_Handheld = 0,
    SkyClkProfile_HandheldCharging, // Not a real profile, just a marker
    SkyClkProfile_HandheldChargingUSB,
    SkyClkProfile_HandheldChargingOfficial,
    SkyClkProfile_Docked, // Not shown on Lites
    SkyClkProfile_EnumMax
} SkyClkProfile;

typedef enum
{
    SkyClkModule_CPU = 0, 
    SkyClkModule_GPU,
    SkyClkModule_MEM,
    SkyClkModule_Governor,
    SkyClkModule_Display,
    SkyClkModule_EnumMax,
} SkyClkModule;

typedef enum
{
    SkyClkThermalSensor_SOC = 0, // SoC temperature in millicelcius
    SkyClkThermalSensor_PCB,     // PCB temperature in millicelcius
    SkyClkThermalSensor_Skin,    // "Skin" temperature in millicelcius
    SkyClkThermalSensor_Battery, // Battery temperature in millicelcius
    SkyClkThermalSensor_PMIC, // Always return 50.0C, as thats the only reasonable value the PMIC sensor can generate
    SkyClkThermalSensor_CPU, // CPU temperature in millicelcius
    SkyClkThermalSensor_GPU, // GPU temperature in millicelcius
    SkyClkThermalSensor_MEM, // MEM temperature in millicelcius. Returns the PLLX sensor value on Mariko
    SkyClkThermalSensor_PLLX, // PLLX temperature in millicelcius
    SkyClkThermalSensor_AO, // AOTAG
    SkyClkThermalSensor_BQ24193, // BQ24193 temperature. Refer to BQ24193Temp for returned values
    SkyClkThermalSensor_DRAM, // DRAM die temperature from LPDDR4(X) MR4. Use in combination with PCB and AO to get accurate reading
    SkyClkThermalSensor_EnumMax
} SkyClkThermalSensor;

typedef enum
{
    SkyClkPowerSensor_Now = 0,
    SkyClkPowerSensor_Avg,
    SkyClkPowerSensor_EnumMax
} SkyClkPowerSensor;

#define SKYCLK_PART_LOAD_UNAVAILABLE 0xFFFFFFFFu

typedef enum
{
    SkyClkPartLoad_EMC = 0,
    SkyClkPartLoad_EMCCpu,
    SkyClkPartLoad_GPU,
    SkyClkPartLoad_CPUMax, // per mille
    SkyClkPartLoad_BAT, // Battery raw charge percentage
    SkyClkPartLoad_FAN,
    SkyClkPartLoad_RamBWAll,
    SkyClkPartLoad_RamBWCpu,
    SkyClkPartLoad_RamBWGpu,
    SkyClkPartLoad_RamBWPeak, // Maximum possible RAM bandwidth
    SkyClkPartLoad_CPUCore0,
    SkyClkPartLoad_CPUCore1,
    SkyClkPartLoad_CPUCore2,
    SkyClkPartLoad_CPUCore3,
    SkyClkPartLoad_CPUCore4,
    SkyClkPartLoad_CPUCore5,
    SkyClkPartLoad_CPUCore6,
    SkyClkPartLoad_CPUCore7,
    SkyClkPartLoad_EnumMax
} SkyClkPartLoad;

typedef enum {
    SkyClkSpeedo_CPU = 0,
    SkyClkSpeedo_GPU,
    SkyClkSpeedo_SOC,
    SkyClkSpeedo_EnumMax,
} SkyClkSpeedo;

typedef enum {
    GpuSchedulingMode_DoNotOverride = 0,
    GpuSchedulingMode_Enabled,
    GpuSchedulingMode_Disabled,
    GpuSchedulingMode_EnumMax,
} GpuSchedulingMode;

typedef enum {
    GpuSchedulingOverrideMethod_Ini = 0,
    GpuSchedulingOverrideMethod_NvService,
    GpuSchedulingOverrideMethod_EnumMax,
} GpuSchedulingOverrideMethod;
typedef enum {
    ComponentGovernor_DoNotOverride = 0,
    ComponentGovernor_Disabled      = 1,
    ComponentGovernor_Enabled       = 2,
    ComponentGovernor_EnumMax,
} ComponentGovernorState;
typedef enum {
    RamDisplayMode_VDD2 = 0,
    RamDisplayMode_VDDQ,
    RamDisplayMode_VDD2VDDQ,
    RamDisplayMode_EnumMax,
} RamDisplayMode;

typedef enum {
    RamDisplayUnit_MHz = 0,
    RamDisplayUnit_MTs,
    RamDisplayUnit_MHzMTs,
    RamDisplayUnit_EnumMax,
} RamDisplayUnit;

// typedef enum {
// 	PANEL_JDI_XXX062M     = 0x10,
// 	PANEL_JDI_LAM062M109A = 0x0910, // SI.
// 	PANEL_JDI_LPM062M326A = 0x2610, // LTPS.
// 	PANEL_INL_P062CCA_AZ1 = 0x0F20,
// 	PANEL_AUO_A062TAN01   = 0x0F30,
// 	PANEL_INL_2J055IA_27A = 0x1020,
// 	PANEL_AUO_A055TAN01   = 0x1030,
// 	PANEL_SHP_LQ055T1SW10 = 0x1040,
// 	PANEL_SAM_AMS699VC01  = 0x2050,
    
// 	PANEL_RR_SUPER5_OLED_V1  = 0x10E0,
// 	PANEL_RR_SUPER5_OLED_HD_V1  = 0x10E1,
// 	PANEL_RR_SUPER7_IPS_V1  = 0x0FE0,
// 	PANEL_RR_SUPER7_IPS_HD_V1  = 0x0FE1
// 	// Found on 6/2" clones. Unknown markings. Clone of AUO A062TAN01.
// 	// Quality seems JDI like. Has bad low backlight scaling. ID: [83] 94 [0F]. Sometimes reports [30] 94 [0F]. Both IDs have correct CRC16.
// 	PANEL_OEM_CLONE_6_2   = 0x0F83,
// 	// Found on 5.5" clones with AUO A055TAN02 (59.05A30.001) fake markings.
// 	PANEL_OEM_CLONE_5_5   = 0x00B3,
// 	// Found on 5.5" clones with AUO A055TAN02 (59.05A30.001) fake markings.
// 	PANEL_OEM_CLONE       = 0x0000
// 	//0x0F40 [40] 94 [0F], 5.5" clone
// } SkyClkDisplayPanel;

#define SKYCLK_ENUM_VALID(n, v) ((v) < n##_EnumMax)

// Packed u32
// Bits 0-7 - CPU
// Bits 8-15 - GPU
// Bits 16-23 - VRR
// Bits 24-32 - unused

inline u32 GovernorStatePack(u8 cpu, u8 gpu, u8 vrr) {
    return (u32)cpu | ((u32)gpu << 8) | ((u32)vrr << 16);
}
inline u8 GovernorStateCpu(u32 p) {
    return (u8)(p         & 0xFF);
}
inline u8 GovernorStateGpu(u32 p) {
    return (u8)((p >>  8) & 0xFF);
}
inline u8 GovernorStateVrr(u32 p) {
    return (u8)((p >> 16) & 0xFF);
}

static inline const char* skyclkFormatModule(SkyClkModule module, bool pretty)
{
    switch(module)
    {
        case SkyClkModule_CPU:
            return pretty ? "CPU" : "cpu";
        case SkyClkModule_GPU:
            return pretty ? "GPU" : "gpu";
        case SkyClkModule_MEM:
            return pretty ? "Memory" : "mem";
        case SkyClkModule_Display:
            return pretty ? "Display" : "display";
        case SkyClkModule_Governor:
            return pretty ? "Governor" : "governor";
        default:
            return "null";
    }
}

static inline const char* skyclkFormatThermalSensor(SkyClkThermalSensor thermSensor, bool pretty)
{
    switch(thermSensor) {
        case SkyClkThermalSensor_SOC:
            return pretty ? "SOC" : "soc";
        case SkyClkThermalSensor_PCB:
            return pretty ? "PCB" : "pcb";
        case SkyClkThermalSensor_Skin:
            return pretty ? "Skin" : "skin";
        case SkyClkThermalSensor_Battery:
            return pretty ? "BAT" : "battery";
        case SkyClkThermalSensor_PMIC:
            return pretty ? "PMIC" : "pmic";
        case SkyClkThermalSensor_CPU:
            return pretty ? "CPU" : "cpu";
        case SkyClkThermalSensor_GPU:
            return pretty ? "GPU" : "gpu";
        case SkyClkThermalSensor_MEM:
            return pretty ? "MEM" : "mem";
        case SkyClkThermalSensor_PLLX:
            return pretty ? "PLLX" : "pllx";
        case SkyClkThermalSensor_AO:
            return pretty ? "AO" : "ao";
        case SkyClkThermalSensor_BQ24193:
            return pretty ? "BQ24193" : "bq24193";
        case SkyClkThermalSensor_DRAM:
            return pretty ? "DRAM" : "dram";
        default:
            return "unknown";
    }
}

static inline const char* skyclkFormatPowerSensor(SkyClkPowerSensor powSensor, bool pretty)
{
    switch(powSensor)
    {
        case SkyClkPowerSensor_Now:
            return pretty ? "Now" : "now";
        case SkyClkPowerSensor_Avg:
            return pretty ? "Avg" : "avg";
        default:
            return "unknown";
    }
}

static inline const char* skyclkFormatProfile(SkyClkProfile profile, bool pretty)
{
    switch(profile)
    {
        case SkyClkProfile_Docked:
            return pretty ? "Docked" : "docked";
        case SkyClkProfile_Handheld:
            return pretty ? "Handheld" : "handheld";
        case SkyClkProfile_HandheldCharging:
            return pretty ? "Charging" : "handheld_charging";
        case SkyClkProfile_HandheldChargingUSB:
            return pretty ? "USB Charger" : "handheld_charging_usb";
        case SkyClkProfile_HandheldChargingOfficial:
            return pretty ? "PD Charger" : "handheld_charging_official";
        default:
            return "unknown";
    }
}


static inline const char* skyClkFormatVoltage(SkyClkVoltage voltage, bool pretty)
{
    switch(voltage)
    {
        case SkyClkVoltage_CPU:
            return pretty ? "CPU" : "cpu";
        case SkyClkVoltage_GPU:
            return pretty ? "GPU" : "gpu";
        case SkyClkVoltage_EMCVDD2:
            return pretty ? "VDD2" : "vdd2";
        case SkyClkVoltage_EMCVDDQ:
            return pretty ? "VDDQ" : "vddq";
        case SkyClkVoltage_SOC:
            return pretty ? "SOC" : "soc";
        case SkyClkVoltage_Display:
            return pretty ? "Display" : "display";
        default:
            return "unknown";
    }
}

static inline const char* skyClkFormatConsoleType(SkyClkConsoleType consoleType, bool pretty)
{
    switch(consoleType)
    {
        case SkyClkConsoleType_Icosa:
            return pretty ? "Icosa (V1)" : "icosa";
        case SkyClkConsoleType_Iowa:
            return pretty ? "Iowa (V2)" : "iowa";
        case SkyClkConsoleType_Hoag:
            return pretty ? "Hoag (Lite)" : "hoag";
        case SkyClkConsoleType_Aula:
            return pretty ? "Aula (OLED)" : "aula";
        default:
            return "unknown";
    }
}

// static inline const char* skyClkFormatPanel(SkyClkDisplayPanel panel, bool pretty)
// {
//     switch(panel)
//     {
//         case PANEL_JDI_XXX062M:
//             return pretty ? "JDI XXX062M" : "jdi_xxx062m";
//         case PANEL_JDI_LAM062M109A:
//             return pretty ? "JDI LAM062M109A" : "jdi_lam062m109a";
//         case PANEL_JDI_LPM062M326A:
//             return pretty ? "JDI LPM062M326A" : "jdi_lpm062m326a";
//         case PANEL_INL_P062CCA_AZ1:
//             return pretty ? "INL P062CCA-AZ1" : "inl_p062cca_az1";
//         case PANEL_AUO_A062TAN01:
//             return pretty ? "AUO A062TAN01" : "auo_a062tan01";
//         case PANEL_INL_2J055IA_27A:
//             return pretty ? "INL 2J055IA-27A" : "inl_2j055ia_27a";
//         case PANEL_AUO_A055TAN01:
//             return pretty ? "AUO A055TAN01" : "auo_a055tan01";
//         case PANEL_SHP_LQ055T1SW10:
//             return pretty ? "SHP LQ055T1SW10" : "shp_lq055t1sw10";
//         case PANEL_SAM_AMS699VC01:
//             return pretty ? "SAM AMS699VC01" : "sam_ams699vc01";
//         case PANEL_RR_SUPER5_OLED_V1:
//             return pretty ? "SUPER5 OLED" : "rr_super5_oled_v1";
//         case PANEL_RR_SUPER5_OLED_HD_V1:
//             return pretty ? "SUPER5 OLED HD" : "rr_super5_oled_hd_v1";
//         case PANEL_RR_SUPER7_IPS_V1:
//             return pretty ? "SUPER7 IPS" : "rr_super7_ips_v1";
//         case PANEL_RR_SUPER7_IPS_HD_V1:
//             return pretty ? "RR Super7 IPS HD V1" : "rr_super7_ips_hd_v1";
//         case PANEL_OEM_CLONE_6_2:
//             return pretty ? "OEM Clone 6.2" : "oem_clone_6_2";
//         case PANEL_OEM_CLONE_5_5:
//             return pretty ? "OEM Clone 5.5" : "oem_clone_5_5";
//         case PANEL_OEM_CLONE:
//             return pretty ? "OEM Clone" : "oem_clone";
//         default:
//             return "unknown";
//     }
// }