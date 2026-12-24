#include "pages/pages.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "game/crypto.h"
#include "game/things.h"
#include "pages/common.h"
#include "xt/core/log.h"

namespace tdah::pages
{
    namespace
    {
        ue::UObject* Alerts()
        {
            const auto managers = game::Assets("BFGAlertSystemManager");
            return managers.empty() ? nullptr : managers.back();
        }

        Choice* AlertLevel()
        {
            auto* row = catalog::Make<Choice>("world.alert.level", "Alert Level", "Keeps it there whatever you do",
                std::vector<std::string>{"Up to the Game", "None", "Civilians", "Police", "Military", "Majestic"});
            Lock(*row);
            const auto lock = [](bool on) {
                game::Call(Alerts(), "SetResponseLevelLockedMode", [on](game::Params& params) { return params.Set("_bLocked", on); });
            };
            row->tick = [row, lock] {
                const int wanted = row->Index() - 1;
                const auto now = game::Return<int32_t>(Alerts(), "GetCurrentResponseLevelIndex");
                if (wanted < 0 || !now)
                    return;
                if (*now != wanted)
                {
                    lock(false);
                    game::Call(Alerts(), "SetResponseLevelIndex", [wanted](game::Params& params) { return params.Set("_iIndex", wanted) && params.Set("_bReportPlayerLKP", wanted > 0); });
                }
                if (!game::Return<bool>(Alerts(), "IsResponseLevelLocked").value_or(true))
                    lock(true);
            };
            row->restore = [lock] {
                lock(false);
                game::Call(Alerts(), "Reset");
            };
            return row;
        }

        Toggle* NoReinforcements()
        {
            auto* row = catalog::Make<Toggle>("world.alert.nospawn", "No Reinforcements", "Only who's already around comes for you");
            Lock(*row);
            const auto set = [](bool on) {
                if (const auto alerts = Alerts(); alerts && game::Return<bool>(alerts, "IsSpawningEnabled").value_or(on) != on)
                    game::Call(alerts, "SetSpawningEnabled", [on](game::Params& params) { return params.Set("_bEnabled", on); });
            };
            row->tick = [set, pace = Pace(500)]() mutable {
                if (pace.Due())
                    set(false);
            };
            row->restore = [set] { set(true); };
            return row;
        }

        Button* CallOff()
        {
            auto* row = JobButton("world.alert.calm", "Call Off the Search", "Back to no alert at all", [] {
                PostJob([] {
                    if (!Alerts())
                        return Alert(L"Not in this game version. Check for an update");
                    if (game::Return<int32_t>(Alerts(), "GetCurrentResponseLevelIndex").value_or(0) == 0 &&
                        game::Return<bool>(Alerts(), "IsUndetected").value_or(false))
                        return Alert(L"Nobody is after you");
                    game::Call(Alerts(), "Reset");
                    game::Call(Alerts(), "SetUndetected");
                    Tell(L"They gave up");
                });
            });
            Lock(*row);
            return row;
        }

        Slider* GameSpeed()
        {
            auto* row = catalog::Make<Slider>("world.time.speed", "Game Speed", "The whole world", 10.0f, 300.0f, 10.0f, 100.0f, "%");
            auto* you = catalog::Make<Toggle>("world.time.speedyou", "You Too", "Off keeps Crypto at normal speed", true);
            row->options.push_back(you);
            Lock(*row);
            const auto set = [](float speed) {
                const auto library = game::Defaults("GameplayStatics");
                const auto world = engine::World();
                const auto now = game::Return<float>(library, "GetGlobalTimeDilation",
                    [world](game::Params& params) { return params.Set<ue::UObject*>("WorldContextObject", world); });
                if (now && *now != speed)
                    game::Call(library, "SetGlobalTimeDilation", [&](game::Params& params) {
                        return params.Set<ue::UObject*>("WorldContextObject", world) && params.Set("TimeDilation", speed);
                    });
            };
            row->tick = [row, you, set] {
                const float speed = row->Value() / 100;
                set(speed);
                if (const auto own = reflect::Offset("Actor", "CustomTimeDilation"); own && game::Pawn())
                    track::Write<float>(row, game::Pawn(), *own, you->On() ? 1.0f : 1.0f / speed);
            };
            row->restore = [set] { set(1); };
            return row;
        }

        Slider* OthersSpeed()
        {
            auto* row = catalog::Make<Slider>("world.time.others", "Everyone Else's Speed", "At 0 people and traffic stand still", 0.0f, 200.0f, 10.0f, 100.0f, "%");
            Lock(*row);
            row->tick = [row, pace = Pace(250)]() mutable {
                const auto offset = reflect::Offset("Actor", "CustomTimeDilation");
                // Someone who stands still completely never ends what they were doing.
                constexpr float Still = 0.0001f;
                if (!offset || !pace.Due())
                    return;
                for (const auto kind : {"BFGNPCCharacter", "BFGBasicVehicle"})
                    for (const auto actor : game::ActorsOf(kind))
                        track::Write<float>(row, actor, *offset, std::max(row->Value() / 100, Still));
            };
            return row;
        }

        Button* KillNearby()
        {
            auto* range = catalog::Make<Slider>("world.people.killrange", "Range", "How far around you", 10.0f, 200.0f, 10.0f, 50.0f, " m");
            auto* who = catalog::Make<Choice>("world.people.killwho", "Who", "Who gets it", std::vector<std::string>{"Enemies", "All Humans", "Everything"});
            auto* row = JobButton("world.people.kill", "Destroy Nearby", "Enemies, or all humans", [range, who] {
                PostJob([range, who] {
                    const auto here = game::Where(game::Pawn());
                    const float most = range->Value() * 100;
                    std::vector<const char*> kinds{"BFGNPCCharacterEnemy"};
                    if (who->Index() >= 1)
                        kinds.push_back("BFGNPCCharacterCivilian");
                    if (who->Index() >= 2)
                        kinds.insert(kinds.end(), {"BFGNPCCharacterAnimal", "BFGBasicVehicle"});
                    int killed = 0;
                    for (const auto kind : kinds)
                        for (const auto actor : game::ActorsOf(kind))
                        {
                            const auto at = game::Where(actor);
                            const auto health = crypto::Stat(actor, "m_pHealthStat");
                            if (!here || !at || !health || crypto::Value(health).value_or(0) <= 0 ||
                                std::hypot(at->X - here->X, at->Y - here->Y, at->Z - here->Z) > most)
                                continue;
                            constexpr float Overkill = 1e6f;
                            game::Call(game::Defaults("GameplayStatics"), "ApplyDamage", [&](game::Params& params) {
                                return params.Set("DamagedActor", actor) && params.Set("BaseDamage", Overkill) && params.Set("EventInstigator", game::Controller()) &&
                                       params.Set("DamageCauser", game::Pawn()) &&
                                       params.Set<ue::UObject*>("DamageTypeClass", reinterpret_cast<ue::UObject*>(engine::FindClass("BFGDamageType")));
                            });
                            killed += crypto::Value(health).value_or(0) <= 0;
                        }
                    if (!killed)
                        return Alert(L"Nobody close enough");
                    Tell(std::format(L"Destroyed {}", killed));
                });
            });
            row->options = {range, who};
            Lock(*row);
            return row;
        }

        void AddSpawn(catalog::Page& page)
        {
            auto* browser = catalog::Make<Browser>("world.spawn.list", "Spawn", "People, cows, cars and pickups");
            browser->categories = {{"Enemies", "skull", "rose"}, {"Turrets and Mines", "turret", "rose"}, {"Humans", "users", "emerald"},
                {"Famous Humans", "star", "amber"}, {"Animals", "cow", "amber"}, {"Vehicles", "car", "blue"}, {"Pickups", "ammo", "cyan"},
                {"Things That Explode", "flame", "rose"}};
            std::vector<xt::browse::Entry> entries;
            for (const auto& thing : things::All())
            {
                xt::browse::Entry entry;
                entry.key = thing.key;
                entry.name = thing.name;
                entry.category = static_cast<int>(thing.kind);
                entries.push_back(std::move(entry));
            }
            browser->primary.label = "Spawn";
            browser->primary.help = "In front of you";
            browser->primary.most = 20;
            browser->primary.run = [](const xt::browse::Entry& entry, int count) -> xt::browse::Outcome {
                const auto& all = things::All();
                const auto thing = std::ranges::find(all, entry.key, &things::Thing::key);
                const bool big = thing != all.end() && thing->kind == things::Kind::Vehicle;
                const float step = big ? 700.0f : 200.0f;
                const auto ahead = crypto::Ahead(crypto::InSaucer() ? 30.0f : big ? 12.0f : 6.0f);
                if (thing == all.end() || !ahead)
                    return {"You aren't anywhere right now", true};
                int made = 0;
                for (int i = 0; i < count; ++i)
                {
                    // Rows of five, so a crowd doesn't land in one pile.
                    const ue::FVector at{ahead->X + static_cast<float>(i % 5 - (std::min(count, 5) - 1) / 2) * step, ahead->Y + static_cast<float>(i / 5) * step,
                        ahead->Z + 100};
                    made += things::Spawn(*thing, at) != nullptr;
                }
                log::Info("spawned {} {}", made, thing->package);
                if (!made)
                    return {"The game wouldn't make one", true};
                return {made > 1 ? std::format("Spawned {}", made) : "Spawned"};
            };
            browser->wait = NeedsGame();
            catalog::AddBrowser(page, "Spawn", browser);
            browser->Set(std::move(entries));
        }
    }

    void AddWorld()
    {
        auto& page = catalog::AddPage("World", "globe");
        auto& tab = catalog::AddTab(page, "General");
        catalog::Add(tab, "Alert", {AlertLevel(), NoReinforcements(), CallOff()}).Look("bell", "rose");
        catalog::Add(tab, "Time", {GameSpeed(), OthersSpeed()}).Look("clock", "blue");
        catalog::Add(tab, "Population", {KillNearby()}).Look("users", "emerald");
        AddSpawn(page);
    }
}
