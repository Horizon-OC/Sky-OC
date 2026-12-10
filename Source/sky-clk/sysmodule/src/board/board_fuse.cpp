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

#include <cstring>
#include <switch.h>

#include "board.hpp"
#include "board_fuse.hpp"


namespace board {

    void SetGpuBracket(u16 speedo, u8 &gpuBracket) {
        switch (speedo) {
            case 1300 ... 1624:
                gpuBracket = 0;
                break;
            case 1625 ... 1689:
                gpuBracket = 1;
                break;
            case 1690 ... 1753:
                gpuBracket = 2;
                break;
            case 1754 ... 1849:
                gpuBracket = 3;
                break;
            default:
                gpuBracket = 0;
                break;
        }
    }

    void SetCpuBracket(u16 speedo, u8 &cpuBracket) {
        switch (speedo) {
            case 1451 ... 1500:
                cpuBracket = 6;
                break;
            case 1501 ... 1550:
                cpuBracket = 5;
                break;
            case 1551 ... 1600:
                cpuBracket = 4;
                break;
            case 1601 ... 1650:
                cpuBracket = 3;
                break;
            case 1651 ... 1700:
                cpuBracket = 2;
                break;
            case 1701 ... 1750:
                cpuBracket = 1;
                break;
            case 1751 ... 1800:
                cpuBracket = 0;
                break;
            default:
                cpuBracket = 6;
                break;
        }
    }

}  // namespace board
