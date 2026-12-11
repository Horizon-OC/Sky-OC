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

/* nns::nvdrv::INvDrvServices */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <switch.h>

Result nvdrvS2Initialize(void);
void nvdrvS2Exit(void);

Result nvdrvS2Open(u32 *out_fd, const char *device_path);
Result nvdrvS2Ioctl(u32 fd, u32 request, void *argp);
Result nvdrvS2Close(u32 fd);

#ifdef __cplusplus
}
#endif
