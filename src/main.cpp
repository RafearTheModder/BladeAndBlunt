#include "Hooks.h"
#include "Utility/Cache.h"
#include "Events.h"
#include "Serialization.h"

// CommonLib only compiles logger::init() when AE support is on, so a VR-only build has to open its own log.
void OpenLog()
{
#ifdef ENABLE_SKYRIM_AE
    logger::init();
#else
    auto path = logger::log_directory();
    if (!path) {
        return;
    }
    *path /= std::format("{}.log", SKSE::PluginDeclaration::GetSingleton()->GetName());

    auto log = std::make_shared<spdlog::logger>("global", std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true));
    log->set_level(spdlog::level::info);
    log->flush_on(spdlog::level::info);
    spdlog::set_default_logger(std::move(log));
    spdlog::set_pattern("[%T.%e] [%L] %v");
#endif
}

void InitListener(SKSE::MessagingInterface::Message* a_msg)
{
	auto settings = Settings::GetSingleton();
	switch (a_msg->type)
	{
	case SKSE::MessagingInterface::kNewGame:
	case SKSE::MessagingInterface::kPostLoadGame:
		Settings::GetSingleton()->SetGlobalsAndGameSettings();
		break;
	case SKSE::MessagingInterface::kPostLoad:
		if (!Hooks::InstallBashMultHook()) {
			logger::error("Bash hook installation failed.");
		} else {
			logger::info("Bash hook installed");
		}

        if (!Hooks::InstallTrueHUDHook()) {
            logger::info("TrueHUD not found. Stagger bar disabled");
        } else {
            logger::info("Obtained TrueHUD API");
        }

		break;
	case SKSE::MessagingInterface::kDataLoaded:
		if (settings) {
			settings->LoadForms();
			settings->AdjustWeaponStaggerVals();
			settings->ReplacePowerAttackKeywords();
            settings->ToggleSMIFromBnB();

            if (!Hooks::InstallStaggerHUDHook()) {
                logger::info("Stagger HUD not installed");
            }
            else {
                logger::info("Stagger HUD installed");
            }
		}
        OnHitEventHandler::Register();

		break;
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
	SKSE::Init(skse);
    OpenLog();
    const auto plugin{ SKSE::PluginDeclaration::GetSingleton() };
    const auto version{ plugin->GetVersion() };

    logger::info("{} {} loading...", plugin->GetName(), version);

	SKSE::AllocTrampoline(512);
	Cache::CacheAddLibAddresses();
	Settings::GetSingleton()->LoadSettings();
	if (!Hooks::InstallHooks())
	{
		logger::error("Hook installation failed.");
		return false;
	}

	auto messaging = SKSE::GetMessagingInterface();
	if (!messaging->RegisterListener(InitListener))
	{
		return false;
	}

	if (auto serialization = SKSE::GetSerializationInterface()) {
		serialization->SetUniqueID(Serialization::ID);
		serialization->SetLoadCallback(&Serialization::LoadCallback);
        serialization->SetSaveCallback(&Serialization::SaveCallback);
        serialization->SetRevertCallback(&Serialization::RevertCallback);
	}

	logger::info("Blade and Blunt loaded.");
	spdlog::default_logger()->flush();
	return true;
}
