// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Menu.h"
#include "Patcher.h"

#include <Windows.h>

namespace BUA::Menu
{
    namespace
    {
        struct ImGuiApi
        {
            bool (*checkbox)(const char*, bool*) = nullptr;
            void (*text)(const char*, const char*) = nullptr;
            void (*separatorText)(const char*) = nullptr;
        } g_ui;

        void Text(const char* s) { g_ui.text(s, nullptr); }

        void __stdcall DrawPanel()
        {
            const auto& st = GetStats();
            if (g_ui.separatorText) {
                g_ui.separatorText("Show the body under armor");
            }
            bool female = IsEnabled(true);
            if (g_ui.checkbox("Women", &female)) {
                if (auto* t = SKSE::GetTaskInterface()) {
                    t->AddTask([female]() { SetEnabled(true, female); });
                }
            }
            bool male = IsEnabled(false);
            if (g_ui.checkbox("Men", &male)) {
                if (auto* t = SKSE::GetTaskInterface()) {
                    t->AddTask([male]() { SetEnabled(false, male); });
                }
            }
            if (g_ui.separatorText) {
                g_ui.separatorText("Status");
            }
            char buf[256];
            if (!st.ready) {
                Text("Not active: BodyUnderArmor.esp is missing or disabled (see BodyUnderArmor.log).");
                return;
            }
            sprintf_s(buf, "%u body armors patched: %u with a piece fitted to that armor, %u with the generic piece.",
                st.armorsPatched, st.armorsFitted, st.armorsGeneric);
            Text(buf);
            if (st.includeMode) {
                sprintf_s(buf, "Skipped: %u not in [Include], %u excluded, %u naked-body skins, %u already using slot 49.",
                    st.skippedNotListed, st.skippedExcluded, st.skippedSkin, st.skippedSlot49);
            } else {
                sprintf_s(buf, "Skipped: %u naked-body skins, %u excluded in BodyUnderArmor.ini, %u already using slot 49.",
                    st.skippedSkin, st.skippedExcluded, st.skippedSlot49);
            }
            Text(buf);
            if (st.redirected) {
                sprintf_s(buf, "%u armors switched to their opened mesh ([Redirect]).", st.redirected);
                Text(buf);
            }
            Text("Exclude an armor: add  Armor = Plugin.esp|0xFormID  under [Exclude] in BodyUnderArmor.ini, then restart.");
        }

        template <class T>
        bool Resolve(HMODULE m, const char* name, T& out)
        {
            out = reinterpret_cast<T>(GetProcAddress(m, name));
            return out != nullptr;
        }
    }

    void Install()
    {
        const HMODULE m = GetModuleHandleW(L"SKSEMenuFramework.dll");
        if (!m) {
            SKSE::log::warn("SKSE Menu Framework not found: settings only in BodyUnderArmor.ini");
            return;
        }
        using FnAddSectionItem = void (*)(const char*, void(__stdcall*)());
        FnAddSectionItem addSection = nullptr;
        const bool ok = Resolve(m, "AddSectionItem", addSection) && Resolve(m, "igCheckbox", g_ui.checkbox) &&
                        Resolve(m, "igTextUnformatted", g_ui.text);
        Resolve(m, "igSeparatorText", g_ui.separatorText);
        if (!ok) {
            SKSE::log::warn("SKSE Menu Framework exports incomplete: settings only in BodyUnderArmor.ini");
            return;
        }
        addSection("Body Under Armor/Settings", &DrawPanel);
        SKSE::log::info("Settings page registered with SKSE Menu Framework");
    }
}
