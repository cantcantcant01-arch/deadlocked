#pragma once

#if defined(_WIN32)

#include "deadlocked/constants.hpp"
#include "deadlocked/schema.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace deadlocked::win32 {

struct LibraryOffsets {
    std::uintptr_t client{};
    std::uintptr_t engine{};
    std::uintptr_t tier0{};
    std::uintptr_t input{};
    std::uintptr_t sdl{};
    std::uintptr_t schema{};
    std::uintptr_t physics{};
};

struct InterfaceOffsets {
    std::uintptr_t resource{};
    std::uintptr_t entity{};
    std::uintptr_t cvar{};
    std::uintptr_t input{};
};

struct DirectOffsets {
    std::uintptr_t local_player{};
    std::uintptr_t button_state{};
    std::uintptr_t view_matrix{};
    std::uintptr_t sdl_window{};
    std::uintptr_t global_vars{};
    std::uintptr_t vphys_world{};
    std::uintptr_t surface_properties{};
    std::uintptr_t build_date{};
};

struct ConvarOffsets {
    std::uintptr_t ffa{};
    std::uintptr_t sensitivity{};
};

struct PlayerControllerOffsets {
    std::uintptr_t steam_id{};
    std::uintptr_t money_services{};
    std::uintptr_t money{};
    std::uintptr_t color{};
    std::uintptr_t name{};
    std::uintptr_t pawn{};
    std::uintptr_t desired_fov{};
    std::uintptr_t rank{};
    std::uintptr_t rank_type{};
    std::uintptr_t action_tracking_services{};
};

struct EntityOffsets {
    std::uintptr_t subclass_vdata{};
    std::uintptr_t owner_entity{};
    std::uintptr_t health{};
    std::uintptr_t max_health{};
    std::uintptr_t team{};
    std::uintptr_t life_state{};
    std::uintptr_t game_scene_node{};
    std::uintptr_t velocity{};
    std::uintptr_t collision{};
};

struct CollisionOffsets {
    std::uintptr_t mins{};
    std::uintptr_t maxs{};
};

struct PawnOffsets {
    std::uintptr_t controller{};
    std::uintptr_t armor{};
    std::uintptr_t fov_multiplier{};
    std::uintptr_t eye_offset{};
    std::uintptr_t shots_fired{};
    std::uintptr_t view_angles{};
    std::uintptr_t eye_angles{};
    std::uintptr_t flags{};
    std::uintptr_t crosshair_entity{};
    std::uintptr_t is_scoped{};
    std::uintptr_t deathmatch_immunity{};
    std::uintptr_t observer_services{};
    std::uintptr_t spotted_state{};
    std::uintptr_t flash_alpha{};
    std::uintptr_t flash_duration{};
    std::uintptr_t camera_services{};
    std::uintptr_t item_services{};
    std::uintptr_t weapon_services{};
    std::uintptr_t aim_punch_services{};
    std::uintptr_t bullet_services{};
};

struct GameSceneNodeOffsets {
    std::uintptr_t dormant{};
    std::uintptr_t origin{};
    std::uintptr_t node_to_world{};
    std::uintptr_t model_state{};
    std::uintptr_t model_name{};
};

struct SmokeOffsets {
    std::uintptr_t did_smoke_effect{};
    std::uintptr_t smoke_color{};
};

struct MolotovOffsets {
    std::uintptr_t is_incendiary{};
};

struct InfernoOffsets {
    std::uintptr_t is_burning{};
    std::uintptr_t fire_count{};
    std::uintptr_t fire_positions{};
};

struct SpottedStateOffsets {
    std::uintptr_t spotted{};
    std::uintptr_t mask{};
};

struct CameraServicesOffsets {
    std::uintptr_t fov{};
};

struct ItemServicesOffsets {
    std::uintptr_t has_defuser{};
    std::uintptr_t has_helmet{};
};

struct WeaponServicesOffsets {
    std::uintptr_t weapons{};
    std::uintptr_t active_weapon{};
};

struct AimPunchServicesOffsets {
    std::uintptr_t aim_punch_cache{};
};

struct ActionTrackingServicesOffsets {
    std::uintptr_t round_kills{};
    std::uintptr_t round_damage{};
    std::uintptr_t per_round_stats{};
};

struct BulletServicesOffsets {
    std::uintptr_t total_hits{};
};

struct PerRoundStatsOffsets {
    std::uintptr_t kills{};
    std::uintptr_t deaths{};
    std::uintptr_t assists{};
    std::uintptr_t damage{};
    std::uintptr_t size{};
};

struct ObserverServicesOffsets {
    std::uintptr_t target{};
};

struct EconItemViewOffsets {
    std::uintptr_t item_definition_index{};
};

struct ModelDataOffsets {
    std::uintptr_t model{};
    std::uintptr_t hitbox_set{};
};

struct WeaponVDataOffsets {
    std::uintptr_t damage{};
    std::uintptr_t headshot_multiplier{};
    std::uintptr_t armor_ratio{};
    std::uintptr_t penetration{};
    std::uintptr_t range{};
    std::uintptr_t range_modifier{};
};

struct WeaponOffsets {
    std::uintptr_t attribute_manager{};
    std::uintptr_t item{};
    std::uintptr_t item_definition_index{};
    std::uintptr_t clip_primary{};
    std::uintptr_t reserve_ammo{};
};

struct PlantedC4Offsets {
    std::uintptr_t is_ticking{};
    std::uintptr_t blow_time{};
    std::uintptr_t being_defused{};
    std::uintptr_t is_defused{};
    std::uintptr_t has_exploded{};
    std::uintptr_t defuse_time{};
    std::uintptr_t defuse_time_left{};
};

struct ModelState {
    std::uintptr_t skeleton_instance{};
};

struct NetworkVelocityOffsets {
    std::uintptr_t x{};
    std::uintptr_t y{};
    std::uintptr_t z{};
};

struct EntityIdentityOffsets {
    std::uintptr_t size{};
};

struct PhysHullOffsets {
    std::uintptr_t vertices{};
    std::uintptr_t edges{};
    std::uintptr_t faces{};
    std::uintptr_t flags{};
};

struct PhysMeshOffsets {
    std::uintptr_t vertices{};
    std::uintptr_t triangles{};
    std::uintptr_t materials{};
    std::uintptr_t flags{};
};

struct Offsets {
    LibraryOffsets library;
    InterfaceOffsets interface;
    DirectOffsets direct;
    ConvarOffsets convar;
    PlayerControllerOffsets controller;
    EntityOffsets entity;
    CollisionOffsets collision;
    PawnOffsets pawn;
    GameSceneNodeOffsets game_scene_node;
    SmokeOffsets smoke;
    MolotovOffsets molotov;
    InfernoOffsets inferno;
    SpottedStateOffsets spotted_state;
    CameraServicesOffsets camera_services;
    ItemServicesOffsets item_services;
    WeaponServicesOffsets weapon_services;
    AimPunchServicesOffsets aim_punch_services;
    ActionTrackingServicesOffsets action_tracking;
    BulletServicesOffsets bullet_services;
    PerRoundStatsOffsets per_round_stats;
    ObserverServicesOffsets observer_services;
    EconItemViewOffsets econ_item_view;
    ModelDataOffsets model_data;
    WeaponVDataOffsets weapon_vdata;
    WeaponOffsets weapon;
    PlantedC4Offsets planted_c4;
    ModelState model_state;
    NetworkVelocityOffsets network_velocity;
    EntityIdentityOffsets entity_identity;
    PhysHullOffsets hull;
    PhysMeshOffsets mesh;
    [[nodiscard]] static std::optional<Offsets> find(const Process& process);
};

} // namespace deadlocked::win32

#endif // _WIN32
