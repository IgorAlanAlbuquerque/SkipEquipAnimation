#pragma once

class CharacterHook
{
public:
    static void Hook()
    {
        REL::Relocation<uintptr_t> actorVtbl{ RE::VTABLE_Actor[0] };
        REL::Relocation<uintptr_t> characterVtbl { RE::VTABLE_Character[0] };
        REL::Relocation<uintptr_t> characterVtbl2{ RE::VTABLE_Character[2] };
        REL::Relocation<uintptr_t> playerCharacterVtbl { RE::VTABLE_PlayerCharacter[0] };
        REL::Relocation<uintptr_t> playerCharacterVtbl2{ RE::VTABLE_PlayerCharacter[2] };

        _Update                        = playerCharacterVtbl.write_vfunc(0xAD, Update);
        _CharacterOnItemEquipped       = characterVtbl.write_vfunc(0xB2, CharacterOnItemEquipped);
        _PlayerCharacterOnItemEquipped = playerCharacterVtbl.write_vfunc(0xB2, PlayerCharacterOnItemEquipped);
    }

private:
    static void Update(RE::PlayerCharacter* a_this, const float a_delta);
    static void CharacterOnItemEquipped(RE::Character* a_this, bool a_playAnim);
    static void PlayerCharacterOnItemEquipped(RE::PlayerCharacter* a_this, bool a_playAnim);

    static inline REL::Relocation<decltype(Update)>                        _Update;
    static inline REL::Relocation<decltype(CharacterOnItemEquipped)>       _CharacterOnItemEquipped;
    static inline REL::Relocation<decltype(PlayerCharacterOnItemEquipped)> _PlayerCharacterOnItemEquipped;
};

class hkbClipGeneratorHook
{
public:
    static void Hook()
    {
        REL::Relocation<std::uintptr_t> hkbClipGeneratorVtbl{RE::VTABLE_hkbClipGenerator[0]};

        _Activate =      hkbClipGeneratorVtbl.write_vfunc(0x04, Activate);
        _Update =        hkbClipGeneratorVtbl.write_vfunc(0x05, Update);
        _Deactivate =    hkbClipGeneratorVtbl.write_vfunc(0x07, Deactivate);
    }
    static void ResetState();

private:
    static void Activate(RE::hkbClipGenerator* a_this, const RE::hkbContext &a_context);
    static void Update(RE::hkbClipGenerator* a_this, const RE::hkbContext &a_context, float a_timestep);
    static void Deactivate(RE::hkbClipGenerator* a_this, const RE::hkbContext &a_context);

    static inline REL::Relocation<decltype(Activate)> _Activate;
    static inline REL::Relocation<decltype(Update)> _Update;
    static inline REL::Relocation<decltype(Deactivate)> _Deactivate;
};