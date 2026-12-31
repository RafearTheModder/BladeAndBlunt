#include "Managers/StaggerHUDManager.h"
#include "Hooks.h"
#include "Settings.h"
#include "Utility/Extensions.h"

bool StaggerHUDManager::InstallTrueHUDHook()
{
    StaggerHUDSettings::HUDInstance = StaggerHUDBase::GetSingleton();
    StaggerHUDSettings::HUDInstance->trueHUDInterface = reinterpret_cast<TRUEHUD_API::IVTrueHUD3*>(TRUEHUD_API::RequestPluginAPI(TRUEHUD_API::InterfaceVersion::V3));
    return StaggerHUDBase::trueHUDInterface != nullptr;
}

float StaggerHUDBase::GetMaxStaggerCooldown(RE::Actor* a_actor)
{
    return 5.0f;
}

float StaggerHUDBase::GetCurrentStaggerCooldown(RE::Actor* a_actor)
{
    if (a_actor) {
        auto settings = Settings::GetSingleton();
        if (auto a_avOwner = a_actor->AsActorValueOwner()) {
            auto staggerAV_val = ActorValue::GetActorValueIDFromName(settings->staggerAV_str.data());
            // Without Actor Value Generator, StaggerPoints is its alias Variable10 minus the default of 5
            if (!ActorValue::IsKnown(staggerAV_val)) {
                return std::clamp(a_avOwner->GetActorValue(RE::ActorValue::kVariable10) + 5.0f, 0.0f, 5.0f);
            }
            auto staggerAV = a_avOwner->GetActorValue(staggerAV_val);
            return staggerAV;
        }
    }
    return 0.0f;
}

bool StaggerHUDManager::InstallStaggerHUDHook()
{
    auto trueHUD = GetModuleHandle(L"TrueHUD");

    // The interface can be null even when the module is loaded (older TrueHUD without the V3 API)
    if (trueHUD != nullptr && StaggerHUDBase::trueHUDInterface != nullptr) {
        auto& trampoline = SKSE::GetTrampoline();

        if (REL::Module::IsAtLeast(SKSE::RUNTIME_SSE_1_7_99)) {
            _Update = trampoline.write_call<5>(Hooks::Actor_Update_Hook.address(), Update);
        }
        else {
            _Update = trampoline.write_call<5>(Hooks::Actor_Update_Hook_Pre17.address(), Update);
        }


        RequestStaggerBarControl();
        SetBarStyle();
        return true;
    }
    return false;
}

float StaggerHUDManager::Update(RE::Actor* a_actor, float a_zPos, RE::TESObjectCELL* a_cell)
{
    if (a_actor && !a_actor->IsPlayer()) {
        if (auto a_actorHandle = a_actor->GetHandle()) {
            if (!StaggerHUDBase::trueHUDInterface->HasInfoBar(a_actorHandle, false)) {
                StaggerHUDBase::trueHUDInterface->OverrideSpecialBarColor(a_actorHandle, TRUEHUD_API::BarColorType::BarColor, StaggerHUDSettings::staggerBarColor);
                StaggerHUDBase::trueHUDInterface->OverrideSpecialBarColor(a_actorHandle, TRUEHUD_API::BarColorType::FlashColor, StaggerHUDSettings::staggerFlashColor);
            }
        }
    }

    return _Update(a_actor, a_zPos, a_cell);
}

bool StaggerHUDManager::RequestStaggerBarControl()
{
    if (!StaggerHUDSettings::HUDInstance->trueHUDInterface) {
        logger::info("TrueHUD API not acquired. Cannot install Stagger HUD");
        return false;
    }

    auto bar_control = StaggerHUDSettings::HUDInstance->trueHUDInterface->RequestSpecialResourceBarsControl(SKSE::GetPluginHandle());
    switch (bar_control) {
    case TRUEHUD_API::APIResult::OK:
        StaggerHUDSettings::HUDInstance->trueHUDInterface->RegisterSpecialResourceFunctions(SKSE::GetPluginHandle(), StaggerHUDBase::GetCurrentStaggerCooldown,
                                                                                            StaggerHUDBase::GetMaxStaggerCooldown, true, true);
        return true;
    case TRUEHUD_API::APIResult::AlreadyGiven:
        return true;
    case TRUEHUD_API::APIResult::AlreadyTaken:
        logger::info("TrueHUD API already taken by another plugin");
        return false;
    }
    return false;
}

void StaggerHUDManager::SetBarStyle()
{
    auto settings = Settings::GetSingleton();

    std::istringstream str_color{ settings->staggerBarColor };
    str_color >> std::hex >> StaggerHUDSettings::staggerBarColor;
    str_color.clear();
    str_color.str(settings->staggerFlashColor);
    str_color >> std::hex >> StaggerHUDSettings::staggerFlashColor;
}
