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

/* --------------------------------------------------------------------------
 * "THE BEER-WARE LICENSE" (Revision 42):
 * <p-sam@d3vs.net>, <natinusala@gmail.com>, <m4x@m4xw.net>
 * wrote this file. As long as you retain this notice you can do whatever you
 * want with this stuff. If you meet any of us some day, and you think this
 * stuff is worth it, you can buy us a beer in return.  - The sys-clk authors
 * --------------------------------------------------------------------------
 */

#include <hocclk/apm.h>

/*  ID            CPU         GPU         DRAM        */
HocClkApmConfiguration hocclk_g_apm_configurations[] = {
    { 0x00030000, 1100800000, 561000000,  2133000000 }, /* Handheld */
    { 0x00030001, 998400000,  1007250000, 3200000000 }, /* Docked */
    { 0x00030002, 1523200000, 306000000,  2133000000 }, /* Handheld boost mode */
    { 0x00030003, 1523200000, 306000000,  3200000000 }, /* Docked boost mode */
    { 0x00030004, 1100800000, 306000000,  2133000000 }, /* ??? */
    { 0x00030005, 998400000,  306000000,  3200000000 }, /* ??? */
    { 0, 0, 0, 0 },
};
