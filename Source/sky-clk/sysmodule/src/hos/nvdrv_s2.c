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

#include <string.h>
#include "nvdrv_s2.h"

/* NOTE: if you use a S1 only service the console will hang */
#define NVDRV_S2_SERVICE_NAME "nvdrv:t"

#define NVDRV_CMD_OPEN       0
#define NVDRV_CMD_IOCTL      1
#define NVDRV_CMD_CLOSE      2
#define NVDRV_CMD_INITIALIZE 3

#define NVDRV_S2_TMEM_SIZE 0x40000

#define NV_IOC_DIR(rq)  (((rq) >> 30) & 3)
#define NV_IOC_SIZE(rq) (((rq) >> 16) & 0x3FFF)
#define NV_IOC_WRITE 1
#define NV_IOC_READ  2

static Service g_nvdrvSrv;
static TransferMemory g_nvdrvTmem;

static Result _nvdrvS2Error(u32 error) {
    return error ? MAKERESULT(Module_LibnxNvidia, error & 0x1FFF) : 0;
}

Result nvdrvS2Initialize(void) {
    /* be cautious with sm */
    if (serviceIsActive(&g_nvdrvSrv)) {
        return 0;
    }

    Result rc = smGetService(&g_nvdrvSrv, NVDRV_S2_SERVICE_NAME);
    if (R_FAILED(rc)) {
        return rc;
    }

    rc = tmemCreate(&g_nvdrvTmem, NVDRV_S2_TMEM_SIZE, Perm_None);
    if (R_SUCCEEDED(rc)) {
        const u32 size = NVDRV_S2_TMEM_SIZE;
        u32 error = 0;

        rc = serviceDispatchInOut(&g_nvdrvSrv, NVDRV_CMD_INITIALIZE, size, error,
            .in_num_handles = 2,
            .in_handles = { CUR_PROCESS_HANDLE, g_nvdrvTmem.handle },
        );

        if (R_SUCCEEDED(rc)) {
            rc = _nvdrvS2Error(error);
        }
        
        if (R_FAILED(rc)) {
            tmemClose(&g_nvdrvTmem);
        }
    }

    if (R_FAILED(rc)) {
        serviceClose(&g_nvdrvSrv);
    }

    return rc;
}

void nvdrvS2Exit(void) {
    if (!serviceIsActive(&g_nvdrvSrv))
        return;
    serviceClose(&g_nvdrvSrv);
    tmemClose(&g_nvdrvTmem);
}

Result nvdrvS2Open(u32 *out_fd, const char *device_path) {
    struct {
        u32 fd;
        u32 error;
    } out = { 0 };

    Result rc = serviceDispatchOut(&g_nvdrvSrv, NVDRV_CMD_OPEN, out,
        .buffer_attrs = { SfBufferAttr_HipcMapAlias | SfBufferAttr_In },
        .buffers = { { device_path, strlen(device_path) } },
    );

    if (R_SUCCEEDED(rc)) {
        rc = _nvdrvS2Error(out.error);
    }

    if (R_SUCCEEDED(rc)) {
        *out_fd = out.fd;
    }

    return rc;
}

Result nvdrvS2Ioctl(u32 fd, u32 request, void *argp) {
    const size_t size = NV_IOC_SIZE(request);
    const u32 dir = NV_IOC_DIR(request);

    const struct {
        u32 fd;
        u32 request;
    } in = { fd, request };
    u32 error = 0;

    Result rc = serviceDispatchInOut(&g_nvdrvSrv, NVDRV_CMD_IOCTL, in, error,
        .buffer_attrs = {
            SfBufferAttr_HipcAutoSelect | SfBufferAttr_In,
            SfBufferAttr_HipcAutoSelect | SfBufferAttr_Out,
        },
        .buffers = {
            { (dir & NV_IOC_WRITE) ? argp : NULL, (dir & NV_IOC_WRITE) ? size : 0 },
            { (dir & NV_IOC_READ) ? argp : NULL, (dir & NV_IOC_READ) ? size : 0 },
        },
    );

    if (R_SUCCEEDED(rc)) {
        rc = _nvdrvS2Error(error);
    }
    
    return rc;
}

Result nvdrvS2Close(u32 fd) {
    u32 error = 0;
    Result rc = serviceDispatchInOut(&g_nvdrvSrv, NVDRV_CMD_CLOSE, fd, error);
    if (R_SUCCEEDED(rc)) {
        rc = _nvdrvS2Error(error);
    }
    
    return rc;
}
