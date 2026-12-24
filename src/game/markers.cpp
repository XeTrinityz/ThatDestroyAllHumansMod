#include "game/markers.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <mutex>
#include <numbers>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <windows.h>

#include <imgui.h>

#include "xt/unreal/engine.h"
#include "xt/unreal/reflect.h"
#include "game/game.h"
#include "game/crypto.h"
#include "game/progress.h"
#include "game/things.h"
#include "xt/core/log.h"
#include "xt/features/feature.h"
#include "xt/ui/markers.h"

namespace tdah::markers
{
    namespace
    {
        constexpr const char* Name = "world";
        // Who's in the area changes slower than where they are.
        constexpr ULONGLONG SearchStep = 500;
        constexpr ULONGLONG DrawStep = 30;

        struct Type
        {
            const char* className;
            ImU32 colour;
            const char* glyph;
        };
        constexpr std::array<Type, Kinds> Types{{
            {"BP_Proxy_Collect_Probe_C", IM_COL32(94, 234, 212, 255), "probe"},
            {"BFGNPCCharacterEnemy", IM_COL32(255, 92, 122, 255), "skull"},
            {"BFGNPCCharacterCivilian", IM_COL32(110, 231, 150, 255), "user"},
            {"BFGNPCCharacterAnimal", IM_COL32(200, 160, 120, 255), "cow"},
            {"BFGBasicVehicle", IM_COL32(120, 160, 255, 255), "car"},
            {"BFGItemValuePack", IM_COL32(255, 196, 84, 255), "ammo"},
            {"BFGChallengeStartingPoint", IM_COL32(200, 120, 255, 255), "trophy"},
            {"BFGUFOLandingSite", IM_COL32(93, 217, 255, 255), "saucer"},
        }};
        // A pickup too, but the one players look for.
        constexpr Type BrainStem{"", IM_COL32(255, 150, 200, 255), "brain"};

        struct Point
        {
            engine::Weak actor;
            Kind kind;
            ue::FVector at;
            std::string label;
            std::string detail;
            const Type* look;
        };

        struct View
        {
            ue::FVector location;
            ue::FRotator rotation;
            float fov = 90;
        };

        std::array<Rows, Kinds> rows{};

        // Game thread.
        std::vector<Point> points;
        ULONGLONG searchedAt = 0;
        engine::Weak searchedWorld;
        ULONGLONG drawnAt = 0;

        std::mutex lock;
        engine::Weak camera;
        int32_t povLocation = -1;
        int32_t povRotation = -1;
        int32_t povFov = -1;
        bool shown = false;

        float Metres(const ue::FVector& a, const ue::FVector& b)
        {
            const double x = a.X - b.X, y = a.Y - b.Y, z = a.Z - b.Z;
            return static_cast<float>(std::sqrt(x * x + y * y + z * z) / 100);
        }

        std::optional<ue::FVector> PlayerAt()
        {
            return game::Where(game::Pawn());
        }

        const Rows& RowsOf(Kind kind)
        {
            return rows[static_cast<size_t>(kind)];
        }

        bool Alive(ue::UObject* actor)
        {
            const auto health = crypto::Stat(actor, "m_pHealthStat");
            return !health || crypto::Value(health).value_or(1) > 0;
        }

        // A challenge's title and its best result.
        std::pair<std::string, std::string> ChallengeText(ue::UObject* start)
        {
            // Reading a text leaves a few bytes behind, so each is only read once.
            static std::unordered_map<std::string, std::string> titles;
            const auto soft = game::Read<ue::FSoftObjectPtr>(start, "BFGChallengeStartingPoint", "m_spChallengeInfo");
            const auto path = soft ? engine::Name(soft->asset) : std::string{};
            for (const auto info : game::Assets("BFGDataAsset_ChallengeInfo"))
            {
                const auto name = engine::Name(info);
                if (!path.ends_with("." + name))
                    continue;
                const auto [it, added] = titles.try_emplace(name);
                if (added)
                    it->second = progress::TextOf(info, "BFGDataAsset_ChallengeInfo", "m_strTitle");
                const float best = game::Return<float>(info, "GetCurrentHighscore").value_or(0);
                const int stars = best > 0 ? game::Return<int32_t>(info, "GetStarValue", [best](game::Params& params) {
                    return params.Set("_fScore", best);
                }).value_or(0) : 0;
                return {it->second, best > 0 ? std::format("{} of 3 stars", stars) : "Not played yet"};
            }
            return {"Challenge", {}};
        }

        // What an actor is called, or nothing when it isn't worth a marker now.
        std::optional<std::pair<std::string, std::string>> Judge(Kind kind, ue::UObject* actor)
        {
            using Text = std::pair<std::string, std::string>;
            switch (kind)
            {
            case Kind::Probe:
            {
                // The probe itself is an actor the spot makes, and it's gone once it's picked up.
                const auto part = game::Follow(actor, "BFGActorProxy", "m_pProxyChildActor");
                return part && game::Follow(part, "ChildActorComponent", "ChildActor") ? std::optional(Text{"Furon Probe", {}}) : std::nullopt;
            }
            case Kind::Enemy:
            case Kind::Civilian:
            case Kind::Animal:
            case Kind::Vehicle:
                return Alive(actor) ? std::optional(Text{things::NameOf(actor), {}}) : std::nullopt;
            case Kind::Pickup:
            {
                // The game keeps hundreds of hidden ones to use again. Hidden people and cars are far ones, and they're there.
                if (game::Flag(actor, "bHidden").value_or(false))
                    return std::nullopt;
                const auto name = things::NameOf(actor);
                // Every probe has a marker of its own.
                return name.find("Probe") != std::string::npos && name.find("Ammo") == std::string::npos ? std::nullopt : std::optional(Text{name, {}});
            }
            case Kind::Challenge:
                return ChallengeText(actor);
            case Kind::Landing:
                return Text{"Landing Site", {}};
            default:
                return std::nullopt;
            }
        }

        bool Moves(Kind kind)
        {
            return kind == Kind::Enemy || kind == Kind::Civilian || kind == Kind::Animal || kind == Kind::Vehicle;
        }

        std::vector<Point> Find(bool all)
        {
            std::vector<Point> found;
            for (size_t i = 0; i < Kinds; ++i)
            {
                const auto kind = static_cast<Kind>(i);
                if (!all && !RowsOf(kind).shown->On())
                    continue;
                for (const auto actor : game::ActorsOf(Types[i].className))
                {
                    auto text = Judge(kind, actor);
                    const bool brain = text && kind == Kind::Pickup && text->first == "Brain Stem";
                    const auto at = text ? game::Where(actor) : std::nullopt;
                    if (at)
                        found.push_back({engine::MakeWeak(actor), kind, *at, std::move(text->first), std::move(text->second),
                            brain ? &BrainStem : &Types[i]});
                }
            }
            return found;
        }

        void Search()
        {
            const auto world = engine::World();
            const ULONGLONG now = GetTickCount64();
            if (searchedWorld.Get() == world && now - searchedAt < SearchStep)
                return;
            searchedWorld = engine::MakeWeak(world);
            searchedAt = now;
            points = Find(false);
        }

        void Hide()
        {
            if (!shown)
                return;
            xt::markers::Set(Name, {});
            std::scoped_lock guard(lock);
            shown = false;
            camera = {};
        }

        // Render thread. The camera is read as each frame is drawn, since one from the last tick makes the markers shake.
        bool OnScreen(const float* position, float& x, float& y)
        {
            static int readAt = -1;
            static std::optional<View> view;
            if (const int frame = ImGui::GetFrameCount(); frame != readAt)
            {
                readAt = frame;
                view.reset();
                std::scoped_lock guard(lock);
                if (const auto manager = shown ? camera.Get() : nullptr)
                    view = View{ue::Read<ue::FVector>(manager, static_cast<size_t>(povLocation)),
                        ue::Read<ue::FRotator>(manager, static_cast<size_t>(povRotation)),
                        ue::Read<float>(manager, static_cast<size_t>(povFov))};
            }
            const ImVec2 screen = ImGui::GetIO().DisplaySize;
            if (!view || screen.x < 1 || screen.y < 1)
                return false;

            constexpr double Radians = std::numbers::pi / 180.0;
            const double cp = std::cos(view->rotation.Pitch * Radians), sp = std::sin(view->rotation.Pitch * Radians);
            const double cy = std::cos(view->rotation.Yaw * Radians), sy = std::sin(view->rotation.Yaw * Radians);
            const double cr = std::cos(view->rotation.Roll * Radians), sr = std::sin(view->rotation.Roll * Radians);
            const double dx = position[0] - view->location.X, dy = position[1] - view->location.Y, dz = position[2] - view->location.Z;
            const double depth = dx * cp * cy + dy * cp * sy + dz * sp;
            if (depth < 1)
                return false;
            const double right = dx * (sr * sp * cy - cr * sy) + dy * (sr * sp * sy + cr * cy) - dz * sr * cp;
            const double up = -dx * (cr * sp * cy + sr * sy) + dy * (cy * sr - cr * sp * sy) + dz * cr * cp;
            const double wide = std::tan(view->fov * Radians / 2) * depth;
            x = static_cast<float>(0.5 + right / wide / 2);
            y = static_cast<float>(0.5 - up / wide / 2 * screen.x / screen.y);
            return x >= 0 && x <= 1 && y >= 0 && y <= 1;
        }

        void Show()
        {
            const ULONGLONG now = GetTickCount64();
            if (now - drawnAt < DrawStep)
                return;
            drawnAt = now;
            const auto manager = game::Read<ue::UObject*>(game::Controller(), "PlayerController", "PlayerCameraManager").value_or(nullptr);
            const auto me = manager ? PlayerAt() : std::nullopt;
            if (!me || !game::Playing())
                return Hide();
            if (povLocation < 0)
            {
                const auto at = [](std::string_view field) {
                    return reflect::NestedOffset("PlayerCameraManager", {"CameraCachePrivate", "POV", field}).value_or(-1);
                };
                const auto rotation = at("Rotation"), fov = at("FOV"), location = at("Location");
                if (location < 0 || rotation < 0 || fov < 0)
                    return;
                std::scoped_lock guard(lock);
                povRotation = rotation;
                povFov = fov;
                povLocation = location;
            }

            std::vector<xt::markers::Marker> list;
            for (auto& point : points)
            {
                const auto actor = point.actor.Get();
                const auto& row = RowsOf(point.kind);
                if (!actor || !row.shown->On())
                    continue;
                const bool person = Moves(point.kind);
                if (person && !Alive(actor))
                    continue;
                if (person)
                    point.at = game::Where(actor).value_or(point.at);
                const float metres = Metres(point.at, *me);
                if (row.range && metres > row.range->Value())
                    continue;
                xt::markers::Marker marker;
                marker.position[0] = static_cast<float>(point.at.X);
                marker.position[1] = static_cast<float>(point.at.Y);
                // A person is found by their middle, and a marker there covers them.
                constexpr double OverHead = 110;
                marker.position[2] = static_cast<float>(point.at.Z + (person ? OverHead : 0));
                marker.colour = point.look->colour;
                marker.glyph = point.look->glyph;
                if (row.style)
                    marker.show = xt::markers::Picked(*row.style);
                if (row.health && row.health->On())
                    if (const auto health = crypto::Stat(actor, "m_pHealthStat"))
                        marker.bar = std::clamp(crypto::Value(health).value_or(0) / std::max(crypto::Value(health, "m_fMaxValue").value_or(1), 0.01f), 0.0f, 1.0f);
                marker.label = point.label;
                marker.distance = metres;
                list.push_back(std::move(marker));
            }
            {
                std::scoped_lock guard(lock);
                camera = engine::MakeWeak(manager);
                shown = true;
            }
            xt::markers::Set(Name, std::move(list));
        }
    }

    void Use(const std::array<Rows, Kinds>& each)
    {
        rows = each;
        xt::markers::SetProjector(&OnScreen);
    }

    void Update()
    {
        bool any = false;
        for (const auto& row : rows)
            any |= row.shown && row.shown->On();
        if (!any || !game::HasSave())
            return Hide();
        Search();
        Show();
    }

    std::vector<Place> Places()
    {
        const auto me = game::HasSave() ? PlayerAt() : std::nullopt;
        if (!me)
            return {};
        std::vector<Place> places;
        for (auto& point : Find(true))
            places.push_back({reinterpret_cast<uint64_t>(point.actor.Get()), point.kind, std::move(point.label), std::move(point.detail), point.look->glyph, point.at,
                Metres(point.at, *me)});
        return places;
    }
}
