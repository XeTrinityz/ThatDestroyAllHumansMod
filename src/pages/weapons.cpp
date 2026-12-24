#include "pages/pages.h"

#include "game/crypto.h"
#include "pages/common.h"

namespace tdah::pages
{
    namespace
    {
        constexpr const char* Zap = "BFGWeapon_ZapOMatic";
        constexpr const char* Ray = "BFGWeapon_DisintegratorRay";
        constexpr const char* Ion = "BFGWeapon_IonDetonator";
        constexpr const char* Probe = "BFGWeapon_AnalProbe";

        std::vector<tuning::Source> Each(std::initializer_list<const char*> guns, std::initializer_list<const char*> numbers)
        {
            std::vector<tuning::Source> sources;
            for (const auto gun : guns)
                for (const auto number : numbers)
                    sources.push_back({gun, number});
            return sources;
        }

        Toggle* OneHit()
        {
            auto* row = catalog::Make<Toggle>("weapons.damage.onehit", "One-Hit Kills", "Anything you hurt is done for");
            auto* bosses = catalog::Make<Toggle>("weapons.damage.onehitboss", "Bosses Too", "Can skip parts of a boss fight");
            row->options.push_back(bosses);
            Lock(*row);
            row->tick = [row, bosses, pace = Pace(200)]() mutable {
                if (!pace.Due())
                    return;
                const auto value = reflect::Offset("BFGActorStat_Float", "m_fValue");
                const auto boss = engine::FindClass("BFGNPCCharacterBoss");
                constexpr float Sliver = 0.01f;
                for (const auto kind : {"BFGNPCCharacter", "BFGBasicVehicle"})
                    for (const auto actor : game::ActorsOf(kind))
                    {
                        if (!value || (!bosses->On() && boss && engine::IsA(actor, boss)))
                            continue;
                        if (const auto health = crypto::Stat(actor, "m_pHealthStat"); health && crypto::Value(health).value_or(0) > Sliver)
                            track::Write<float>(row, health, *value, Sliver);
                        if (const auto shield = crypto::Stat(actor, "m_pShieldStat"); shield && crypto::Value(shield).value_or(0) > 0)
                            track::Write<float>(row, shield, *value, 0.0f);
                    }
            };
            return row;
        }
    }

    Button* RefillAmmo(const char* id, const char* label, const char* help, bool saucer)
    {
        auto* row = JobButton(id, label, help, [saucer] {
            PostJob([saucer] {
                const int filled = crypto::FillAmmo(saucer);
                if (!filled)
                    return Alert(L"Already full");
                Tell(filled == 1 ? L"Filled 1 weapon" : std::format(L"Filled {} weapons", filled));
            });
        });
        Lock(*row);
        return row;
    }

    void AddWeapons()
    {
        auto& page = catalog::AddPage("Weapons", "raygun");
        auto& tab = catalog::AddTab(page, "Weapons");
        catalog::Add(tab, "Ammo",
            {SwitchToggle("weapons.ammo.unlimited", "Unlimited Ammo", "On foot and in the saucer", L"Cheat.InfiniteAmmo"),
                HoldToggle("weapons.ammo.zap", "Endless Zap-O-Matic", "It never runs down", 0, {{Zap, "m_fDischargeRate"}}),
                RefillAmmo("weapons.ammo.refill", "Refill Ammo", "Every weapon you carry on foot", false)})
            .Look("ammo", "amber");
        auto* rate = catalog::Make<Slider>("weapons.damage.rate", "Fire Rate", "Disintegrator, Ion Detonator and Probe", 50.0f, 1000.0f, 50.0f, 100.0f, "%");
        Hold(rate, Each({Ray, Ion, Probe}, {"m_fAmmoShotsDelay"}), [](Slider* slider, double original) { return original * 100.0 / slider->Value(); });
        catalog::Add(tab, "Damage",
            {OneHit(), rate,
                ScaleSlider("weapons.damage.range", "Range", "How far your weapons reach on foot", 50, 500, 10,
                    Each({Zap, Ray, Ion, Probe}, {"m_fMaximumRangeAgainstGround", "m_fMaximumRangeAgainstAir", "m_fOptimalRangeAgainstGround",
                                                     "m_fOptimalRangeAgainstAir", "m_fMaximumProjectileTravelDistanceAgainstGround",
                                                     "m_fMaximumProjectileTravelDistanceAgainstAir"}))})
            .Look("flame", "rose");
    }
}
