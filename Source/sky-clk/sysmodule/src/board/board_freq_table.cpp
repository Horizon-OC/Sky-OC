#include "board_freq_table.hpp"

#include <cstddef>

namespace board {
    namespace {
        constexpr u32 CpuFreqListHz[] = {
            115200000, 204000000, 307000000, 409000000, 512000000, 614000000, 704000000, 806000000, 908000000,
            985600000, 998400000, 1011000000, 1100800000, 1113000000, 1203000000, 1305000000,
            1408000000, 1510000000, 1523200000, 1612000000, 1689600000, 1702400000
        };

        constexpr u32 GpuFreqListHz[] = {
            306000000, 408000000, 510000000, 561000000, 612000000, 714000000, 816000000, 918000000,
            1007250000, 1109000000, 1211000000, 1313000000, 1389750000,
        };
        constexpr u32 MemFreqListHz[] = {
            204000000, 665600000, 1600000000, 1904000000, 2133000000, 2750000000, 3200000000,
        };

        // some dram have more freq than others
        constexpr u32 MemFreqTopHz[] = {
            3750000000,
            4266000000,
        };

        u32 CopyHzList(const u32 *hz, std::size_t count, u32 *outList, u32 maxCount) {
            std::size_t n = count < maxCount ? count : maxCount;
            for (std::size_t i = 0; i < n; i++) {
                outList[i] = hz[i];
            }
            return static_cast<u32>(n);
        }
    }  // namespace

    u32 HardcodedRangeFreqList(HocClkModule module, u32 reportedMaxHz, u32 *outList, u32 maxCount) {
        switch (module) {
            case HocClkModule_CPU:
                return CopyHzList(CpuFreqListHz, sizeof(CpuFreqListHz) / sizeof(CpuFreqListHz[0]), outList, maxCount);
            case HocClkModule_GPU:
                return CopyHzList(GpuFreqListHz, sizeof(GpuFreqListHz) / sizeof(GpuFreqListHz[0]), outList, maxCount);
            case HocClkModule_MEM: {
                u32 hz[sizeof(MemFreqListHz) / sizeof(MemFreqListHz[0]) + 1] = {};
                std::size_t count = sizeof(MemFreqListHz) / sizeof(MemFreqListHz[0]);

                for (std::size_t i = 0; i < count; i++) {
                    hz[i] = MemFreqListHz[i];
                }

                for (u32 top : MemFreqTopHz) {
                    if (reportedMaxHz == top) {
                        hz[count++] = top;
                        break;
                    }
                }
                
                return CopyHzList(hz, count, outList, maxCount);
            }
            default:
                return 0;
        }
    }
}  // namespace board
