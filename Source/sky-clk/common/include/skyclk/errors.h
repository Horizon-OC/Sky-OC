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

#define SKYCLK_ERROR_MODULE 388
#define SKYCLK_ERROR(desc) ((SKYCLK_ERROR_MODULE & 0x1FF) | (SkyClkError_##desc & 0x1FFF)<<9)

typedef enum
{
    SkyClkError_Generic = 0,
    SkyClkError_ConfigNotLoaded = 1,
    SkyClkError_ConfigSaveFailed = 2,
    SkyClkError_NotReady = 3,           /* plugin is starting or stopping */
    // SkyClkError_SocThermFail = 3,
} SkyClkError;
