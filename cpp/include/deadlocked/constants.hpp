#pragma once

#include "deadlocked/shared.hpp"

#include <array>
#include <string_view>

namespace deadlocked::cs2 {

inline constexpr std::wstring_view process_name = L"cs2.exe";
inline constexpr std::wstring_view client_library = L"client.dll";
inline constexpr std::wstring_view engine_library = L"engine2.dll";
inline constexpr std::wstring_view tier0_library = L"tier0.dll";
inline constexpr std::wstring_view input_library = L"inputsystem.dll";
inline constexpr std::wstring_view sdl_library = L"SDL3.dll";
inline constexpr std::wstring_view schema_library = L"schemasystem.dll";
inline constexpr std::wstring_view physics_library = L"vphysics2.dll";
inline constexpr std::string_view client_schema_library = "client.dll";
inline constexpr std::string_view physics_schema_library = "vphysics2.dll";

inline constexpr std::array<std::wstring_view, 7> libraries{
    client_library, engine_library, tier0_library, input_library,
    sdl_library, schema_library, physics_library
};

inline constexpr std::uint32_t default_fov = 90;
inline constexpr std::size_t mesh_skeleton_bone_count = 96;
inline constexpr float sound_esp_footstep_diameter_default = 2000.0F;
inline constexpr float sound_esp_gunshot_diameter_default = 3000.0F;
inline constexpr float sound_esp_weapon_diameter_default = 1000.0F;

inline constexpr std::array<Weapon, 6> grenade_weapons{
    Weapon::decoy, Weapon::flashbang, Weapon::he,
    Weapon::incendiary, Weapon::molotov, Weapon::smoke
};

namespace class_names {
inline constexpr std::string_view player_controller = "19CCSPlayerController";
inline constexpr std::string_view planted_c4 = "11C_PlantedC4";
inline constexpr std::string_view inferno = "9C_Inferno";
inline constexpr std::string_view smoke = "24C_SmokeGrenadeProjectile";
inline constexpr std::string_view molotov = "19C_MolotovProjectile";
inline constexpr std::string_view flashbang = "21C_FlashbangProjectile";
inline constexpr std::string_view he_grenade = "21C_HEGrenadeProjectile";
inline constexpr std::string_view decoy = "17C_DecoyProjectile";
inline constexpr std::string_view chicken = "9C_Chicken";
}

} // namespace deadlocked::cs2

namespace deadlocked {
inline constexpr std::string_view grenade_file_name = "grenades.json";
}
