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

#include "../file/errors.hpp"
#include "process_management.hpp"

#include <kaihen/plugin.h>

namespace hos {

    namespace {
        constexpr u64 Qlaunch = 0x0400000000001000ULL;
    }  // namespace

    // Nothing to open: the running application comes from HEN on the plugin's
    // control session (pluginRunningApplication), so no PM service is held.
    void InitializeProcessManagement() {
    }

    u64 GetCurrentApplicationId() {
        // HEN reports 0 for the Home Menu, and until it reports one. The Home
        // Menu's profile is keyed by Qlaunch's program ID.
        const u64 programId = pluginRunningApplication();
        return programId ? programId : Qlaunch;
    }

    void ExitProcessManagement() {
    }

}  // namespace hos
