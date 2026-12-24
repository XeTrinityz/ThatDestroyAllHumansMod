#include "pages/pages.h"

#include "game/crypto.h"
#include "pages/common.h"

namespace tdah::pages
{
    namespace
    {
        constexpr const char* Flying = "BFGActorComponent_PlayerUFOMovement";

        Button* Board()
        {
            auto* row = JobButton("saucer.ship.board", "Enter or Leave", "Anywhere, without a landing site", [] {
                PostJob([] {
                    const auto cheats = crypto::Cheats();
                    const bool inside = crypto::InSaucer();
                    if (!cheats || !game::Call(cheats, "ToggleSaucer"))
                        return Alert(L"Not in this game version. Check for an update");
                    Tell(inside ? L"Beaming down" : L"Beaming up");
                });
            });
            Lock(*row);
            row->read = []() -> std::string { return crypto::InSaucer() ? "In the saucer" : "On foot"; };
            return row;
        }

        Button* RepairShield()
        {
            auto* row = JobButton("saucer.ship.repair", "Repair Saucer", "Its shield, to full", [] {
                PostJob([] {
                    const auto stat = crypto::Stat(crypto::Saucer(), "m_pShieldStat");
                    if (!stat)
                        return Alert(L"There's no saucer here");
                    if (crypto::Value(stat).value_or(0) >= crypto::Value(stat, "m_fMaxValue").value_or(0))
                        return Alert(L"Already full");
                    crypto::Fill(stat);
                    Tell(L"Good as new");
                });
            });
            Lock(*row);
            row->read = []() -> std::string {
                const auto stat = crypto::Stat(crypto::Saucer(), "m_pShieldStat");
                const auto most = crypto::Value(stat, "m_fMaxValue");
                return most && *most > 0 ? std::format("{:.0f}%", crypto::Value(stat).value_or(0) / *most * 100) : std::string{};
            };
            return row;
        }

        // The saucer's shield never comes back on its own in the game.
        Slider* SelfRepair()
        {
            auto* row = catalog::Make<Slider>("saucer.ship.selfrepair", "Self Repair", "Shield it wins back each second", 0.0f, 20.0f, 1.0f, 0.0f, "");
            Lock(*row);
            row->text = [](float value) { return value <= 0 ? std::string("Off") : std::format("{:.0f} a second", value); };
            row->tick = [row] {
                const auto stat = crypto::Stat(crypto::Saucer(), "m_pShieldStat");
                if (const auto rate = reflect::Offset("BFGActorStat_Float", "m_fRegenrationRate"); stat && rate)
                    track::Write<float>(row, stat, *rate, row->Value());
            };
            return row;
        }
    }

    Button* RefillAmmo(const char* id, const char* label, const char* help, bool saucer);

    void AddSaucer()
    {
        auto& page = catalog::AddPage("Saucer", "saucer");
        auto& tab = catalog::AddTab(page, "General");
        catalog::Add(tab, "Ship", {Board(), RepairShield(), SelfRepair()}).Look("saucer", "teal");
        catalog::Add(tab, "Flight",
            {ScaleSlider("saucer.flight.speed", "Speed", "Every way but up", 50, 500, 10, {{Flying, "m_fLateralMaxSpeed"}, {Flying, "m_fLateralMaxAcceleration"}}),
                ScaleSlider("saucer.flight.climb", "Climb Speed", "Up and down", 50, 500, 10, {{Flying, "m_fVerticalMaxSpeed"}, {Flying, "m_fVerticalMaxAcceleration"}}),
                ScaleSlider("saucer.flight.ceiling", "Highest Point", "How far up the game lets you go", 100, 500, 10, {{Flying, "m_fMaxHeight"}}),
                ScaleSlider("saucer.flight.floor", "Lowest Point", "How close to the ground you can get", 20, 100, 5, {{Flying, "m_fMinHeight"}})})
            .Look("gauge", "cyan");
        catalog::Add(tab, "Weapons",
            {HoldToggle("saucer.weapons.deathray", "Infinite Death Ray", "It never overheats", 0, {{"BFGWeapon_UFO_DeathRay", "m_fDischargeRate"}}),
                RefillAmmo("saucer.weapons.refill", "Refill Saucer Ammo", "Sonic Boom and Quantum Deconstructor", true)})
            .Look("flame", "rose");
    }
}
