#include "pages/pages.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "game/crypto.h"
#include "game/pictures.h"
#include "game/progress.h"
#include "pages/common.h"

namespace tdah::pages
{
    namespace
    {
        constexpr const char* Jetpack = "BFGDataAsset_JetpackParams";
        constexpr const char* Walking = "BFGActorComponent_PlayerCharacterMovement";
        constexpr const char* Holobob = "BFGMentalAbility_Holobob";
        constexpr const char* Ability = "BFGMentalAbilityBase";
        constexpr const char* Throwing = "BFGMentalAbility_Psychokinesis";

        // One of the numbers of Crypto's shield, in percent of the game's own.
        Slider* ShieldSlider(const char* id, const char* label, const char* help, const char* property, float least, float most, float step)
        {
            auto* row = catalog::Make<Slider>(id, label, help, least, most, step, 100.0f, "%");
            Lock(*row);
            row->tick = [row, property] {
                const auto stat = crypto::Stat(crypto::Body(), "m_pShieldStat");
                const auto offset = reflect::Offset("BFGActorStat_Float", property);
                if (stat && offset)
                    track::Write<float>(row, stat, *offset, track::Original<float>(row, stat, *offset) * row->Value() / 100);
            };
            return row;
        }

        Button* RefillShield()
        {
            auto* row = JobButton("crypto.survival.refill", "Refill Shield", "To full right now", [] {
                PostJob([] {
                    const auto stat = crypto::Stat(game::Pawn(), "m_pShieldStat");
                    if (!stat)
                        return Alert(L"You don't have a shield yet");
                    if (crypto::Value(stat).value_or(0) >= crypto::Value(stat, "m_fMaxValue").value_or(0))
                        return Alert(L"Already full");
                    if (!crypto::Fill(stat))
                        return Alert(L"Not in this game version. Check for an update");
                    Tell(L"Shield full");
                });
            });
            Lock(*row);
            row->read = []() -> std::string {
                const auto stat = crypto::Stat(game::Pawn(), "m_pShieldStat");
                const auto most = crypto::Value(stat, "m_fMaxValue");
                return most && *most > 0 ? std::format("{:.0f}%", crypto::Value(stat).value_or(0) / *most * 100) : std::string{};
            };
            return row;
        }

        // The game writes its own jump speed back every frame, so the jump gets its push as he leaves the ground.
        Slider* JumpHeight()
        {
            auto* row = catalog::Make<Slider>("crypto.movement.jump", "Jump Height", "Without the jetpack", 100.0f, 1000.0f, 50.0f, 100.0f, "%");
            Lock(*row);
            row->tick = [row, grounded = false]() mutable {
                // Engine.EMovementMode.
                enum : uint8_t
                {
                    Walking = 1,
                    Falling = 3,
                };
                const auto moves = game::Follow(game::Pawn(), "Character", "CharacterMovement");
                const auto mode = game::Read<uint8_t>(moves, "CharacterMovementComponent", "MovementMode");
                const auto speed = game::Read<float>(moves, "CharacterMovementComponent", "JumpZVelocity");
                const auto velocity = reflect::Offset("MovementComponent", "Velocity");
                if (!mode || !speed || !velocity || crypto::InSaucer())
                    return;
                auto& now = *reinterpret_cast<ue::FVector*>(reinterpret_cast<uint8_t*>(moves) + *velocity);
                // Walking off an edge isn't a jump.
                if (grounded && *mode == Falling && now.Z > *speed * 0.7f)
                    // A normal jump gets a third of its height from holding the button, which a faster one doesn't.
                    now.Z = *speed * std::sqrt(1.5f * row->Value() / 100 - 0.1f);
                grounded = *mode == Walking;
            };
            return row;
        }

        Slider* Size()
        {
            auto* row = catalog::Make<Slider>("crypto.movement.size", "Crypto's Size", "From tiny to towering", 25.0f, 500.0f, 25.0f, 100.0f, "%");
            Lock(*row);
            const auto set = [](float size) {
                const auto body = crypto::Body();
                const auto now = body ? game::Return<ue::FVector>(body, "GetActorScale3D") : std::nullopt;
                if (now && std::abs(now->X - size) > 0.001f)
                    game::Call(body, "SetActorScale3D", [size](game::Params& params) { return params.Set("NewScale3D", ue::FVector{size, size, size}); });
            };
            row->tick = [row, set] { set(row->Value() / 100); };
            row->restore = [set] { set(1); };
            return row;
        }

        // Moves Crypto along the camera with the game's own movement input, so it works on keys and sticks alike.
        Toggle* Fly()
        {
            auto* row = catalog::Make<Toggle>("crypto.movement.fly", "Noclip", "Where you look, through walls");
            auto* speed = catalog::Make<Slider>("crypto.movement.flyspeed", "Noclip Speed", "Metres a second", 5.0f, 100.0f, 5.0f, 25.0f, " m/s");
            row->options.push_back(speed);
            row->saved = false;
            Lock(*row);
            row->block = []() -> std::string { return {}; };
            // Engine.EMovementMode.
            enum : uint8_t
            {
                Falling = 3,
                Flying = 5,
            };
            const auto movement = [] { return game::Follow(crypto::Body(), "Character", "CharacterMovement"); };
            const auto mode = [movement](uint8_t to) {
                game::Call(movement(), "SetMovementMode", [to](game::Params& params) { return params.Set("NewMovementMode", to); });
            };
            const auto solid = [](bool on) {
                game::Call(crypto::Body(), "SetActorEnableCollision", [on](game::Params& params) { return params.Set("bNewActorEnableCollision", on); });
            };
            const auto flying = std::make_shared<bool>(false);
            row->tick = [row, speed, mode, solid, movement, flying] {
                // The saucer already flies, and he isn't outside while he's in it.
                if (crypto::InSaucer() || !game::Pawn())
                    return;
                const auto me = game::Pawn();
                const auto moves = movement();
                const auto way = game::Return<ue::FVector>(me, "GetLastMovementInputVector");
                const auto look = game::Return<ue::FRotator>(me, "GetControlRotation");
                const auto now = game::Read<uint8_t>(moves, "CharacterMovementComponent", "MovementMode");
                const auto velocity = reflect::Offset("MovementComponent", "Velocity");
                const auto braking = reflect::Offset("CharacterMovementComponent", "BrakingDecelerationFlying");
                const auto top = reflect::Offset("CharacterMovementComponent", "MaxFlySpeed");
                if (!way || !look || !now || !velocity || !braking || !top)
                    return;
                if (*now != Flying)
                {
                    mode(Flying);
                    solid(false);
                    *flying = true;
                }
                const float most = speed->Value() * 100;
                track::Write<float>(row, moves, *top, most);
                track::Write<float>(row, moves, *braking, 100000.0f);
                constexpr float Radians = 0.01745329252f;
                const float yaw = look->Yaw * Radians, pitch = look->Pitch * Radians;
                const float ahead = way->X * std::cos(yaw) + way->Y * std::sin(yaw);
                const float aside = way->Y * std::cos(yaw) - way->X * std::sin(yaw);
                const ue::FVector to{(std::cos(yaw) * std::cos(pitch) * ahead - std::sin(yaw) * aside) * most,
                    (std::sin(yaw) * std::cos(pitch) * ahead + std::cos(yaw) * aside) * most, std::sin(pitch) * ahead * most};
                *reinterpret_cast<ue::FVector*>(reinterpret_cast<uint8_t*>(moves) + *velocity) = to;
            };
            row->restore = [mode, solid, flying] {
                if (!std::exchange(*flying, false))
                    return;
                solid(true);
                mode(Falling);
            };
            return row;
        }

        enum OutfitState
        {
            Wearing,
            Owned,
            Missing,
        };

        struct Outfit
        {
            uint64_t key;
            std::string name;
            std::string about;
            std::string how;
            ue::FName tag;
            bool dlc;
            engine::Weak picture;
        };

        // Game thread. The game only keeps these loaded while its own outfit screen is open.
        const std::vector<Outfit>& Outfits()
        {
            static std::vector<Outfit> outfits;
            static std::vector<std::string> paths;
            if (paths.empty())
                for (const auto& asset : game::ShippedUnder(L"/Game/DataAssets"))
                    if (asset.type == "BFGSkinSelectionInfo")
                        paths.push_back(asset.package + "." + asset.name);
            constexpr const char* Info = "BFGSkinSelectionInfo";
            for (; outfits.size() < paths.size();)
            {
                const auto info = game::Load(paths[outfits.size()]);
                Outfit outfit{std::hash<std::string>{}(paths[outfits.size()]) | 1, {}, {}, {}, {}, false, {}};
                if (info)
                {
                    outfit.name = progress::TextOf(info, Info, "m_strTopic");
                    outfit.about = progress::TextOf(info, Info, "m_strDescription");
                    outfit.how = progress::TextOf(info, Info, "m_strUnlockCondition");
                    outfit.tag = game::Read<ue::FName>(info, Info, "m_oSkinTag").value_or(ue::FName{});
                    // EBFGDLCItem, where 1 is none.
                    outfit.dlc = game::Read<uint8_t>(info, Info, "m_DLCToCheck").value_or(1) != 1;
                    outfit.picture = engine::MakeWeak(progress::BrushOf(info, Info, "m_iconSprite"));
                }
                outfits.push_back(std::move(outfit));
            }
            return outfits;
        }

        ue::UObject* Unlocks()
        {
            return game::Follow(crypto::State(), "BFGPlayerState", "m_pUnlocks");
        }

        void Refill(Browser* browser)
        {
            const auto worn = game::Read<ue::FName>(crypto::State(), "BFGPlayerState", "m_oSelectedSkinTag");
            std::vector<xt::browse::Entry> entries;
            for (const auto& outfit : Outfits())
            {
                if (outfit.name.empty())
                    continue;
                xt::browse::Entry entry;
                entry.key = outfit.key;
                entry.texture = pictures::Of(outfit.key, outfit.picture.Get());
                entry.name = outfit.name;
                entry.about = outfit.about == outfit.name ? "" : outfit.about;
                if (!outfit.how.empty())
                    entry.about += (entry.about.empty() ? "" : "\n") + std::string("Unlock: ") + outfit.how;
                entry.category = outfit.dlc ? 1 : 0;
                const bool owned = game::Return<bool>(Unlocks(), "IsUnlockedTagExact", [&](game::Params& params) { return params.Set("_tag", outfit.tag); }).value_or(false);
                const bool on = worn && worn->ComparisonIndex == outfit.tag.ComparisonIndex && worn->Number == outfit.tag.Number;
                entry.state = on ? Wearing : owned ? Owned : Missing;
                entries.push_back(std::move(entry));
            }
            browser->Set(std::move(entries));
        }

        const Outfit* Find(uint64_t key)
        {
            const auto& outfits = Outfits();
            const auto outfit = std::ranges::find(outfits, key, &Outfit::key);
            return outfit == outfits.end() ? nullptr : &*outfit;
        }

        void AddOutfits(catalog::Page& page)
        {
            auto* browser = catalog::Make<Browser>("crypto.outfits.list", "Outfits", "Change without going to Pox");
            browser->categories = {{"Outfits", "mask", "purple"}, {"DLC Outfits", "gift", "amber"}};
            browser->states = {"Wearing", "Owned", "Not Yours Yet"};
            browser->primary.label = "Wear";
            browser->primary.help = "Right where you stand";
            browser->primary.run = [browser](const xt::browse::Entry& entry, int) -> xt::browse::Outcome {
                const auto outfit = Find(entry.key);
                if (!outfit || entry.state == Missing)
                    return {"Unlock it first", true};
                if (entry.state == Wearing)
                    return {"You're wearing it", true};
                // The last one would also hand out the achievement for changing outfits.
                game::Call(crypto::State(), "SetSelectedSkin", [&](game::Params& params) {
                    return params.Set("_oNewSkinTag", outfit->tag) && params.Set("_bIsSkinSelectionMenu", true) && params.Set("_bByUserChanged", false);
                });
                Refill(browser);
                return {"Put on"};
            };
            browser->secondary.label = "Unlock";
            browser->secondary.help = "Without the mission it comes from";
            browser->secondary.confirm = "The outfit stays unlocked in all your saves.";
            browser->secondary.many = true;
            browser->secondary.run = [browser](const xt::browse::Entry& entry, int) -> xt::browse::Outcome {
                const auto outfit = Find(entry.key);
                if (!outfit || entry.state != Missing)
                    return {"You already have it", true};
                game::Call(Unlocks(), "UnlockTag", [&](game::Params& params) { return params.Set("_tag", outfit->tag) && params.Set("_bIsPermanent", true); });
                Refill(browser);
                return {"Unlocked"};
            };
            browser->wait = &NeedsProgress;
            catalog::AddBrowser(page, "Outfits", browser);
            browser->runSecond->block = Also(browser->runSecond->block, [browser]() -> std::string {
                const auto entry = browser->SelectedEntry();
                return !entry ? "" : entry->state != Missing ? "You already have it" : entry->category == 1 ? "It comes with its DLC" : "";
            });
            ticker::WhileMenuOpen([browser, pace = Pace(1000)]() mutable {
                if (browser->Listed() && game::HasProgress() && pace.Due())
                    Refill(browser);
            });
        }
    }

    void AddCrypto()
    {
        auto& page = catalog::AddPage("Player", "alien");
        auto& tab = catalog::AddTab(page, "Survival");
        catalog::Add(tab, "Survival",
            {SwitchToggle("crypto.survival.god", "Invincibility", "You and your saucer take no damage", L"Cheat.Invulnerability"),
                SwitchToggle("crypto.survival.immortal", "Can't Die", "Shields drop, but you never go down", L"Cheat.Immortality"),
                SwitchToggle("crypto.survival.unseen", "Ignored by Enemies", "Nobody notices you or your saucer", L"Cheat.Invisibility")})
            .Look("shield", "rose");
        catalog::Add(tab, "Shield",
            {RefillShield(), ShieldSlider("crypto.survival.shieldrate", "Shield Recharge", "How fast it fills up again", "m_fRegenrationRate", 0, 1000, 50),
                ShieldSlider("crypto.survival.shielddelay", "Shield Delay", "The wait after you're hit", "m_fRegenrationDelay", 0, 200, 10)})
            .Look("heart", "emerald");

        auto& moves = catalog::AddTab(page, "Movement");
        catalog::Add(moves, "Jetpack",
            {HoldToggle("crypto.movement.fuel", "Infinite Jetpack", "Fly, hover and dash without fuel", 0,
                 {{Jetpack, "m_fFuelConsumption"}, {Jetpack, "m_fHoverFuelConsumption"}, {"BFGDataAsset_DashParams", "m_fFuelConsumption"},
                     {"BFGActorComponent_JetpackPilot", "m_fSuprakineticAntigravThrustEnhancerFuelConsumption"},
                     {"BFGActorComponent_JetpackPilot", "m_fSuperchargedSuprakineticsFuelConsumption"}}),
                ScaleSlider("crypto.movement.jetspeed", "Jetpack Speed", "Forward, in every way of flying", 50, 400, 10,
                    {{Jetpack, "m_fTakeOffMaxForwardSpeed"}, {Jetpack, "m_fTakeOffForwardAcceleration"}, {Jetpack, "m_fCruiseMaxForwardSpeed"},
                        {Jetpack, "m_fCruiseForwardAcceleration"}, {Jetpack, "m_fGlideMaxForwardSpeed"}, {Jetpack, "m_fGlideForwardAcceleration"},
                        {Jetpack, "m_fHoverMaxForwardSpeed"}, {Jetpack, "m_fHoverForwardAcceleration"}}),
                ScaleSlider("crypto.movement.climb", "Jetpack Climb", "How fast it takes you up", 50, 400, 10,
                    {{Jetpack, "m_fTakeOffMaxUpSpeed"}, {Jetpack, "m_fTakeOffUpAcceleration"}, {Jetpack, "m_fCruiseMaxUpSpeed"},
                        {Jetpack, "m_fCruiseUpAcceleration"}})})
            .Look("jetpack", "amber");
        catalog::Add(moves, "On Foot",
            {ScaleSlider("crypto.movement.walk", "Move Speed", "On the ground", 50, 400, 10, {{Walking, "MaxWalkSpeed"}, {Walking, "MaxAcceleration"}}),
                ScaleSlider("crypto.movement.skate", "Skate Speed", "Gliding along with your antigrav boots", 50, 400, 10,
                    {{Jetpack, "m_fSkateStartForwardSpeed"}, {Jetpack, "m_fSkateMaxForwardSpeed"}, {Jetpack, "m_fSkateForwardAcceleration"}}),
                JumpHeight(),
                ScaleSlider("crypto.movement.gravity", "Gravity", "Yours alone", 10, 200, 10, {{Walking, "GravityScale"}}), Fly(), Size()})
            .Look("footsteps", "cyan");

        auto& mind = catalog::AddTab(page, "Mind Powers");
        catalog::Add(mind, "Holobob",
            {HoldToggle("crypto.mind.holobob", "Infinite Holobob", "Stay in disguise without reading minds", 0,
                 {{Holobob, "m_fConcentrationDrainPerSecond"}, {Holobob, "m_fConcentrationDrainPerSecond_SuppressionAura"},
                     {Holobob, "m_fConcentrationDrainPerSecond_Disrupted"}}),
                ScaleSlider("crypto.mind.holobobtime", "Holobob Time", "How long a disguise lasts", 50, 1000, 50, {{Holobob, "m_fMaxConcentration"}})})
            .Look("hologram", "purple");
        auto* link = catalog::Make<Slider>("crypto.mind.link", "Mind Link Speed", "Reading, hypnosis and brain extraction", 50.0f, 1000.0f, 50.0f, 100.0f, "%");
        Hold(link, {{Ability, "m_fMentalLinkChannelTime"}}, [](Slider* slider, double original) { return original * 100.0 / slider->Value(); });
        catalog::Add(mind, "All Powers",
            {link,
                ScaleSlider("crypto.mind.range", "Range", "How far your mind reaches", 50, 1000, 50, {{Ability, "m_fMaxRange"}, {Ability, "m_fChannelMaxRange"}}),
                ScaleSlider("crypto.mind.hypnosis", "Hypnosis Time", "How long humans do as they're told", 50, 1000, 50,
                    {{"BFGMentalAbility_Hypnotize", "m_fHypnotizeDuration"}})})
            .Look("brain", "teal");
        catalog::Add(mind, "Psychokinesis",
            {ScaleSlider("crypto.mind.throw", "Throw Strength", "How hard you fling things", 50, 1000, 50,
                 {{Throwing, "m_fPKMinimumForce"}, {Throwing, "m_fPKMaximumForce"}, {Throwing, "m_fSizeCompensationTherapy_ThrowSpeed"},
                     {Throwing, "m_fIntensificationTherapy_ThrowSpeed"}}),
                ScaleSlider("crypto.mind.throwdamage", "Throw Damage", "What a thrown car or cow does", 50, 1000, 50, {{Throwing, "m_fPKDamageAmount"}})})
            .Look("psychic", "blue");
        AddOutfits(page);
    }
}
