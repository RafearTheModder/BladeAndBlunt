#pragma once

#include <RecentHitEventData.h>
#include <Utility/Utility.h>
#include <Settings.h>
#include "Utility/Extensions.h"
#include "injury/InjuryPenaltyManager.h"

class InjuryApplicationManager
{
public:
    static constexpr std::uint32_t                   kInjuryCooldownMs      = 3000;
    static constexpr float                           fInjuryThresholdMult25 = 0.25f;
    static constexpr float                           fInjuryThresholdMult50 = 0.50f;
    static constexpr float                           fInjuryThresholdMult75 = 0.75f;

    // Unpaused seconds before injury 1 can become 2, and 2 become 3. Same as MAG_InjuryCooldownSpell01 and 02.
    static constexpr float                           fCooldownSeconds[4] = { 0.0f, 60.0f, 180.0f, 0.0f };
    static constexpr std::int32_t                    kUnknownLevel       = -1;

	std::multimap<std::uint32_t, RecentHitEventData> recentInjuryRolls;

    float        cooldownRemaining = 0.0f;
    std::int32_t lastLevel         = kUnknownLevel;
    std::chrono::steady_clock::time_point lastUpdate{};
	
	static InjuryApplicationManager* GetSingleton()
	{
		static InjuryApplicationManager appHandler;
		return &appHandler;
	}

    static std::int32_t GetInjuryLevel()
    {
        auto settings = Settings::GetSingleton();
        auto player   = RE::PlayerCharacter::GetSingleton();
        return player->HasSpell(settings->InjurySpell3) ? 3 : player->HasSpell(settings->InjurySpell2) ? 2 : player->HasSpell(settings->InjurySpell1) ? 1 : 0;
    }

    // Called about twice a second while the game is not paused. Also catches injuries added or healed by something else.
    void UpdateCooldown(float seconds)
    {
        // Never count more than the real time that passed: in a long fight the summed frame times ran about 4% fast
        const auto  now      = std::chrono::steady_clock::now();
        const float realTime = std::chrono::duration<float>(now - lastUpdate).count();
        lastUpdate           = now;
        cooldownRemaining    = (std::max)(0.0f, cooldownRemaining - (std::min)(seconds, realTime));

        const auto level = GetInjuryLevel();
        if (level == lastLevel) {
            return;
        }
        if (level == 0) {
            cooldownRemaining = 0.0f;
        }
        else if (lastLevel != kUnknownLevel && level > lastLevel) {
            StartCooldown(level);
        }
        lastLevel = level;  // unknown only after loading a save from an older version: no cooldown then
    }

    void StartCooldown(std::int32_t level)
    {
        // One second extra: the next update also counts up to half a second from before now
        cooldownRemaining = fCooldownSeconds[level] > 0.0f ? fCooldownSeconds[level] + 1.0f : 0.0f;
        lastLevel         = level;
        logger::info("Injury level {}, next level blocked for {} seconds", level, cooldownRemaining);
    }

    void Reset()
    {
        cooldownRemaining = 0.0f;
        lastLevel         = kUnknownLevel;
        recentInjuryRolls.clear();
    }

    void ProcessHitInjuryApplication(RE::Actor* cause, RE::Actor* target, uint32_t runtime, float chanceMult)
    {
        auto settings = Settings::GetSingleton();

        if (settings->enableInjuries && (!settings->SMOnlyEnableInjuries || Utility::IsSurvivalEnabled())) {
            uint32_t roundedRunTime = RoundRunTime(runtime);

            PruneInjuryRolls(roundedRunTime);

            if (!HasRecentInjuryRoll(cause, target, roundedRunTime)) {
                RollForInjuryEvent(chanceMult);
                recentInjuryRolls.insert(std::make_pair(roundedRunTime, RecentHitEventData(target, cause, roundedRunTime)));
            }
        }
    }

private:

    bool HasRecentInjuryRoll(RE::Actor* causeActor, RE::Actor* targetActor, std::uint32_t runTime)
    {
        auto secondRuntime = recentInjuryRolls.lower_bound(runTime - kInjuryCooldownMs);
        // Loop over all hits within the last 1 second of runtime
        for (auto it = secondRuntime; it != recentInjuryRolls.end(); ++it) {
            if (it->second.cause == causeActor && it->second.target == targetActor) {
                return true;
                break;
            }
        }
        return false;
    }

    void PruneInjuryRolls(uint32_t runTime)
    {
        auto secondRuntime = recentInjuryRolls.lower_bound(runTime - 1000);

        auto it = recentInjuryRolls.begin();
        while (it != secondRuntime) {
            it = recentInjuryRolls.erase(it);
        }
    }

	static void RollForInjuryEvent(float chanceMult = 1.0f)
	{
		auto player = RE::PlayerCharacter::GetSingleton();
        auto maxHealth = Utility::GetMaxHealth();
		auto settings = Settings::GetSingleton();

        std::random_device rd;
        auto random = clib_util::RNG(rd()).Generate<float>(0.0f, 100.0f);
        auto* avOwner = player->AsActorValueOwner();
        auto health = avOwner->GetActorValue(RE::ActorValue::kHealth);

        auto injuryResistAv_val = ActorValue::GetActorValueIDFromName(settings->INJURY_RESIST.data());
        // Without Actor Value Generator InjuryResist does not exist.
        // BladeAndBlunt_AVG.toml aliases it to ShieldPerks, which is what the plugins write to.
        if (!ActorValue::IsKnown(injuryResistAv_val)) {
            injuryResistAv_val = RE::ActorValue::kShieldPerks;
        }
        auto injuryResist          = avOwner->GetActorValue(injuryResistAv_val);
        //auto injuryResist = avOwner->GetActorValue(RE::ActorValue::kShieldPerks);

        auto injuryResistMult = std::clamp((1 + injuryResist * -0.01f),0.0f,1.0f);
        auto finalChanceMult  = chanceMult * injuryResistMult;

        if (health <= maxHealth * fInjuryThresholdMult25) { // If health at or below 25%

			if (settings->InjuryChance25Health && random < settings->InjuryChance25Health->value * finalChanceMult) {
				ApplyInjury();
			}
		}
        else if (health <= maxHealth * fInjuryThresholdMult50) { // If health at or below 50%
            if (settings->InjuryChance50Health && random < settings->InjuryChance50Health->value * finalChanceMult) {
				ApplyInjury();
			}
        }
        else if (health <= maxHealth * fInjuryThresholdMult75) { // If health at or below 75%
            if (settings->InjuryChance90Health && random < settings->InjuryChance90Health->value * finalChanceMult) {
                ApplyInjury();
            }
        }
	}

	static void ApplyInjury()
	{
		auto player   = RE::PlayerCharacter::GetSingleton();
		auto settings = Settings::GetSingleton();
        auto manager  = GetSingleton();

        const auto level = GetInjuryLevel();
        if (level >= 3) {
            return;
        }

        // The injury spells also cast these cooldowns, but only through a script effect that needs the player to be in combat.
        // The timer kept here does not depend on that.
        if (level > 0 && (manager->cooldownRemaining > 0.0f ||
                          Utility::PlayerHasActiveMagicEffect(level == 1 ? settings->MAG_InjuryCooldown1 : settings->MAG_InjuryCooldown2))) {
            return;
        }

        RE::SpellItem* const spells[] = { nullptr, settings->InjurySpell1, settings->InjurySpell2, settings->InjurySpell3 };

        InjuryPenaltyHandler::OffsetSMIPenalty(level, level + 1);
        if (level > 0) {
            player->RemoveSpell(spells[level]);
        }
        player->AddSpell(spells[level + 1]);
        manager->StartCooldown(level + 1);
	}

	uint32_t RoundRunTime(uint32_t runTime)
	{
		auto flooredTime = static_cast<uint32_t>((runTime * 0.01f) + 0.5f);
		return flooredTime * 100;
	}
};
