#pragma once
#include "injury/InjuryPenaltyManager.h"
#include "injury/InjuryApplicationManager.h"

namespace Serialization
{
	static constexpr std::uint32_t SerializationVersion = 1;
	static constexpr std::uint32_t ID = 'BBLT';
	static constexpr std::uint32_t SerializationType = 'BBLR';
	// Separate record, so versions without it can still read the first one
	static constexpr std::uint32_t CooldownType = 'BBLC';

    inline void SaveCallback(SKSE::SerializationInterface* a_skse)
    {
        if (!a_skse->OpenRecord(SerializationType, SerializationVersion)) {
            logger::error("Failed to open blade and blunt record");
            return;
        }
        else {
            auto injManager     = InjuryPenaltyHandler::GetSingleton();
            auto penToSerialize = injManager->currentInjuryPenalty;

            if (!a_skse->WriteRecordData(penToSerialize)) {
                logger::error("Failed to write size of record data");
                return;
            }
            else {
                logger::info(FMT_STRING("Serialized: {}"), std::to_string(penToSerialize));
            }
        }

        auto cooldown = InjuryApplicationManager::GetSingleton();
        if (!a_skse->OpenRecord(CooldownType, SerializationVersion) || !a_skse->WriteRecordData(cooldown->cooldownRemaining) ||
            !a_skse->WriteRecordData(cooldown->lastLevel)) {
            logger::error("Failed to write injury cooldown");
        }
    }

	inline void LoadCallback(SKSE::SerializationInterface* a_skse)
	{
		std::uint32_t type;
		std::uint32_t version;
		std::uint32_t length;
		while (a_skse->GetNextRecordInfo(type, version, length)) {
			if (version != SerializationVersion) {
				logger::error("Unable to load data");
				continue;
			}

			if (type == SerializationType) {
				float deserializedVal;
				if (!a_skse->ReadRecordData(deserializedVal)) {
					logger::error("Failed to load size");
					continue;
				}
				InjuryPenaltyHandler::GetSingleton()->currentInjuryPenalty = deserializedVal;
				logger::info(FMT_STRING("Deserialized: {}"), std::to_string(deserializedVal));
			}
			else if (type == CooldownType) {
				float        remaining;
				std::int32_t level;
				if (!a_skse->ReadRecordData(remaining) || !a_skse->ReadRecordData(level)) {
					logger::error("Failed to load injury cooldown");
					continue;
				}
				auto cooldown               = InjuryApplicationManager::GetSingleton();
				cooldown->cooldownRemaining = remaining;
				cooldown->lastLevel         = level;
				logger::info("Injury level {}, cooldown {} seconds left", level, remaining);
			}
		}
	}

	inline void RevertCallback([[maybe_unused]] SKSE::SerializationInterface* a_skse)
	{
		auto injManager = InjuryPenaltyHandler::GetSingleton();
		injManager->currentInjuryPenalty = 0.0f;	
		InjuryApplicationManager::GetSingleton()->Reset();
	}
}
