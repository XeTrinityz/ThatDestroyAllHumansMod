#include "game/things.h"

#include <algorithm>
#include <map>

#include "game/game.h"
#include "xt/unreal/engine.h"

namespace tdah::things
{
    namespace
    {
        // Laid out the way the engine's vector registers keep it.
        struct Transform
        {
            float rotation[4]{0, 0, 0, 1};
            float place[4]{};
            float scale[4]{1, 1, 1, 0};
        };
        static_assert(sizeof(Transform) == 0x30);
    }

    const std::vector<Thing>& All()
    {
#define HUMAN "Character/Humanoids/"
        static const std::vector<Thing> all = [] {
            std::vector<Thing> list{
                {0, Kind::Enemy, "Farmer", HUMAN "Enemies/BP_Character_Enemy_Farmer_Base"},
                {0, Kind::Enemy, "Police Officer", HUMAN "Enemies/BP_Character_Enemy_Cop_Base"},
                {0, Kind::Enemy, "Sheriff", HUMAN "Enemies/BP_Character_Enemy_Cop_Sheriff"},
                {0, Kind::Enemy, "Soldier", HUMAN "Enemies/BP_Character_Enemy_Soldier_Base"},
                {0, Kind::Enemy, "Rocket Soldier", HUMAN "Enemies/BP_Character_Enemy_Soldier_Rocket"},
                {0, Kind::Enemy, "Sergeant", HUMAN "Enemies/BP_Character_Enemy_Soldier_Sergeant"},
                {0, Kind::Enemy, "Majestic Agent", HUMAN "Enemies/BP_Character_Enemy_Majestic_Base"},
                {0, Kind::Enemy, "Majestic Agent, Tommy Gun", HUMAN "Enemies/BP_Character_Enemy_Majestic_Tommy"},
                {0, Kind::Enemy, "Majestic Agent, Alien Pistol", HUMAN "Enemies/BP_Character_Enemy_Majestic_AlienTechPistol"},
                {0, Kind::Enemy, "Majestic Agent, Alien Rifle", HUMAN "Enemies/BP_Character_Enemy_Majestic_AlienTechRifle"},
                {0, Kind::Enemy, "Power Suit", HUMAN "Enemies/BP_Character_Enemy_PowerSuit_Base"},
                {0, Kind::Enemy, "Psi-Mutant", HUMAN "Enemies/BP_Character_Enemy_PsiMutant_Base"},
                {0, Kind::Machine, "Gun Turret", "Character/Objects/BP_CharacterEnemy_GunTurret"},
                {0, Kind::Machine, "Missile Turret", "Character/Objects/BP_CharacterEnemy_SAMTurret"},
                {0, Kind::Machine, "Sentry Gun", "Character/Objects/BP_CharacterEnemy_SentryGun"},
                {0, Kind::Machine, "Tesla Coil", "Character/Objects/BP_CharacterEnemy_TeslaCoil"},
                {0, Kind::Machine, "Land Mine", "Character/Objects/BP_Enemy_LandMine"},
                {0, Kind::Machine, "EMP Mine", "Character/Objects/BP_Enemy_EMPMine"},
                {0, Kind::Civilian, "Country Woman", HUMAN "Civilians/Female/BP_Character_Civilian_Female_Rural_Base"},
                {0, Kind::Civilian, "Farm Woman", HUMAN "Civilians/Female/BP_Character_Civilian_Female_Farmer_Base"},
                {0, Kind::Civilian, "Suburban Woman", HUMAN "Civilians/Female/BP_Character_Civilian_Female_SubUrban_Base"},
                {0, Kind::Civilian, "Woman in a Bathrobe", HUMAN "Civilians/Female/BP_Character_Civilian_Female_Suburban_Bathrobe"},
                {0, Kind::Civilian, "City Woman", HUMAN "Civilians/Female/BP_Character_Civilian_Female_Urban_Base"},
                {0, Kind::Civilian, "Nurse", HUMAN "Civilians/Female/BP_Character_Civilian_Female_Nurse_Base"},
                {0, Kind::Civilian, "Waitress", HUMAN "Civilians/Female/BP_Character_Civilian_Female_Waitress"},
                {0, Kind::Civilian, "Swimmer", HUMAN "Civilians/Female/BP_Character_Civilian_Female_Swimsuit_01"},
                {0, Kind::Civilian, "Country Man", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Rural_Base"},
                {0, Kind::Civilian, "Farm Hand", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Farmer_Base"},
                {0, Kind::Civilian, "Suburban Man", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Suburban_Base"},
                {0, Kind::Civilian, "Man in a Bathrobe", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Suburban_Bathrobe"},
                {0, Kind::Civilian, "City Man", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Urban_Base"},
                {0, Kind::Civilian, "Crazy Man", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Urban_Crazy"},
                {0, Kind::Civilian, "Beach Guy", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Swimsuit_01"},
                {0, Kind::Civilian, "Scientist", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Scientist_Base"},
                {0, Kind::Civilian, "Lab Scientist", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Scientist_Lab"},
                {0, Kind::Civilian, "Senator", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Senator_Base"},
                {0, Kind::Civilian, "Sweets Vendor", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Sweets_Vendor"},
                {0, Kind::Civilian, "Worker", HUMAN "Civilians/Male/BP_Character_Civilian_Male_Worker_Base"},
                {0, Kind::Famous, "General Armquist", HUMAN "Civilians/VIP/BP_Character_Civilian_Armquist"},
                {0, Kind::Famous, "President Huffman", HUMAN "Civilians/VIP/BP_Character_Civilian_President_Huffman"},
                {0, Kind::Famous, "Bert Whither", HUMAN "Civilians/VIP/BP_Character_Civilian_BertWhither"},
                {0, Kind::Famous, "Martha Turnipseed", HUMAN "Civilians/VIP/BP_Character_Civilian_MarthaTurnipseed"},
                {0, Kind::Famous, "Harold Turnipseed", HUMAN "Enemies/BP_Character_Enemy_HaroldTurnipseed"},
                {0, Kind::Famous, "Miss Rockwell", HUMAN "Civilians/VIP/BP_Character_Civilian_MissRockwell"},
                {0, Kind::Famous, "Mayor of Rockwell", HUMAN "Civilians/VIP/BP_Character_Civilian_Mayor_Rockwell"},
                {0, Kind::Famous, "Mayor of Santa Modesta", HUMAN "Civilians/VIP/BP_Character_Civilian_Mayor_SantaModesta"},
                {0, Kind::Famous, "Crackpot", HUMAN "Civilians/VIP/BP_Character_Civilian_Crackpot"},
                {0, Kind::Famous, "Chef", HUMAN "Civilians/VIP/BP_Character_Civilian_Chef"},
                {0, Kind::Famous, "Air Force General", HUMAN "Civilians/VIP/BP_Character_Civilian_General_AirForce"},
                {0, Kind::Famous, "Infantry General", HUMAN "Civilians/VIP/BP_Character_Civilian_General_Infantry"},
                {0, Kind::Famous, "Navy General", HUMAN "Civilians/VIP/BP_Character_Civilian_General_Navy"},
                {0, Kind::Animal, "Cow", "Character/Animals/BP_Animal_Cow_Base"},
                {0, Kind::Animal, "Radioactive Cow", "Character/Animals/BP_Animal_Cow_Radioactive"},
                {0, Kind::Animal, "Chicken", "Character/Animals/BP_Animal_Chicken_Base"},
                {0, Kind::Vehicle, "Family Car", "Vehicles/BP_Vehicle_Car01"},
                {0, Kind::Vehicle, "Sedan", "Vehicles/BP_Vehicle_Car02"},
                {0, Kind::Vehicle, "Convertible", "Vehicles/BP_Vehicle_Car03"},
                {0, Kind::Vehicle, "Sports Car", "Vehicles/BP_Vehicle_Car03_sport"},
                {0, Kind::Vehicle, "Coupe", "Vehicles/BP_Vehicle_Car04"},
                {0, Kind::Vehicle, "Pickup Truck", "Vehicles/BP_Vehicle_Truck01"},
                {0, Kind::Vehicle, "Delivery Truck", "Vehicles/BP_Vehicle_Truck02"},
                {0, Kind::Vehicle, "Box Truck", "Vehicles/BP_Vehicle_Truck03"},
                {0, Kind::Vehicle, "Tractor", "Vehicles/BP_Vehicle_Tractor"},
                {0, Kind::Vehicle, "Police Car", "Vehicles/BP_Vehicle_PoliceCar"},
                {0, Kind::Vehicle, "Majestic Car", "Vehicles/BP_Vehicle_GMan"},
                {0, Kind::Vehicle, "President's Car", "Vehicles/BP_Vehicle_GMan_president"},
                {0, Kind::Vehicle, "Military Truck", "Vehicles/BP_Vehicle_MilitaryTruck01"},
                {0, Kind::Vehicle, "Ice Cream Van", "Vehicles/BP_Vehicle_IceCreamVan"},
                {0, Kind::Vehicle, "Milk Truck", "Vehicles/BP_Vehicle_MilkTruck"},
                {0, Kind::Vehicle, "Circus Truck", "Vehicles/BP_Vehicle_CircusTruck"},
                {0, Kind::Vehicle, "Tank", "Vehicles/BP_Military_Tank_Basic"},
                {0, Kind::Pickup, "Disintegrator Ammo", "Items/Pickups_Generic/Ammunition/BP_ItemDisintegratorRayAmmo"},
                {0, Kind::Pickup, "Ion Detonator Ammo", "Items/Pickups_Generic/Ammunition/BP_ItemIonDetonatorAmmo"},
                {0, Kind::Pickup, "Sonic Boom Ammo", "Items/Pickups_Generic/Ammunition/BP_ItemSaucerSonicBoomAmmo"},
                {0, Kind::Pickup, "Quantum Deconstructor Ammo", "Items/Pickups_Generic/Ammunition/BP_ItemSaucerDeconstructorAmmo"},
                {0, Kind::Pickup, "Brain Stem", "Items/Pickups_Generic/BP_ItemDNABrain"},
                {0, Kind::Explosive, "Oil Barrel", "Items/Destructibles_Explosives/BP_Item_Explosive_OilBarrel"},
                {0, Kind::Explosive, "Propane Tank", "Items/Destructibles_Explosives/BP_Item_Explosive_PropaneTank"},
                {0, Kind::Explosive, "Gas Bottle", "Items/Destructibles_Explosives/BP_Item_Explosive_GasBottle"},
                {0, Kind::Explosive, "Explosive Crate", "Items/Destructibles_Explosives/BP_Item_Explosive_Crate"},
                {0, Kind::Explosive, "Dynamite", "Items/Destructibles_Explosives/BP_Item_Explosive_Dynamite"},
                {0, Kind::Explosive, "Radioactive Haybale", "Items/Destructibles_Explosives/BP_Item_Explosive_RadioactiveHaybale"},
            };
            for (auto& thing : list)
                thing.key = std::hash<std::string>{}(thing.package) | 1;
            return list;
        }();
#undef HUMAN
        return all;
    }

    std::string NameOf(const ue::UObject* actor)
    {
        // By what the class name begins with, since a mission has its own versions of nearly everything.
        static const std::map<std::string, std::string, std::less<>> starts = [] {
            std::map<std::string, std::string, std::less<>> list{
                {"BP_BasicVehicle", "Car"}, {"BP_Vehicle_Bombtruck", "Bomb Truck"}, {"BP_Vehicle_BombTruck", "Bomb Truck"},
                {"BP_Vehicle_MilitaryTank", "Tank"}, {"BP_Vehicle_MilitaryTruck", "Military Truck"}, {"BP_Vehicle_MutzzTruck", "Delivery Truck"},
                {"BP_Vehicle_UrbanWorks", "Works Truck"}, {"BP_Vehicle_VandalizeVIP", "Car"},
                {"BP_Character_Civilian_Female", "Woman"}, {"BP_Character_Civilian_Male", "Man"},
                {"BP_Character_Civilian_Female_Rural_Crazy", "Crazy Woman"}, {"BP_Character_Civilian_Female_Suburban", "Suburban Woman"},
                {"BP_Character_Civilian_Male_Suburban_Young", "Young Man"}, {"BP_Character_Civilian_Male_Worker_Majestic", "Majestic Worker"},
                {"BP_Character_Enemy_Boss_Armquist", "General Armquist"}, {"BP_Character_Enemy_Boss_Roboprez", "Roboprez"},
                {"BP_Enemy_Mine", "Mine"}, {"BP_Enemy_PSIStation", "Psi Station"}, {"BP_Enemy_RoboprezAirMine", "Air Mine"},
                {"BP_ItemBrainPresident", "Brain Stem"}, {"BP_ItemMissionBriefcase", "Briefcase"}, {"BP_ItemMissionDataTape", "Data Tape"},
                {"BP_ItemMissionFuronFilm", "Furon Film"}, {"BP_ItemMissionFuronTechnology", "Furon Technology"},
                {"BP_ItemMissionJetPack", "Jetpack"}, {"BP_ItemMission_MM16_Powercell", "Power Cell"}, {"BP_ItemMission_MM16_Zap", "Zap-O-Matic"},
            };
            for (const auto& thing : All())
            {
                const std::string package = thing.package;
                auto start = package.substr(package.rfind('/') + 1);
                if (start.ends_with("_Base"))
                    start.erase(start.size() - 5);
                list.emplace(start, thing.name);
            }
            return list;
        }();
        static std::map<std::string, std::string, std::less<>> known;
        const auto className = game::ClassName(actor);
        const auto [it, added] = known.try_emplace(className);
        if (!added)
            return it->second;
        // Traffic is a lighter version of the same vehicle.
        auto wanted = className.ends_with("_C") ? className.substr(0, className.size() - 2) : className;
        if (wanted.starts_with("BP_BasicVehicle_"))
            wanted = "BP_Vehicle_" + wanted.substr(16);
        size_t longest = 0;
        for (const auto& [start, name] : starts)
            if (start.size() > longest && wanted.starts_with(start))
            {
                longest = start.size();
                it->second = name;
            }
        if (longest)
            return it->second;
        for (const std::string_view start : {"BP_Character_Enemy_", "BP_Character_Civilian_", "BP_CharacterEnemy_", "BP_Enemy_", "BP_Animal_", "BP_Vehicle_",
                 "BP_Item_Destructable_", "BP_Item", "BP_"})
            if (wanted.starts_with(start))
            {
                wanted.erase(0, start.size());
                break;
            }
        return it->second = game::Words(wanted);
    }

    ue::UObject* Spawn(const Thing& thing, const ue::FVector& at)
    {
        const auto type = game::LoadBlueprint(std::string("/Game/Blueprints/") + thing.package);
        const auto library = game::Defaults("GameplayStatics");
        const auto world = engine::World();
        if (!type || !library || !world)
            return nullptr;
        Transform where;
        where.place[0] = at.X;
        where.place[1] = at.Y;
        where.place[2] = at.Z;
        // ESpawnActorCollisionHandlingMethod.
        constexpr uint8_t AdjustButAlways = 2;
        const auto actor = game::Return<ue::UObject*>(library, "BeginDeferredActorSpawnFromClass", [&](game::Params& params) {
            return params.Set<ue::UObject*>("WorldContextObject", world) && params.Set("ActorClass", type) && params.Set("SpawnTransform", where) &&
                   params.Set("CollisionHandlingOverride", AdjustButAlways);
        }).value_or(nullptr);
        if (!actor)
            return nullptr;
        return game::Return<ue::UObject*>(library, "FinishSpawningActor", [&](game::Params& params) {
            return params.Set("Actor", actor) && params.Set("SpawnTransform", where);
        }).value_or(nullptr);
    }
}
