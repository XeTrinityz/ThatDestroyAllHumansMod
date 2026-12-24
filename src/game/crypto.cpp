#include "game/crypto.h"

#include <array>
#include <cmath>

#include "game/game.h"
#include "xt/unreal/cvar.h"
#include "xt/unreal/engine.h"
#include "xt/unreal/reflect.h"

namespace tdah::crypto
{
    ue::UObject* State()
    {
        return game::Follow(game::Controller(), "Controller", "PlayerState");
    }

    ue::UObject* Session()
    {
        return game::Follow(game::Instance(), "BFGGameInstance", "m_pGameSession");
    }

    ue::UObject* Cheats()
    {
        return game::HasSave() ? game::Follow(game::Controller(), "BFGPlayerController", "m_pCheatManager") : nullptr;
    }

    ue::UObject* Body()
    {
        const auto bodies = game::ActorsOf("BFGPlayerCharacter");
        return bodies.empty() ? nullptr : bodies.front();
    }

    ue::UObject* Saucer()
    {
        const auto saucers = game::ActorsOf("BFGPlayerUFO");
        return saucers.empty() ? nullptr : saucers.front();
    }

    bool InSaucer()
    {
        const auto type = engine::FindClass("BFGPlayerUFO");
        const auto pawn = game::Pawn();
        return pawn && type && engine::IsA(pawn, type);
    }

    ue::UObject* Stat(ue::UObject* actor, const char* stat)
    {
        for (const auto owner : {"BFGNPCCharacter", "BFGBasicVehicle", "BFGPlayerCharacter", "BFGPlayerUFO"})
            if (const auto type = engine::FindClass(owner); actor && type && engine::IsA(actor, type))
                return game::Follow(game::Follow(actor, owner, "m_pStatsComponent"), "BFGActorComponent_PawnStats", stat);
        return nullptr;
    }

    std::optional<float> Value(ue::UObject* stat, const char* property)
    {
        return game::Read<float>(stat, "BFGActorStat_Float", property);
    }

    bool Fill(ue::UObject* stat)
    {
        const auto most = Value(stat, "m_fMaxValue");
        // While it's on, nothing changes a shield, not even upwards.
        const auto invulnerable = cvar::Find(L"Cheat.Invulnerability");
        const float held = invulnerable ? cvar::Get(invulnerable) : 0;
        if (held)
            cvar::Set(invulnerable, 0);
        game::Call(stat, "SetValue", [&](game::Params& params) {
            return params.Set("_fValue", most.value_or(0)) && params.Set("_bBroadcast", true) && params.Set("_bRegisterChange", true);
        });
        if (held)
            cvar::Set(invulnerable, held);
        return most && Value(stat) == most;
    }

    bool Move(const ue::FVector& to)
    {
        const auto pawn = game::Pawn();
        const auto turned = pawn ? game::Return<ue::FRotator>(pawn, "K2_GetActorRotation") : std::nullopt;
        // The exact spot can be inside something, so it looks a little higher too.
        for (const float up : {100.0f, 250.0f, 500.0f})
            if (turned && game::Return<bool>(pawn, "K2_TeleportTo", [&](game::Params& params) {
                    return params.Set("DestLocation", ue::FVector{to.X, to.Y, to.Z + up}) && params.Set("DestRotation", *turned);
                }).value_or(false))
                return true;
        return false;
    }

    std::optional<ue::FVector> Ahead(float metres)
    {
        const auto at = game::Where(game::Pawn());
        const auto look = game::Return<ue::FRotator>(game::Pawn(), "GetControlRotation");
        if (!at || !look)
            return std::nullopt;
        constexpr float Radians = 0.01745329252f;
        return ue::FVector{at->X + std::cos(look->Yaw * Radians) * metres * 100, at->Y + std::sin(look->Yaw * Radians) * metres * 100, at->Z};
    }

    int Dna()
    {
        return game::Read<int32_t>(State(), "BFGPlayerState", "m_iDNA").value_or(0);
    }

    bool AddDna(int amount)
    {
        const int before = Dna();
        if (Cheats())
            game::Call(Cheats(), "AddDNA", [amount](game::Params& params) { return params.Set("_iAddedAmount", amount); });
        // The mothership has no cheats, only the number itself.
        else if (const auto at = reflect::Offset("BFGPlayerState", "m_iDNA"); at && State())
            *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(State()) + *at) = before + amount;
        return Dna() != before;
    }

    int FillAmmo(bool saucer)
    {
        // ItemValueTypeEnum.
        constexpr std::array<uint8_t, 3> OnFoot{1, 2, 3};
        constexpr std::array<uint8_t, 2> InAir{5, 6};
        int filled = 0;
        const auto fill = [&filled](uint8_t kind) {
            const auto state = State();
            const auto set = [kind](game::Params& params) { return params.Set("_eType", kind); };
            const int now = game::Return<int32_t>(state, "GetAmmunitionByType", set).value_or(0);
            const int most = game::Return<int32_t>(state, "GetMaxAmmunitionByType", set).value_or(0);
            if (now >= most)
                return;
            game::Call(state, "AddAmmunitionByType", [&](game::Params& params) { return set(params) && params.Set("_iAmount", most - now); });
            filled += game::Return<int32_t>(state, "GetAmmunitionByType", set).value_or(0) > now;
        };
        if (saucer)
            for (const auto kind : InAir)
                fill(kind);
        else
            for (const auto kind : OnFoot)
                fill(kind);
        return filled;
    }
}
