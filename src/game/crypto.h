#pragma once

#include <optional>

#include "xt/unreal/ue.h"
#include "tdah.h"

// Crypto, his saucer and what he carries. All on the game thread.
namespace tdah::crypto
{
    ue::UObject* State();
    ue::UObject* Session();
    ue::UObject* Cheats();
    // The body on foot, also while he's in the saucer.
    ue::UObject* Body();
    ue::UObject* Saucer();
    bool InSaucer();

    // A float stat of a pawn, a person or a vehicle, like m_pShieldStat. Null when it has none.
    ue::UObject* Stat(ue::UObject* actor, const char* stat);
    std::optional<float> Value(ue::UObject* stat, const char* property = "m_fValue");
    bool Fill(ue::UObject* stat);

    // Moves whoever the player is right now. False when there's no room.
    bool Move(const ue::FVector& to);
    // Where the player looks, flat on the ground, `metres` ahead.
    std::optional<ue::FVector> Ahead(float metres);

    int Dna();
    bool AddDna(int amount);
    // Tops up every kind the player has. How many kinds got something.
    int FillAmmo(bool saucer);
}
