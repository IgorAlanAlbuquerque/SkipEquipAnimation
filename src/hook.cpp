#include "hook.h"
#include "util.h"

using namespace std::literals;
using namespace Util;

namespace
{
    enum class EquipMode
    {
        Normal,      // play animation normally
        Skip,        // playAnim=false + delayed SendEquipEvents
        InstantAnim, // playAnim=true, fast-forward clip, suppress Generate
    };
    static inline EquipMode GetEquipMode(const RE::Character* a_this, bool a_playAnim)
    {
        if (a_this)
        {
            bool instantAnim = false;
            a_this->GetGraphVariableBool("InstantEquipAnim", instantAnim);
            if (instantAnim && a_playAnim)
                return EquipMode::InstantAnim;

            bool skipAnim = false;
            a_this->GetGraphVariableBool("SkipEquipAnimation", skipAnim);
            if (skipAnim && a_playAnim)
                return EquipMode::Skip;
        }
        return EquipMode::Normal;
    }

    static inline std::vector<RE::hkbClipGenerator*> g_pendingClips;
    static inline std::vector<RE::hkbClipGenerator*> g_suppressedClips;

    bool IsEquipClip(std::string_view nm)
    {
        return Util::String::iContains(nm, "Equip");
    }

    RE::Actor* GetActorFromContext(const RE::hkbContext& a_context)
    {
        if (!a_context.character)
            return nullptr;

        const auto* graph = reinterpret_cast<const RE::BShkbAnimationGraph*>(
            reinterpret_cast<const std::byte*>(a_context.character) - 0xC0);

        return graph->holder;
    }

    static bool CheckIsValidBoundObject(const RE::TESForm* a_object)
    {
        if (!a_object)
            return false;
        if (a_object->IsMagicItem())
            return true;
        return a_object->As<RE::TESObjectWEAP>() != nullptr || a_object->As<RE::TESObjectARMO>() != nullptr;
    }

    static void SendEquipEvents(RE::ActorHandle a_actorHandle)
    {
        auto actor = a_actorHandle.get().get();
        if (!actor || actor->IsDisabled() || actor->IsDead()) return;
        auto const* rHandObj = actor->GetEquippedObject(false);
        auto const* lHandObj = actor->GetEquippedObject(true);

        using namespace ObjectUtil::Actor;

        auto eventSource = GetAnimationEventSource(actor);
        if (!eventSource) return;

        RE::BSAnimationGraphEvent weaponDraw = {"weaponDraw", actor, ""};
        eventSource->SendEvent(&weaponDraw);

        if ((lHandObj && (lHandObj->IsWeapon() || lHandObj->IsArmor())) ||
            (rHandObj && (rHandObj->IsWeapon() || rHandObj->IsArmor())))
        {
            RE::BSAnimationGraphEvent WeapEquip_Out       = {"WeapEquip_Out",       actor, ""};
            RE::BSAnimationGraphEvent WeapEquip_OutMoving = {"WeapEquip_OutMoving", actor, ""};
            eventSource->SendEvent(&WeapEquip_Out);
            eventSource->SendEvent(&WeapEquip_OutMoving);
        }
    }
    static void OnEquipAnimSkipped(RE::ActorHandle a_actorHandle)
    {
        auto actor = a_actorHandle.get().get();
        if (!actor || actor->IsDisabled() || actor->IsDead()) return;

        int delayMS = 33;
        bool skip3D = false;
        actor->GetGraphVariableInt("LoadBoundObjectDelay", delayMS);
        actor->GetGraphVariableBool("Skip3DLoading", skip3D);
        const int minDelayMS = static_cast<int>(std::ceil(*g_deltaTimeRealTime * 1069.f));
        delayMS = std::max(delayMS, minDelayMS);
        const float delay = static_cast<float>(delayMS) / 1000.f;

        if (!skip3D) {
            AsyncUtil::TaskManager::GetSingleton().AddDelayedTask(delay, [a_actorHandle]() {
                SendEquipEvents(a_actorHandle);
            });
        }
    }
}

void CharacterHook::Update(RE::PlayerCharacter* a_this, const float a_delta)
{
    AsyncUtil::TaskManager::GetSingleton().ProcessDelayedTasks();
    _Update(a_this, a_delta);
}
void CharacterHook::CharacterOnItemEquipped(RE::Character* a_this, bool a_playAnim)
{
    switch (GetEquipMode(a_this, a_playAnim))
    {
    case EquipMode::Skip: {
        _CharacterOnItemEquipped(a_this, false);
        OnEquipAnimSkipped(a_this->GetHandle());
        break;
    }

    case EquipMode::InstantAnim: {
        _CharacterOnItemEquipped(a_this, a_playAnim);
        break;
    }

    default:
        _CharacterOnItemEquipped(a_this, a_playAnim);
        break;
    }
}
void CharacterHook::PlayerCharacterOnItemEquipped(RE::PlayerCharacter* a_this, bool a_playAnim)
{
    switch (GetEquipMode(a_this, a_playAnim))
    {
    case EquipMode::Skip: {
        _PlayerCharacterOnItemEquipped(a_this, false);
        OnEquipAnimSkipped(a_this->GetHandle());
        break;
    }

    case EquipMode::InstantAnim:
    {
        _PlayerCharacterOnItemEquipped(a_this, a_playAnim);
        break;
    }

    default:
        _PlayerCharacterOnItemEquipped(a_this, a_playAnim);
        break;
    }
}

void hkbClipGeneratorHook::Activate(RE::hkbClipGenerator* a_this, const RE::hkbContext& a_context)
{
    _Activate(a_this, a_context);

    if (!a_this)
        return;

    auto const* player = RE::PlayerCharacter::GetSingleton();
    if (GetActorFromContext(a_context) != player)
        return;

    if (const std::string_view name{a_this->animationName.c_str()}; !IsEquipClip(name))
        return;

    bool instantAnim = false;
    player->GetGraphVariableBool("InstantEquipAnim", instantAnim);
    if (!instantAnim)
        return;

    g_pendingClips.push_back(a_this);
}
void hkbClipGeneratorHook::Update(RE::hkbClipGenerator* a_this, const RE::hkbContext& a_context, float a_timestep)
{
    if (a_this)
    {
        for (auto const* clip : g_suppressedClips)
        {
            if (clip == a_this)
            {
                if (a_this->atEnd)
                    return;

                float duration = 2.0f;
                if (a_this->binding && a_this->binding->animation)
                    duration = a_this->binding->animation->duration;

                a_this->mode = RE::hkbClipGenerator::PlaybackMode::kModeSinglePlay;
                _Update(a_this, a_context, duration + 0.01f);
                a_this->atEnd = true;
                return;
            }
        }

        if (auto it = std::ranges::find(g_pendingClips, a_this); it != g_pendingClips.end())
        {
            g_pendingClips.erase(it);

            float duration = 2.0f;
            if (a_this->binding && a_this->binding->animation)
                duration = a_this->binding->animation->duration;

            a_this->mode = RE::hkbClipGenerator::PlaybackMode::kModeSinglePlay;
            _Update(a_this, a_context, duration + 0.01f);
            a_this->atEnd = true;

            g_suppressedClips.push_back(a_this);
            return;
        }
    }

    _Update(a_this, a_context, a_timestep);
}
void hkbClipGeneratorHook::Deactivate(RE::hkbClipGenerator* a_this, const RE::hkbContext& a_context)
{
    if (auto it = std::ranges::find(g_pendingClips, a_this); it != g_pendingClips.end())
        g_pendingClips.erase(it);

    if (auto it2 = std::ranges::find(g_suppressedClips, a_this); it2 != g_suppressedClips.end())
        g_suppressedClips.erase(it2);

    if (!a_this)
    {
        _Deactivate(a_this, a_context);
        return;
    }

    _Deactivate(a_this, a_context);
}
void hkbClipGeneratorHook::ResetState()
{
    g_pendingClips.clear();
    g_suppressedClips.clear();
}