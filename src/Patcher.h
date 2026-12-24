// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#pragma once

namespace BUA
{
    inline constexpr std::string_view kPluginFile = "BodyUnderArmor.esp";

    struct Stats
    {
        std::uint32_t armorsPatched = 0;
        std::uint32_t armorsFitted = 0;
        std::uint32_t armorsGeneric = 0;
        std::uint32_t skippedSkin = 0;
        std::uint32_t skippedExcluded = 0;
        std::uint32_t skippedSlot49 = 0;
        std::uint32_t skippedNotListed = 0;
        std::uint32_t redirected = 0;
        bool          includeMode = false;
        std::uint32_t races = 0;
        bool          ready = false;
    };

    void          LoadSettings();
    void          Patch();
    bool          IsEnabled(bool a_female);
    void          SetEnabled(bool a_female, bool a_on);
    const Stats&  GetStats();
}
