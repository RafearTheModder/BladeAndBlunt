#pragma once
#include "Utility/Cache.h"
#include "Settings.h"

//Originally intended to just implement some condition functions but iv been placing extensions/utility here as well
namespace Utility
{
	static inline RE::TESObjectWEAP* GetUnarmedWeapon()
	{
		auto** singleton{ reinterpret_cast<RE::TESObjectWEAP**>(Cache::getUnarmedWeaponAddress) };
		return *singleton;
	}

    // Skyrim VR has no GetActiveEffectList, and calling it there crashed the game. The visitor is the only safe way to read the effects.
    // From Rafear's Blade and Blunt VR.
    template <class Pred>
    static inline bool HasActiveEffectVR([[maybe_unused]] RE::Actor* a_actor, [[maybe_unused]] Pred a_matches)
    {
        bool found = false;
#ifdef ENABLE_SKYRIM_VR
        a_actor->AsMagicTarget()->VisitActiveEffects([&](RE::ActiveEffect* a_active) -> RE::BSContainer::ForEachResult {
            const auto setting = a_active ? a_active->GetBaseObject() : nullptr;
            if (setting && a_matches(setting)) {
                found = true;
                return RE::BSContainer::ForEachResult::kStop;
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
#endif
        return found;
    }

    static inline bool IsEthereal(RE::Actor* a_actor)
    {
        if (REL::Module::IsVR()) {
            return HasActiveEffectVR(a_actor, [](RE::EffectSetting* a_setting) { return a_setting->data.archetype == RE::EffectSetting::Archetype::kEtherealize; });
        }
        return a_actor->AsMagicTarget()->HasEffectWithArchetype(RE::EffectSetting::Archetype::kEtherealize);
    }

	static inline bool PlayerHasActiveMagicEffect(RE::EffectSetting* a_effect)
	{
		auto player = RE::PlayerCharacter::GetSingleton();

		if (REL::Module::IsVR()) {
			return HasActiveEffectVR(player, [&](RE::EffectSetting* a_setting) { return a_setting == a_effect; });
		}

		auto activeEffects = player->AsMagicTarget()->GetActiveEffectList();
		RE::EffectSetting* setting = nullptr;
		for (auto& effect : *activeEffects) {
			setting = effect ? effect->GetBaseObject() : nullptr;
			if (setting) {
				if (setting == a_effect) {
					return true;
				}
			}
		}
		return false;
	}

    inline static bool PlayerHasActiveMagicEffectWithKeyword(RE::BGSKeyword* keyword)
    {
        auto player = RE::PlayerCharacter::GetSingleton();

        if (REL::Module::IsVR()) {
            return HasActiveEffectVR(player, [&](RE::EffectSetting* a_setting) { return a_setting->HasKeywordID(keyword->GetFormID()); });
        }

        auto               activeEffects = player->AsMagicTarget()->GetActiveEffectList();
        RE::EffectSetting* setting       = nullptr;
        for (auto& effect : *activeEffects) {
            setting = effect ? effect->GetBaseObject() : nullptr;
            if (setting) {
                if ((setting->HasKeywordID(keyword->GetFormID()))) {
                    return true;
                }
            }
        }
        return false;
    }

	static inline bool IsSurvivalEnabled() {
		auto settings = Settings::GetSingleton();
		if (!settings || !settings->Survival_ModeEnabled) {
			return false;
		} 

		if (settings->Survival_ModeEnabled->value == 1.0) {
			return true;
		} else {
			return false;
		}
	}

    static inline bool IsPowerAttacking(RE::Actor* actor) {
        if (auto high = actor->GetHighProcess()) {
            if (const auto &attackData = high->attackData) {
                auto flags = attackData->data.flags;

                if (flags && flags.any(RE::AttackData::AttackFlag::kPowerAttack)) {
                    return true;
                }
            }
        }
        return false;
    }

	static inline float GetMaxHealth()
	{
		auto player = RE::PlayerCharacter::GetSingleton();

		return player->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, RE::ActorValue::kHealth) +
		       player->AsActorValueOwner()->GetPermanentActorValue(RE::ActorValue::kHealth);
	}

	//Credit: KernalsEgg for ApplySpell and IsPermanent
	//extensions
	static bool IsPermanent(RE::MagicItem* item)
	{
		switch (item->GetSpellType()) {
		case RE::MagicSystem::SpellType::kDisease:
		case RE::MagicSystem::SpellType::kAbility:
		case RE::MagicSystem::SpellType::kAddiction:
			{
				return true;
			}
		default:
			{
				return false;
			}
		}
	}
	
	static inline void ApplySpell(RE::Actor* caster, RE::Actor* target, RE::SpellItem* spell)
	{
		if (IsPermanent(spell)) {
			target->AddSpell(spell);
		} else {
			caster->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)->CastSpellImmediate(spell, false, target, 1.0F, false, 0.0F, nullptr);
		}
	}

    static constexpr uint32_t hash(const char* data, const size_t size) noexcept
    {
        uint32_t hash = 5381;

        for (const char* c = data; c < data + size; ++c) {
            hash = ((hash << 5) + hash) + (unsigned char)*c;
        }

        return hash;
    }

    constexpr uint32_t operator"" _h(const char* str, size_t size) noexcept
    {
        return hash(str, size);
    }
};
