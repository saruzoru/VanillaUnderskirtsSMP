// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Saruzoru

#include "SkinTint.h"

namespace BUA::SkinTint
{
    namespace
    {
        constexpr std::string_view kPieceShape = "BodyUnderArmor";

        constexpr int kPasses[] = { 2, 15, 60 };

        RE::BSLightingShaderMaterialFacegenTint* TintMaterial(RE::BSGeometry* a_geom)
        {
            auto* prop = a_geom->GetGeometryRuntimeData().shaderProperty.get();
            auto* lighting = prop ? netimmerse_cast<RE::BSLightingShaderProperty*>(prop) : nullptr;
            auto* material = lighting ? lighting->material : nullptr;
            if (material && material->GetFeature() == RE::BSShaderMaterial::Feature::kFaceGenRGBTint) {
                return static_cast<RE::BSLightingShaderMaterialFacegenTint*>(material);
            }
            return nullptr;
        }

        bool IsWhite(const RE::NiColor& a_c)
        {
            return a_c.red > 0.999f && a_c.green > 0.999f && a_c.blue > 0.999f;
        }

        int TintTree(RE::NiAVObject* a_root)
        {
            if (!a_root) {
                return 0;
            }
            std::optional<RE::NiColor> tint;
            std::vector<RE::BSLightingShaderMaterialFacegenTint*> pieces;
            RE::BSVisit::TraverseScenegraphGeometries(a_root, [&](RE::BSGeometry* a_geom) -> RE::BSVisit::BSVisitControl {
                if (auto* mat = TintMaterial(a_geom)) {
                    if (a_geom->name == kPieceShape) {
                        pieces.push_back(mat);
                    } else if (!tint && !IsWhite(mat->tintColor)) {
                        tint = mat->tintColor;
                    }
                }
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            if (!tint) {
                return 0;
            }
            for (auto* mat : pieces) {
                mat->tintColor = *tint;
            }
            return static_cast<int>(pieces.size());
        }

        void Apply(RE::Actor* a_actor)
        {
            if (!a_actor || !a_actor->Is3DLoaded()) {
                return;
            }
            TintTree(a_actor->Get3D(false));
            TintTree(a_actor->Get3D(true));
        }

        void QueuePass(RE::ActorHandle a_handle, int a_framesLeft, std::size_t a_pass)
        {
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                return;
            }
            tasks->AddTask([a_handle, a_framesLeft, a_pass]() {
                if (a_framesLeft > 0) {
                    QueuePass(a_handle, a_framesLeft - 1, a_pass);
                    return;
                }
                auto actor = a_handle.get();
                if (!actor) {
                    return;
                }
                Apply(actor.get());
                if (a_pass + 1 < std::size(kPasses)) {
                    QueuePass(a_handle, kPasses[a_pass + 1] - kPasses[a_pass], a_pass + 1);
                }
            });
        }

        class Sink :
            public RE::BSTEventSink<RE::TESEquipEvent>,
            public RE::BSTEventSink<RE::TESObjectLoadedEvent>
        {
        public:
            static Sink* Get()
            {
                static Sink sink;
                return &sink;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event, RE::BSTEventSource<RE::TESEquipEvent>*) override
            {
                if (a_event && a_event->actor) {
                    Schedule(a_event->actor->As<RE::Actor>());
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_event, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
            {
                if (a_event && a_event->loaded) {
                    if (auto* form = RE::TESForm::LookupByID(a_event->formID)) {
                        Schedule(form->As<RE::Actor>());
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
    }

    void Schedule(RE::Actor* a_actor)
    {
        if (a_actor) {
            QueuePass(a_actor->GetHandle(), kPasses[0], 0);
        }
    }

    void Install()
    {
        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        if (!holder) {
            SKSE::log::warn("Skin tint: no event source holder, the piece keeps the nif's skin tint");
            return;
        }
        holder->AddEventSink<RE::TESEquipEvent>(Sink::Get());
        holder->AddEventSink<RE::TESObjectLoadedEvent>(Sink::Get());
        SKSE::log::info("Skin tint: the piece takes the skin tone of the actor's other skin after equip / 3D load");
    }
}
