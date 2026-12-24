#include "game/progress.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <windows.h>

#include "game/crypto.h"
#include "game/game.h"
#include "xt/core/log.h"
#include "xt/unreal/engine.h"
#include "xt/unreal/reflect.h"

namespace tdah::progress
{
    namespace
    {
        uint64_t KeyOf(const std::string& name)
        {
            return std::hash<std::string>{}(name) | 1;
        }

        bool Switch(const std::string& map)
        {
            // Behind anything else the switch waits forever, on a black screen.
            if (!game::Playing() && !game::OnMothership())
                return false;
            const std::wstring name(map.begin(), map.end());
            const auto size = static_cast<int32_t>(name.size() + 1);
            const ue::FString text{name.c_str(), size, size};
            return game::Return<bool>(game::Defaults("BFGGameFlowState_LevelSwitch"), "StartLevelSwitch", [&](game::Params& params) {
                return params.Set("_pGameInstance", game::Instance()) && params.Set("_strLevelName", text);
            }).value_or(false);
        }

        // The first mission's title is the only one in capitals. Other alphabets are left alone.
        std::string Calm(std::string title)
        {
            const auto upper = [](char c) { return c >= 'A' && c <= 'Z'; };
            const auto lower = [](char c) { return c >= 'a' && c <= 'z'; };
            if (std::ranges::any_of(title, [&](char c) { return lower(c) || (c & 0x80); }))
                return title;
            for (size_t i = 1; i < title.size(); ++i)
                if (upper(title[i]) && title[i - 1] != ' ')
                    title[i] = static_cast<char>(title[i] + ('a' - 'A'));
            return title;
        }

        enum class Order : uint8_t
        {
            First = 2,
            Again = 3,
            Roam = 4,
        };

        // What the map on the mothership leaves for the area to find once it's loaded.
        bool Leave(Order order, const std::string& mission, const Area& area)
        {
            const auto session = crypto::Session();
            const auto last = reflect::Offset("BFGGameSession", "m_pVariableMessageServer");
            const auto name = [](const std::string& path) { return path.empty() ? std::optional(ue::FName{}) : game::MakeName(std::wstring(path.begin(), path.end())); };
            const auto quest = name(mission);
            const auto world = name(std::format("/Game/Maps/Worlds/{0}/{0}_Main.{0}_Main", area.map));
            if (!session || !last || !quest || !world || (!game::Playing() && !game::OnMothership()))
                return false;
            // These have no property of their own and sit right after the last one that does.
            const auto directive = reinterpret_cast<uint8_t*>(session) + *last + 8;
            const auto paths = reinterpret_cast<ue::FSoftObjectPtr*>(directive + 8);
            if (*directive > static_cast<uint8_t>(Order::Roam))
            {
                log::Warn("the game session isn't laid out as expected, {} where an order goes", *directive);
                return false;
            }
            *directive = static_cast<uint8_t>(order);
            for (int i = 0; i < 2; ++i)
            {
                paths[i].index = -1;
                paths[i].serial = 0;
                paths[i].tag = 0;
            }
            paths[0].asset = *quest;
            paths[1].asset = order == Order::Roam ? *world : ue::FName{};
            return Switch(std::string(area.map) + "_Main");
        }

        struct Rating
        {
            bool finished = false;
            int optional = 0;
            int done = 0;
        };

        using Guid = std::array<int32_t, 4>;

        // By the id of the mission's graph. Holds every mission the player has begun.
        std::map<Guid, Rating> Ratings()
        {
            struct Objective
            {
                ue::FName name;
                bool done;
                int32_t next;
                int32_t index;
            };
            struct Element
            {
                Guid guid;
                uint8_t rating[0xF8];
                int32_t next;
                int32_t index;
            };
            static_assert(sizeof(Element) == 0x110);
            std::map<Guid, Rating> ratings;
            const auto quests = Quests();
            const auto at = reflect::Offset("BFGQuest_Manager", "m_aQuestCompletionRating");
            if (!quests || !at)
                return ratings;
            constexpr size_t Best = 0x58, Objectives = 8;
            for (const auto& element : ue::LiveElements<Element>(quests, static_cast<size_t>(*at)))
            {
                Rating rating;
                rating.finished = ue::Read<bool>(element.rating, Best);
                for (const auto& objective : ue::LiveElements<Objective>(element.rating, Best + Objectives))
                {
                    ++rating.optional;
                    rating.done += objective.done;
                }
                ratings[element.guid] = rating;
            }
            return ratings;
        }

        // Mission 13_5 comes between 13 and 14.
        double NumberOf(const std::string& className)
        {
            if (!className.starts_with("MM") || className.size() < 5)
                return 0;
            const double whole = std::atoi(className.substr(2, 2).c_str());
            return className.substr(4).starts_with("_5_") ? whole + 0.5 : whole;
        }

        const Area* AreaOf(const std::string& group)
        {
            for (const auto& area : Areas())
                if (group.find(std::string("_") + (std::string_view(area.map) == "Capitol" ? "CapitolCity" : area.map) + "_") != std::string::npos)
                    return &area;
            return nullptr;
        }

        ue::UObject* Unlocks()
        {
            return game::Follow(crypto::State(), "BFGPlayerState", "m_pUnlocks");
        }

        bool Ask(ue::UObject* object, const char* function, const char* parameter, const ue::FName& tag)
        {
            return object && game::Return<bool>(object, function, [&](game::Params& params) { return params.Set(parameter, tag); }).value_or(false);
        }

        struct Gear
        {
            std::string name;
            // The game's own icon for it, for the upgrades that have none themselves.
            const char* icon;
        };

        // What a tag like Weapon.Zap-O-Matic.IridiumArcSplitter belongs to.
        Gear GearOf(const std::string& tag)
        {
            static const std::map<std::string, Gear> gear{{"Skill.Shield", {"Shield", "Shield"}}, {"Skill.Dash", {"Jetpack", "Weapon_Jetpack01"}},
                {"Ability.CortextScan", {"Cortex Scan", "Psy_Scan01"}}, {"Ability.Psychokinesis", {"Psychokinesis", "Psy_PK01"}},
                {"Ability.ExtractBrain", {"Extract Brain", "Psy_Extract01"}}, {"Skill.UFOShield", {"Saucer Shield", "Shield"}},
                {"Ability.UFO.EMP", {"Repulse-O-Beam", "ECM01"}}, {"Weapon.DeathRay", {"Death Ray", "Weapon_DeathRay01"}},
                {"Weapon.AnalProbe", {"Anal Probe", "Weapon_AnalProbe01"}}, {"Weapon.DisintegratorRay", {"Disintegrator Ray", "Weapon_Desintegration01"}},
                {"Weapon.IonDetonator", {"Ion Detonator", "Weapon_IonDetonator01"}}, {"Weapon.SonicBoom", {"Sonic Boom", "Weapon_SonicBoom01"}},
                {"Weapon.QuantumDeconstructor", {"Quantum Deconstructor", "Weapon_Quantum01"}}, {"Weapon.Zap-O-Matic", {"Zap-O-Matic", "Weapon_ZapOMatic01"}}};
            const auto base = tag.substr(0, tag.rfind('.'));
            const auto found = gear.find(base);
            return found == gear.end() ? Gear{game::Words(base.substr(base.rfind('.') + 1)), nullptr} : found->second;
        }
    }

    const std::vector<Area>& Areas()
    {
        static const std::vector<Area> areas{{"Turnipseed Farm", "TurnipseedFarm"}, {"Rockwell", "Rockwell"}, {"Santa Modesta", "SantaModesta"},
            {"Area 42", "Area42"}, {"Union Town", "UnionTown"}, {"Capitol City", "Capitol"}};
        return areas;
    }

    const Area* Here()
    {
        const auto world = engine::World();
        const auto name = world ? engine::Name(world) : std::string{};
        for (const auto& area : Areas())
            if (name.starts_with(area.map))
                return &area;
        return nullptr;
    }

    bool Go(const Area& area)
    {
        return Leave(Order::Roam, {}, area);
    }

    bool GoMothership()
    {
        return game::Playing() && Quests() && game::Call(Quests(), "GotoMotherShip");
    }

    ue::UObject* Quests()
    {
        const auto managers = game::Assets("BFGQuest_Manager");
        return managers.empty() ? nullptr : managers.back();
    }

    ue::UObject* BrushOf(const ue::UObject* object, std::string_view className, std::string_view property)
    {
        const auto at = reflect::NestedOffset(className, {property, "ResourceObject"});
        return object && at ? ue::Read<ue::UObject*>(object, static_cast<size_t>(*at)) : nullptr;
    }

    std::string TextOf(const ue::UObject* object, std::string_view className, std::string_view property)
    {
        const auto text = game::Read<ue::FText>(object, className, property);
        return text ? game::TextString(*text) : std::string{};
    }

    std::vector<Mission> Missions()
    {
        struct Fixed
        {
            Mission mission;
            Guid guid{};
        };
        // Names and pictures never change, and every text read leaves a few bytes behind.
        static std::map<double, Fixed> known;
        for (const auto group : game::Assets("BFGMissionGroup"))
        {
            const auto area = AreaOf(engine::Name(group) + "_");
            for (const auto type : game::List<ue::UObject*>(group, "BFGMissionGroup", "m_aQuestClasses"))
            {
                const auto className = type ? engine::Name(type) : std::string{};
                const auto number = NumberOf(className);
                if (!area || number < 1 || known.contains(number))
                    continue;
                const auto defaults = ue::Read<ue::UObject*>(type, xt::unreal::off::ClassDefaultObject);
                Fixed fixed;
                const auto graph = game::Follow(defaults, "BFGGenericGraphOwner", "m_pGraphInstance");
                fixed.guid = game::Read<Guid>(graph, "BFGQuestGraph", "m_guid").value_or(Guid{});
                auto& mission = fixed.mission;
                mission.key = KeyOf(className);
                mission.area = area;
                mission.path = engine::Name(ue::OuterOf(type)) + "." + className;
                mission.number = number;
                // The quest only has a working title. The player sees the one on its loading screen.
                const auto screen = game::Read<ue::FSoftObjectPtr>(defaults, "BFGQuest", "m_spLoadingscreenInfo");
                mission.name = TextOf(screen ? game::Load(engine::Name(screen->asset)) : nullptr, "BFGLoadingScreenInfo", "m_strTitle");
                mission.name = Calm(std::move(mission.name));
                if (mission.name.empty())
                    mission.name = game::Words(className.substr(className.find('_') + 1));
                mission.about = TextOf(defaults, "BFGQuest", "m_oMissionSelectionDescription");
                mission.picture = BrushOf(defaults, "BFGQuest", "m_oMissionSelectionImage");
                known.emplace(number, std::move(fixed));
            }
        }
        const auto ratings = Ratings();
        std::vector<Mission> missions;
        bool before = true;
        for (const auto& [number, fixed] : known)
        {
            auto mission = fixed.mission;
            if (const auto rating = ratings.find(fixed.guid); rating != ratings.end())
            {
                mission.finished = rating->second.finished;
                mission.optional = rating->second.optional;
                mission.optionalDone = rating->second.done;
            }
            mission.open = mission.finished || before;
            if (number != 13.5)
                before = mission.finished;
            missions.push_back(std::move(mission));
        }
        return missions;
    }

    bool Start(const Mission& mission)
    {
        return mission.area && Leave(mission.finished ? Order::Again : Order::First, mission.path, *mission.area);
    }

    std::string Objective()
    {
        const auto text = game::Return<ue::FString>(Quests(), "GetMainQuestText");
        return text ? game::Utf8(*text) : std::string{};
    }

    namespace
    {
        ULONGLONG watching = 0;
        engine::Weak ending;
    }

    void Skip(std::string_view shortcut)
    {
        watching = GetTickCount64() + 60'000;
        game::Call(Quests(), shortcut);
    }

    void Untangle()
    {
        const auto end = ending.Get();
        if (!end && GetTickCount64() > watching)
            return;
        const auto flow = game::Follow(game::Instance(), "BFGGameInstance", "m_pGameFlowStateManager");
        const auto screens = game::List<ue::UObject*>(flow, "BFGGameFlowStateManager", "m_aspStateList");
        if (screens.empty())
            return;
        const auto is = [](ue::UObject* screen, std::string_view name) {
            const auto type = engine::FindClass(name);
            return screen && type && engine::IsA(screen, type);
        };
        const auto tutorial = std::ranges::find_if(screens, [&](auto screen) { return is(screen, "BFGGameFlowState_PausedTutorial"); });
        // The game only clears the screen on top, so an ending over a tutorial waits for it forever.
        if (!end && tutorial != screens.begin() && tutorial != screens.end() && is(screens.back(), "BFGGameFlowState_GameplayEndSequence"))
        {
            log::Info("a tutorial is under the mission's ending, closing it");
            ending = engine::MakeWeak(screens.back());
            const auto below = *std::prev(tutorial);
            game::Call(flow, "ForceLeaveStatesUntil", [below](game::Params& params) { return params.Set("_pState", below); });
        }
        else if (end && tutorial == screens.end() && !is(screens.back(), "BFGGameFlowState_GameplayEndSequence"))
        {
            game::Call(flow, "AddStateToStack", [end](game::Params& params) { return params.Set("_pState", end) && params.Set("_bKeepCurrent", true); });
            ending = {};
        }
    }

    int FinishOptionals()
    {
        struct Element
        {
            Guid guid;
            ue::UObject* quest;
            int32_t next;
            int32_t index;
        };
        static_assert(sizeof(Element) == 0x20);
        constexpr uint8_t Finishing = 2;
        const auto quests = Quests();
        const auto at = reflect::Offset("BFGQuest_Manager", "m_aQuests");
        // The game's own mark for a quest it has to finish sits right after this one and has no property.
        const auto before = reflect::Offset("BFGQuest", "m_pChallenge");
        if (!quests || !at || !before)
            return 0;
        std::vector<uint8_t*> open;
        for (const auto& element : ue::LiveElements<Element>(quests, static_cast<size_t>(*at)))
            if (element.quest)
                if (const auto mark = reinterpret_cast<uint8_t*>(element.quest) + *before + 8; *mark != Finishing)
                    open.push_back(mark);
        game::Call(quests, "CheatCompleteAdditionalObjective");
        int done = 0;
        for (const auto mark : open)
        {
            if (*mark != Finishing)
                continue;
            const auto quest = reinterpret_cast<ue::UObject*>(mark - *before - 8);
            const auto source = game::Follow(quest, "BFGSubQuest", "m_pParentSourceElement");
            // The mission's hidden helpers get marked too, and they have to keep running.
            if (game::Read<bool>(source, "BFGQuest_Element", "m_bIsCountingForCompletion").value_or(false))
                ++done;
            else
                *mark = 0;
        }
        return done;
    }

    std::vector<Upgrade> Upgrades()
    {
        struct Fixed
        {
            Upgrade upgrade;
            std::vector<ue::FName> needs;
            ue::FName shop{};
        };
        static std::vector<Fixed> known;
        const auto state = crypto::State();
        const auto upgrades = game::Follow(state, "BFGPlayerState", "m_pUpgrades");
        const auto unlocks = Unlocks();
        if (!upgrades || !unlocks)
            return {};
        if (known.empty())
        {
            const auto table = game::Follow(state, "BFGPlayerState", "m_pUpgradesTable");
            const auto type = game::Follow(table, "DataTable", "RowStruct");
            const auto at = [type](const char* field) { return type ? static_cast<size_t>(reflect::FieldOffset(type, field).value_or(0)) : 0; };
            const auto tagAt = at("m_oUpgradeTag"), needsAt = at("m_oPrerequisiteTags"), costAt = at("m_iCost"), dataAt = at("m_pDataAssets"),
                       shopAt = at("m_oUpgradeShopTag");
            if (!tagAt || !needsAt || !costAt || !dataAt || !shopAt)
                return {};
            for (const auto& row : game::TableRows(table))
            {
                const auto data = ue::Read<ue::UObject*>(row.data, dataAt);
                const auto tag = ue::Read<ue::FName>(row.data, tagAt);
                if (!data)
                    continue;
                Fixed fixed;
                auto& upgrade = fixed.upgrade;
                const auto name = engine::Name(tag);
                upgrade.key = KeyOf(name);
                upgrade.tag = tag;
                const auto gear = GearOf(name);
                upgrade.gear = gear.name;
                upgrade.name = TextOf(data, "BFGDataAssetPoxLabUpgrade", "m_strUpgradeName");
                upgrade.about = TextOf(data, "BFGDataAssetPoxLabUpgrade", "m_strUpgradeDescription");
                upgrade.saucer = game::Read<uint8_t>(data, "BFGDataAssetPoxLabUpgrade", "m_eType").value_or(0) == 1;
                upgrade.picture = BrushOf(data, "BFGDataAssetPoxLabUpgrade", "m_iconSprite");
                if (!upgrade.picture && gear.icon)
                {
                    const auto icon = std::format("Tex2D_IconLarge_{}_png", gear.icon);
                    upgrade.picture = game::Load("/Game/UI/Textures/basic/Frames/" + icon + "." + icon);
                }
                upgrade.cost = ue::Read<int32_t>(row.data, costAt);
                // A tag container starts with its list of tags.
                if (const auto needs = ue::Read<ue::TArray<ue::FName>>(row.data, needsAt); needs.Data && needs.Num > 0)
                    fixed.needs.assign(needs.Data, needs.Data + needs.Num);
                fixed.shop = ue::Read<ue::FName>(row.data, shopAt);
                known.push_back(std::move(fixed));
            }
        }
        const auto same = [](const ue::FName& a, const ue::FName& b) { return a.ComparisonIndex == b.ComparisonIndex && a.Number == b.Number; };
        std::vector<Upgrade> list;
        for (const auto& fixed : known)
        {
            auto upgrade = fixed.upgrade;
            upgrade.owned = Ask(upgrades, "IsUpgraded", "_rUpgradeTag", upgrade.tag);
            for (const auto& need : fixed.needs)
                if (!Ask(unlocks, "IsUnlockedTagExact", "_tag", need))
                {
                    if (same(need, fixed.shop))
                    {
                        upgrade.hidden = true;
                        continue;
                    }
                    const auto other = std::ranges::find_if(known, [&](const Fixed& one) { return same(one.upgrade.tag, need); });
                    upgrade.needs = other == known.end() ? upgrade.gear : other->upgrade.name;
                }
            list.push_back(std::move(upgrade));
        }
        for (size_t i = 0; i < list.size(); ++i)
            for (const auto& need : known[i].needs)
                for (auto& other : list)
                    if (list[i].owned && same(other.tag, need))
                        other.under = list[i].name;
        return list;
    }

    bool Buy(const Upgrade& upgrade)
    {
        return Ask(game::Follow(crypto::State(), "BFGPlayerState", "m_pUpgrades"), "TryUpgrade", "_rUpgradeTag", upgrade.tag);
    }

    bool Sell(const Upgrade& upgrade)
    {
        const auto unlocks = Unlocks();
        if (!unlocks || !upgrade.owned)
            return false;
        game::Call(unlocks, "LockRemoveTag", [&](game::Params& params) { return params.Set("_tag", upgrade.tag) && params.Set("_bIsPermanent", true); });
        if (Ask(game::Follow(crypto::State(), "BFGPlayerState", "m_pUpgrades"), "IsUpgraded", "_rUpgradeTag", upgrade.tag))
            return false;
        return crypto::AddDna(upgrade.cost);
    }
}
