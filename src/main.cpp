// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "Menu.h"
#include "Patcher.h"
#include "SkinTint.h"

#include <ShlObj.h>
#include <Windows.h>
#include <combaseapi.h>

namespace
{
    std::optional<std::filesystem::path> ResolveLogDirectory()
    {
        PWSTR         buffer = nullptr;
        const HRESULT hr = SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, nullptr, &buffer);
        std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> knownPath(buffer, CoTaskMemFree);
        if (SUCCEEDED(hr) && knownPath) {
            std::filesystem::path path = knownPath.get();
            path /= "My Games";
            std::error_code ec;
            path /= REL::Module::IsVR()                              ? "Skyrim VR" :
                    std::filesystem::exists("steam_api64.dll", ec) ? "Skyrim Special Edition" :
                                                                     "Skyrim Special Edition GOG";
            path /= "SKSE";
            return path;
        }
        return SKSE::log::log_directory();
    }

    void InitLog()
    {
        auto path = ResolveLogDirectory();
        if (!path) {
            return;
        }
        std::error_code ec;
        std::filesystem::create_directories(*path, ec);
        *path /= "BodyUnderArmor.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto logger = std::make_shared<spdlog::logger>("BodyUnderArmor", std::move(sink));
        logger->set_level(spdlog::level::info);
        logger->flush_on(spdlog::level::info);
        logger->set_pattern("[%H:%M:%S.%e] [%l] %v");
        spdlog::set_default_logger(std::move(logger));
    }
}

SKSEPluginInfo(
    .Version = { 1, 0, 1, 0 },
    .Name = "BodyUnderArmor",
    .Author = "Saruzoru",
    .StructCompatibility = SKSE::StructCompatibility::Independent,
    .RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary
)

extern "C" __declspec(dllexport) bool SKSEPlugin_Load(const SKSE::LoadInterface* a_skse)
{
    if (!a_skse) {
        return false;
    }
    SKSE::Init(a_skse);
    InitLog();

    SKSE::log::info("BodyUnderArmor 1.0.1 loaded, game {} [{}]", a_skse->RuntimeVersion().string(),
        REL::Module::IsVR() ? "VR" : REL::Module::IsAE() ? "AE" : "SE");
    BUA::LoadSettings();
    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
        switch (a_msg->type) {
        case SKSE::MessagingInterface::kPostLoad:
            BUA::Menu::Install();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            BUA::Patch();
            BUA::SkinTint::Install();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            BUA::SkinTint::Schedule(RE::PlayerCharacter::GetSingleton());
            break;
        default:
            break;
        }
    });
    return true;
}
