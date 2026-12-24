// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Patcher.h"
#include "SkinTint.h"

#include <Windows.h>

namespace BUA
{
    namespace
    {
        constexpr RE::FormID kGenericLocalID = 0x800;
        constexpr auto       kSlot49 = RE::BGSBipedObjectForm::BipedObjectSlot::kModPelvisPrimary;
        constexpr auto       kSlotBody = RE::BGSBipedObjectForm::BipedObjectSlot::kBody;
        constexpr const char* kEmptyModel = "BodyUnderArmor\\empty_1.nif";
        constexpr const wchar_t* kIniPath = L"Data\\SKSE\\Plugins\\BodyUnderArmor.ini";
        constexpr const char*    kFitsPath = "Data\\SKSE\\Plugins\\BodyUnderArmor\\Fits.txt";

        struct OwnAddon
        {
            RE::TESObjectARMA* arma;
            std::string        model[2];
        };

        struct Redirect
        {
            std::string from;
            std::string to;
        };

        bool                                       g_enabled[2] = { true, true };
        std::vector<std::string>                   g_excludeArmors;
        std::vector<std::string>                   g_excludeModels;
        std::vector<std::string>                   g_includeArmors;
        std::vector<std::string>                   g_includeModels;
        std::vector<Redirect>                      g_redirects;
        std::unordered_set<std::string>            g_keepArmors;
        std::vector<OwnAddon>                      g_addons;
        Stats                                      g_stats;

        std::string Lower(std::string s)
        {
            std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

        std::string Trim(std::string s)
        {
            const auto b = s.find_first_not_of(" \t\r\n");
            const auto e = s.find_last_not_of(" \t\r\n");
            return b == std::string::npos ? std::string() : s.substr(b, e - b + 1);
        }

        std::string NormModel(const char* a_path)
        {
            std::string m = Lower(Trim(a_path ? a_path : ""));
            std::ranges::replace(m, '/', '\\');
            while (!m.empty() && m.front() == '\\') {
                m.erase(m.begin());
            }
            if (m.starts_with("meshes\\")) {
                m.erase(0, 7);
            }
            if (m.size() > 6 && (m.ends_with("_0.nif") || m.ends_with("_1.nif"))) {
                m = m.substr(0, m.size() - 6) + ".nif";
            }
            return m;
        }

        std::string FormKey(const RE::TESForm* a_form)
        {
            const auto* file = a_form->GetFile(0);
            if (!file) {
                return {};
            }
            char buf[32];
            sprintf_s(buf, "|0x%x", a_form->GetLocalFormID());
            return Lower(std::string(file->GetFilename())) + buf;
        }

        std::string NormKey(std::string a_val)
        {
            a_val = Lower(Trim(std::move(a_val)));
            if (const auto bar = a_val.find('|'); bar != std::string::npos) {
                try {
                    char buf[32];
                    sprintf_s(buf, "|0x%x", static_cast<unsigned>(std::stoul(a_val.substr(bar + 1), nullptr, 16)));
                    return Trim(a_val.substr(0, bar)) + buf;
                } catch (...) {
                }
            }
            return a_val;
        }

        template <class T>
        T* LookupKey(RE::TESDataHandler* a_dh, const std::string& a_key)
        {
            const auto bar = a_key.find('|');
            if (bar == std::string::npos) {
                return nullptr;
            }
            try {
                const auto id = static_cast<RE::FormID>(std::stoul(a_key.substr(bar + 1), nullptr, 16));
                return a_dh->LookupForm<T>(id, a_key.substr(0, bar));
            } catch (...) {
                return nullptr;
            }
        }

        bool MatchesModel(const std::vector<std::string>& a_patterns, const std::string& a_f, const std::string& a_m)
        {
            for (const auto& pat : a_patterns) {
                if ((!a_f.empty() && a_f.find(pat) != std::string::npos) || (!a_m.empty() && a_m.find(pat) != std::string::npos)) {
                    return true;
                }
            }
            return false;
        }

        void ApplyRedirects(RE::TESDataHandler* a_dh)
        {
            for (const auto& r : g_redirects) {
                auto* from = LookupKey<RE::TESObjectARMA>(a_dh, r.from);
                auto* to = LookupKey<RE::TESObjectARMA>(a_dh, r.to);
                if (!from || !to) {
                    SKSE::log::warn("[Redirect] {} > {}: {} not found, skipped", r.from, r.to, from ? r.to : r.from);
                    continue;
                }
                if (from->footstepSet) {
                    to->footstepSet = from->footstepSet;
                }
                for (auto* race : from->additionalRaces) {
                    if (race && race != to->race && std::ranges::find(to->additionalRaces, race) == to->additionalRaces.end()) {
                        to->additionalRaces.push_back(race);
                    }
                }
                std::uint32_t n = 0, kept = 0;
                for (auto* armo : a_dh->GetFormArray<RE::TESObjectARMO>()) {
                    if (!armo || std::ranges::find(armo->armorAddons, from) == armo->armorAddons.end()) {
                        continue;
                    }
                    if (g_keepArmors.contains(FormKey(armo))) {
                        ++kept;
                        continue;
                    }
                    for (auto& aa : armo->armorAddons) {
                        if (aa == from) {
                            aa = to;
                        }
                    }
                    ++n;
                }
                g_stats.redirected += n;
                SKSE::log::info("[Redirect] {} > {}: {} armors switched, {} kept", r.from, r.to, n, kept);
            }
        }

        std::unordered_map<std::string, RE::FormID> LoadFits()
        {
            std::unordered_map<std::string, RE::FormID> fits;
            std::ifstream in(kFitsPath);
            std::string   line;
            while (std::getline(in, line)) {
                line = Trim(line);
                if (line.empty() || line[0] == '#' || line[0] == ';') {
                    continue;
                }
                const auto eq = line.rfind('=');
                if (eq == std::string::npos) {
                    continue;
                }
                fits[Lower(Trim(line.substr(0, eq)))] = static_cast<RE::FormID>(std::stoul(Trim(line.substr(eq + 1)), nullptr, 16));
            }
            return fits;
        }

        void ApplyModels()
        {
            for (auto& a : g_addons) {
                for (int sex = 0; sex < 2; ++sex) {
                    a.arma->bipedModels[sex].SetModel(g_enabled[sex] ? a.model[sex].c_str() : kEmptyModel);
                }
            }
        }

        void SaveSettings()
        {
            WritePrivateProfileStringW(L"General", L"bFemale", g_enabled[1] ? L"1" : L"0", kIniPath);
            WritePrivateProfileStringW(L"General", L"bMale", g_enabled[0] ? L"1" : L"0", kIniPath);
        }

        void RefreshLoadedActors()
        {
            auto refresh = [](RE::Actor* a_actor) {
                if (a_actor && a_actor->Is3DLoaded()) {
                    a_actor->Update3DModel();
                    SkinTint::Schedule(a_actor);
                }
            };
            refresh(RE::PlayerCharacter::GetSingleton());
            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                for (auto& handle : lists->highActorHandles) {
                    if (auto actor = handle.get()) {
                        refresh(actor.get());
                    }
                }
            }
        }
    }

    void LoadSettings()
    {
        g_enabled[1] = GetPrivateProfileIntW(L"General", L"bFemale", 1, kIniPath) != 0;
        g_enabled[0] = GetPrivateProfileIntW(L"General", L"bMale", 1, kIniPath) != 0;
        g_excludeArmors.clear();
        g_excludeModels.clear();
        g_includeArmors.clear();
        g_includeModels.clear();
        g_redirects.clear();
        g_keepArmors.clear();

        std::ifstream in{ std::filesystem::path{ kIniPath } };
        std::string   line, section;
        while (std::getline(in, line)) {
            line = Trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') {
                continue;
            }
            if (line.front() == '[') {
                section = Lower(line);
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string::npos) {
                continue;
            }
            const auto key = Lower(Trim(line.substr(0, eq)));
            auto       val = line.substr(eq + 1);
            if (const auto sc = val.find(';'); sc != std::string::npos) {
                val.erase(sc);
            }
            val = Lower(Trim(val));
            if (section == "[exclude]" || section == "[include]") {
                const bool incl = section == "[include]";
                if (key == "armor") {
                    (incl ? g_includeArmors : g_excludeArmors).push_back(NormKey(val));
                } else if (key == "model") {
                    std::ranges::replace(val, '/', '\\');
                    (incl ? g_includeModels : g_excludeModels).push_back(val);
                }
            } else if (section == "[redirect]") {
                if (key == "addon") {
                    if (const auto gt = val.find('>'); gt != std::string::npos) {
                        g_redirects.push_back({ NormKey(val.substr(0, gt)), NormKey(val.substr(gt + 1)) });
                    }
                } else if (key == "keep") {
                    g_keepArmors.insert(NormKey(val));
                }
            }
        }
        g_stats.includeMode = !g_includeArmors.empty() || !g_includeModels.empty();
        SKSE::log::info("Settings: female {}, male {}; include {} armors + {} model patterns ({}); exclude {} armors + {} model "
                        "patterns; {} redirects, {} kept",
            g_enabled[1], g_enabled[0], g_includeArmors.size(), g_includeModels.size(),
            g_stats.includeMode ? "only listed armors get a piece" : "every body armor gets a piece", g_excludeArmors.size(),
            g_excludeModels.size(), g_redirects.size(), g_keepArmors.size());
    }

    void Patch()
    {
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (!dh || !dh->LookupModByName(kPluginFile)) {
            SKSE::log::error("{} is not active: nothing patched", kPluginFile);
            return;
        }
        auto* generic = dh->LookupForm<RE::TESObjectARMA>(kGenericLocalID, kPluginFile);
        if (!generic) {
            SKSE::log::error("generic addon 0x{:X} missing from {}: nothing patched", kGenericLocalID, kPluginFile);
            return;
        }

        std::unordered_map<std::string, RE::TESObjectARMA*> fitAddon;
        std::unordered_set<RE::TESObjectARMA*>              own{ generic };
        for (const auto& [key, id] : LoadFits()) {
            if (auto* a = dh->LookupForm<RE::TESObjectARMA>(id, kPluginFile)) {
                fitAddon[key] = a;
                own.insert(a);
            } else {
                SKSE::log::warn("Fits.txt: addon 0x{:X} not found ({})", id, key);
            }
        }

        std::vector<RE::TESRace*> races;
        for (auto* race : dh->GetFormArray<RE::TESRace>()) {
            if (race && race->HasKeywordString("ActorTypeNPC") && !race->data.flags.any(RE::RACE_DATA::Flag::kChild)) {
                races.push_back(race);
            }
        }
        g_stats.races = static_cast<std::uint32_t>(races.size());
        ApplyRedirects(dh);
        g_addons.clear();
        for (auto* a : own) {
            for (auto* race : races) {
                if (race != a->race && std::ranges::find(a->additionalRaces, race) == a->additionalRaces.end()) {
                    a->additionalRaces.push_back(race);
                }
            }
            g_addons.push_back({ a, { a->bipedModels[0].GetModel(), a->bipedModels[1].GetModel() } });
        }

        std::unordered_set<RE::TESObjectARMO*> skins;
        for (auto* race : dh->GetFormArray<RE::TESRace>()) {
            if (race && race->skin) {
                skins.insert(race->skin);
            }
        }
        for (auto* npc : dh->GetFormArray<RE::TESNPC>()) {
            if (npc && npc->skin) {
                skins.insert(npc->skin);
            }
        }

        auto* nord = dh->LookupForm<RE::TESRace>(0x13746, "Skyrim.esm");
        for (auto* armo : dh->GetFormArray<RE::TESObjectARMO>()) {
            if (!armo || !armo->bipedModelData.bipedObjectSlots.any(kSlotBody)) {
                continue;
            }
            if (armo->bipedModelData.bipedObjectSlots.any(kSlot49)) {
                ++g_stats.skippedSlot49;
                continue;
            }
            if (skins.contains(armo)) {
                ++g_stats.skippedSkin;
                continue;
            }

            RE::TESObjectARMA* pick = nullptr;
            RE::TESObjectARMA* first = nullptr;
            bool               already = false;
            for (auto* aa : armo->armorAddons) {
                if (!aa) {
                    continue;
                }
                if (own.contains(aa)) {
                    already = true;
                    break;
                }
                if (!aa->bipedModelData.bipedObjectSlots.any(kSlotBody)) {
                    continue;
                }
                if (!first) {
                    first = aa;
                }
                if (nord && aa->IsValidRace(nord)) {
                    pick = aa;
                    break;
                }
            }
            if (already) {
                continue;
            }
            pick = pick ? pick : first;
            if (!pick) {
                continue;
            }
            const auto fModel = NormModel(pick->bipedModels[1].GetModel());
            const auto mModel = NormModel(pick->bipedModels[0].GetModel());
            if (fModel.empty() && mModel.empty()) {
                continue;
            }
            const auto armoKey = FormKey(armo);
            if (g_stats.includeMode && std::ranges::find(g_includeArmors, armoKey) == g_includeArmors.end() &&
                !MatchesModel(g_includeModels, fModel, mModel)) {
                ++g_stats.skippedNotListed;
                continue;
            }
            const bool excluded = std::ranges::find(g_excludeArmors, armoKey) != g_excludeArmors.end() ||
                                  MatchesModel(g_excludeModels, fModel, mModel);
            if (excluded) {
                ++g_stats.skippedExcluded;
                continue;
            }
            RE::TESObjectARMA* addon = generic;
            if (auto it = fitAddon.find(fModel + "|" + mModel); it != fitAddon.end()) {
                addon = it->second;
                ++g_stats.armorsFitted;
            } else {
                ++g_stats.armorsGeneric;
            }
            armo->armorAddons.push_back(addon);
            armo->bipedModelData.bipedObjectSlots.set(kSlot49);
            ++g_stats.armorsPatched;
        }

        ApplyModels();
        g_stats.ready = true;
        SKSE::log::info("Patched {} body armors ({} fitted, {} generic); skipped {} skins, {} not in [Include], {} excluded, "
                        "{} already using slot 49; {} redirected; {} addons, {} humanoid races",
            g_stats.armorsPatched, g_stats.armorsFitted, g_stats.armorsGeneric, g_stats.skippedSkin, g_stats.skippedNotListed,
            g_stats.skippedExcluded, g_stats.skippedSlot49, g_stats.redirected, g_addons.size(), g_stats.races);
    }

    bool IsEnabled(bool a_female) { return g_enabled[a_female ? 1 : 0]; }

    void SetEnabled(bool a_female, bool a_on)
    {
        g_enabled[a_female ? 1 : 0] = a_on;
        ApplyModels();
        SaveSettings();
        RefreshLoadedActors();
        SKSE::log::info("{} pieces {}", a_female ? "Female" : "Male", a_on ? "on" : "off");
    }

    const Stats& GetStats() { return g_stats; }
}
