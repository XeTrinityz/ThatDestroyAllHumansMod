#include "game/game.h"

#include <algorithm>
#include <atomic>
#include <format>
#include <map>
#include <regex>
#include <string>
#include <unordered_set>
#include <vector>
#include <windows.h>

#include "xt/unreal/engine.h"
#include "xt/unreal/gamethread.h"
#include "tdah.h"
#include "xt/core/log.h"

namespace tdah::game
{
    namespace
    {
        std::atomic<bool> inSave = false;
        std::atomic<bool> inProgress = false;

        // Game thread. A broken name would otherwise log on every tick that runs into it.
        void WarnOnce(std::string text)
        {
            static std::unordered_set<std::string> said;
            if (said.insert(text).second)
                log::Warn("{}", text);
        }

        void NoFunction(const ue::UObject* object, std::string_view function)
        {
            WarnOnce(std::format("{} has no function {}",
                object ? engine::Name(reinterpret_cast<const ue::UObject*>(ue::ClassOf(object))) : "null", function));
        }
    }

    ue::UObject* Follow(ue::UObject* object, std::string_view className, std::string_view property)
    {
        return object ? Read<ue::UObject*>(object, className, property).value_or(nullptr) : nullptr;
    }

    std::vector<ue::UObject*> ActorsOf(std::string_view className)
    {
        // The engine's own arrays, handed back to it each time so it fills the same memory again.
        static std::map<std::string, ue::TArray<ue::UObject*>, std::less<>> lists;
        const auto type = engine::FindClass(className);
        const auto world = engine::World();
        if (!type || !world)
            return {};
        auto& list = lists.try_emplace(std::string(className)).first->second;
        Call(
            Defaults("GameplayStatics"), "GetAllActorsOfClass",
            [&](Params& params) {
                return params.Set<ue::UObject*>("WorldContextObject", world) && params.Set<ue::UObject*>("ActorClass", reinterpret_cast<ue::UObject*>(type)) &&
                       params.Set("OutActors", list);
            },
            [&list](Params& params) { list = params.Get<ue::TArray<ue::UObject*>>("OutActors").value_or(list); });
        return list.Data && list.Num > 0 ? std::vector<ue::UObject*>(list.Data, list.Data + list.Num) : std::vector<ue::UObject*>{};
    }

    std::vector<TableRow> TableRows(const ue::UObject* table)
    {
        struct Element
        {
            ue::FName key;
            ue::UObject* data;
            int32_t next;
            int32_t index;
        };
        // The rows come right after the row struct and have no property of their own.
        const auto rowStruct = reflect::Offset("DataTable", "RowStruct");
        std::vector<TableRow> rows;
        if (table && rowStruct)
            for (const auto& element : ue::LiveElements<Element>(table, static_cast<size_t>(*rowStruct) + 8))
                rows.push_back({engine::Name(element.key), element.data});
        return rows;
    }

    ue::UObject* GameMode()
    {
        return Follow(engine::World(), "World", "AuthorityGameMode");
    }

    ue::UObject* Instance()
    {
        return Follow(engine::World(), "World", "OwningGameInstance");
    }

    ue::UObject* Controller()
    {
        const auto instance = Instance();
        const auto players = instance ? Read<ue::TArray<ue::UObject*>>(instance, "GameInstance", "LocalPlayers") : std::nullopt;
        if (!players || !players->Data || players->Num < 1)
            return nullptr;
        return Follow(players->Data[0], "LocalPlayer", "PlayerController");
    }

    ue::UObject* Pawn()
    {
        const auto pawn = Follow(Controller(), "Controller", "Pawn");
        const auto type = engine::FindClass("BFGPlayerBase");
        // The outfit screen on the mothership has a Crypto of its own, run by the menu's controller.
        const auto menus = engine::FindClass("BFGPlayerController_Menus");
        return pawn && type && engine::IsA(pawn, type) && !(menus && engine::IsA(Controller(), menus)) ? pawn : nullptr;
    }

    namespace
    {
        // The class of the screen that has the controls. The game keeps them as a stack, with that one last.
        std::string Screen()
        {
            const auto flow = Follow(Instance(), "BFGGameInstance", "m_pGameFlowStateManager");
            const auto screens = List<ue::UObject*>(flow, "BFGGameFlowStateManager", "m_aspStateList");
            return screens.empty() || !screens.back() ? std::string{} : ClassName(screens.back());
        }
    }

    namespace
    {
        uint64_t playingSince = 0;
    }

    bool Playing()
    {
        return Screen() == "BFGGameFlowState_Gameplay";
    }

    bool OnMothership()
    {
        return Screen().find("_Mothership_") != std::string::npos;
    }

    namespace
    {
        struct Bit
        {
            size_t byte;
            uint8_t mask;

            bool Of(const ue::UObject* object) const
            {
                return (ue::Read<uint8_t>(object, byte) & mask) != 0;
            }
        };

        std::optional<Bit> FindBit(const ue::UObject* object, std::string_view property)
        {
            for (auto type = object ? reinterpret_cast<const ue::UStruct*>(ue::ClassOf(object)) : nullptr; type; type = ue::SuperOf(type))
                for (auto field = ue::ChildPropertiesOf(type); field; field = ue::NextOf(field))
                    if (engine::NameEquals(ue::NameOf(field), property))
                        return Bit{static_cast<size_t>(ue::OffsetOf(reinterpret_cast<const ue::FProperty*>(field))) +
                                       ue::Read<uint8_t>(field, xt::unreal::off::BoolPropertyByteOffset),
                            ue::Read<uint8_t>(field, xt::unreal::off::BoolPropertyFieldMask)};
            return std::nullopt;
        }
    }

    std::optional<bool> Flag(const ue::UObject* object, std::string_view property)
    {
        const auto bit = FindBit(object, property);
        return bit ? std::optional(bit->Of(object)) : std::nullopt;
    }

    bool Asleep(const ue::UObject* actor)
    {
        // It's asked for everyone around many times a second, and it's at the same place in every actor.
        static std::optional<Bit> bit;
        if (!bit && actor)
            bit = FindBit(actor, "bIsHibernated");
        return bit && actor && bit->Of(actor);
    }

    std::optional<ue::FVector> Where(ue::UObject* actor)
    {
        if (!actor)
            return std::nullopt;
        if (Asleep(actor))
            for (const auto owner : {"BFGNPCCharacter", "BFGBasicVehicle"})
                if (const auto type = engine::FindClass(owner); type && engine::IsA(actor, type))
                    if (const auto agent = Follow(Follow(actor, owner, "m_pNetworkPathAgentComponent"), "BFGNetworkPathAgentComponent", "m_pAgent"))
                        return Read<ue::FVector>(agent, "BFGNetworkPathAgent", "m_vAgentLocation");
        return Return<ue::FVector>(actor, "K2_GetActorLocation");
    }

    uint64_t PlayingFor()
    {
        return playingSince ? GetTickCount64() - playingSince : 0;
    }

    void Refresh()
    {
        playingSince = !Playing() ? 0 : playingSince ? playingSince : GetTickCount64();
        inSave = Pawn() != nullptr;
        inProgress = inSave || OnMothership();
    }

    bool HasSave()
    {
        return inSave;
    }

    bool HasProgress()
    {
        return inProgress;
    }

    std::vector<ue::UObject*> Assets(std::string_view className, bool defaults)
    {
        struct Found
        {
            std::vector<engine::Weak> objects;
            ULONGLONG searched = 0;
        };
        static std::map<std::pair<std::string, bool>, Found> known;
        auto& found = known[{std::string(className), defaults}];

        std::vector<ue::UObject*> live;
        for (const auto& weak : found.objects)
            if (const auto object = weak.Get())
                live.push_back(object);
        const ULONGLONG now = GetTickCount64();
        if (now - found.searched < (live.empty() ? 1000u : 10000u))
            return live;
        found.searched = now;

        const auto type = engine::FindClass(className);
        live.clear();
        found.objects.clear();
        for (int32_t i = 0, count = engine::ObjectCount(); type && i < count; ++i)
        {
            const auto object = engine::ObjectAt(i);
            if (!object || engine::IsTemplate(object) != defaults || !engine::IsA(object, type))
                continue;
            live.push_back(object);
            found.objects.push_back(engine::MakeWeak(object));
        }
        return live;
    }

    ue::UObject* Defaults(std::string_view className)
    {
        const auto type = engine::FindClass(className);
        return type ? ue::Read<ue::UObject*>(type, xt::unreal::off::ClassDefaultObject) : nullptr;
    }

    std::vector<Shipped> ShippedUnder(std::wstring_view folder)
    {
        struct AssetData
        {
            ue::FName path;
            ue::FName package;
            ue::FName folder;
            ue::FName name;
            ue::FName type;
            uint8_t rest[0x28];
        };
        static_assert(sizeof(AssetData) == 0x50);

        // The functions belong to an interface, so they aren't on the object's own class.
        const auto registry = Defaults("AssetRegistryImpl");
        const auto declared = Defaults("AssetRegistry");
        const auto function = declared ? engine::FindFunction(declared, "GetAssetsByPath") : nullptr;
        const auto path = MakeName(folder);
        if (!registry || !function || !path)
        {
            WarnOnce("the asset registry isn't there");
            return {};
        }
        Params params(function);
        if (!params.Set("PackagePath", *path) || !params.Set("bRecursive", true))
            return {};
        gamethread::ProcessEvent(registry, function, params.Data());
        std::vector<Shipped> shipped;
        for (const auto& asset : params.Array<AssetData>("OutAssetData"))
            shipped.push_back({engine::Name(asset.package), engine::Name(asset.name), engine::Name(asset.type)});
        return shipped;
    }

    ue::UObject* Load(const std::string& path)
    {
        const auto library = Defaults("KismetSystemLibrary");
        const auto name = MakeName(std::wstring(path.begin(), path.end()));
        if (!library || !name)
            return nullptr;
        ue::FSoftObjectPtr soft;
        soft.asset = *name;
        return Return<ue::UObject*>(library, "LoadAsset_Blocking", [&soft](Params& params) { return params.Set("Asset", soft); }).value_or(nullptr);
    }

    ue::UObject* LoadBlueprint(const std::string& package)
    {
        return Load(package + "." + package.substr(package.rfind('/') + 1) + "_C");
    }

    std::optional<ue::FName> MakeName(std::wstring_view text)
    {
        const auto library = Defaults("KismetStringLibrary");
        if (!library)
            return std::nullopt;
        const std::wstring terminated(text);
        const auto size = static_cast<int32_t>(terminated.size() + 1);
        const ue::FString string{terminated.c_str(), size, size};
        return Return<ue::FName>(library, "Conv_StringToName", [&string](Params& params) { return params.Set("inString", string); });
    }

    std::string Utf8(const ue::FString& text)
    {
        int length = 0;
        while (text.Data && length < text.Num && text.Data[length])
            ++length;
        const int size = length ? WideCharToMultiByte(CP_UTF8, 0, text.Data, length, nullptr, 0, nullptr, nullptr) : 0;
        std::string out(static_cast<size_t>(std::max(size, 0)), '\0');
        if (size > 0)
            WideCharToMultiByte(CP_UTF8, 0, text.Data, length, out.data(), size, nullptr, nullptr);
        return out;
    }

    std::string TextString(const ue::FText& text)
    {
        const auto library = Defaults("KismetTextLibrary");
        const auto string = library ? Return<ue::FString>(library, "Conv_TextToString",
                                          [&text](Params& params) { return params.Set("InText", text); })
                                    : std::nullopt;
        if (!string)
            return {};
        // The game colours words with tags like <span color="..."> and </>.
        static const std::regex tags("<[A-Za-z/][^<>]*>");
        return std::regex_replace(Utf8(*string), tags, "");
    }

    std::string ClassName(const ue::UObject* object)
    {
        return object ? engine::Name(reinterpret_cast<const ue::UObject*>(ue::ClassOf(object))) : std::string{};
    }

    std::vector<ue::UObject*> ComponentsOf(ue::UObject* actor, std::string_view className)
    {
        const auto type = engine::FindClass(className);
        std::vector<ue::UObject*> components;
        Call(
            actor, "K2_GetComponentsByClass", [type](Params& params) { return type && params.Set<ue::UObject*>("ComponentClass", type); },
            [&components](Params& params) { components = params.Array<ue::UObject*>("ReturnValue"); });
        return components;
    }

    Params::Params(ue::UFunction* target)
        // The game reads the parameters buffer even for functions that take none.
        : function(target), buffer(static_cast<size_t>(std::max(ue::Read<int32_t>(target, xt::unreal::off::StructSize), 1)))
    {
    }

    void* Params::Data()
    {
        return buffer.data();
    }

    bool Params::Missing(std::string_view name) const
    {
        WarnOnce(std::format("{} has no parameter {}", engine::Name(reinterpret_cast<const ue::UObject*>(function)), name));
        return false;
    }

    bool Call(ue::UObject* object, std::string_view function, const std::function<bool(Params&)>& fill,
        const std::function<void(Params&)>& after)
    {
        const auto target = engine::FindFunction(object, function);
        if (!target)
        {
            NoFunction(object, function);
            return false;
        }
        Params params(target);
        if (fill && !fill(params))
            return false;
        gamethread::ProcessEvent(object, target, params.Data());
        if (after)
            after(params);
        return true;
    }

    bool Call(ue::UObject* object, std::string_view function)
    {
        return Call(object, function, {}, {});
    }
}
