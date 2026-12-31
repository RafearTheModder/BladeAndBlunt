#pragma once

#include "Utility/Cache.h"
#include "Utility/Utility.h"

class InjuryPenaltyHandler
{
public:
	static InjuryPenaltyHandler* GetSingleton()
	{
		static InjuryPenaltyHandler penaltyHandler;
		return &penaltyHandler;
	}

	float currentInjuryPenalty = 0.0f;

	void CheckInjuryAvPenalty()
	{
        // Only one mod may take the penalty off maximum health. See SMIAppliesPenalty.
		auto settings = Settings::GetSingleton();
		if (ShouldHandleInjuryPenalties()) {
			auto player = Cache::GetPlayerSingleton();
			if (player->HasSpell(settings->InjurySpell1)) {
				ApplyAttributePenalty(settings->injury1AVPercent);
			} else if (player->HasSpell(settings->InjurySpell2)) {
				ApplyAttributePenalty(settings->injury2AVPercent);
			} else if (player->HasSpell(settings->InjurySpell3)) {
				ApplyAttributePenalty(settings->injury3AVPercent);
			} else {
				RemoveAttributePenalty();
			}
		} else {
			RemoveAttributePenalty();
		}
	}

    // Once told to handle injuries, SMI applies the penalty with Survival Mode on or off. Its own test
    // (CalculateHealthPenaltyPercentBladeAndBlunt) skips it when MAG_InjuriesSMOnly is set or MAG_InjuriesAndRest is 0. B&B covers those.
    static bool SMIAppliesPenalty()
    {
        auto settings = Settings::GetSingleton();
        return settings->SMIHandlingInjuries && settings->MAG_InjuriesSMOnly->value == 0.0f && settings->MAG_InjuryAndRest->value != 0.0f;
    }

    // SMI lowers maximum health without giving back the same amount of damage, so a new injury at very low health could kill the player.
    // It runs every half second. Restore its share just before it does; B&B's own penalty already does this in ApplyAttributePenalty.
    static void OffsetSMIPenalty(int oldLevel, int newLevel)
    {
        if (!SMIAppliesPenalty()) {
            return;
        }
        auto       settings = Settings::GetSingleton();
        auto*      avOwner  = RE::PlayerCharacter::GetSingleton()->AsActorValueOwner();
        const auto maxHealth = Utility::GetMaxHealth() + avOwner->GetActorValue(RE::ActorValue::kVariable04);  // SMI keeps its health penalty here
        const auto loss      = std::ceil(maxHealth * (settings->smiInjuryPercent[newLevel] - settings->smiInjuryPercent[oldLevel])) + 1.0f;
        if (loss > 0.0f) {
            avOwner->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, RE::ActorValue::kHealth, loss);
        }
    }

    bool ShouldHandleInjuryPenalties()
    {
        auto settings = Settings::GetSingleton();

        if (!settings->enableInjuries){
            return false;
        }

        if (SMIAppliesPenalty()) {
            return false;
        }

        if (settings->SMOnlyEnableInjuries && !Utility::IsSurvivalEnabled()){
            return false;
        }

        return true;
    }

    //This SHOULD be deprecated
	void ApplyAttributePenalty(float percentPen)
	{
		auto player = RE::PlayerCharacter::GetSingleton();

		float maxPenAv = GetMaxHealthAv();

		float lastPenaltyMag = currentInjuryPenalty;
		float newPenaltyMag = std::roundf(maxPenAv * percentPen);

		if (newPenaltyMag > maxPenAv) {
			newPenaltyMag = maxPenAv;
		}
		auto magDelta = lastPenaltyMag - newPenaltyMag;

		if (magDelta < 0) {
            player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, RE::ActorValue::kHealth, -1 * magDelta); // Damage or restore AV
		}

		//Set tracker av not actual damage
		currentInjuryPenalty = newPenaltyMag;
		
		player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kHealth, magDelta); // Damage or restore AV
	}

	void RemoveAttributePenalty()
	{
		auto player = RE::PlayerCharacter::GetSingleton();

		float currentPenaltyMag = currentInjuryPenalty;

		if (currentPenaltyMag > 0) {
			currentInjuryPenalty = 0.0f;
			SetAttributePenaltyUIGlobal(0.0f);
            player->AsActorValueOwner()->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, RE::ActorValue::kHealth, currentPenaltyMag);
		}
	}

	static void SetAttributePenaltyUIGlobal(float penaltyPerc)
	{
		auto newVal = penaltyPerc * 100.0f;
		newVal = std::clamp(newVal, 0.0f, 100.0f);
		auto settings = Settings::GetSingleton();
		if (settings->HealthPenaltyUIGlobal) {
			settings->HealthPenaltyUIGlobal->value = newVal;
		}
	}

	float GetMaxHealthAv()
	{
		return Utility::GetMaxHealth() + currentInjuryPenalty;
	}
};
