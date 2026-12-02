#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace deadlocked {

inline constexpr std::uint32_t protocol_version = 2;
inline constexpr std::uint32_t max_frame_size = 16U * 1024U * 1024U;
inline constexpr std::uint32_t heartbeat = 0xFFFFFFFFU;

struct Vec2 {
    float x{};
    float y{};
};

struct Vec3 {
    float x{};
    float y{};
    float z{};
};

struct Mat4 {
    // Column-major storage, matching the convention used by the Rust glam matrices.
    std::array<float, 16> values{};

    static constexpr Mat4 identity() noexcept {
        return Mat4{{
            1.0F, 0.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 0.0F, 1.0F
        }};
    }
};

enum class Team : std::uint8_t {
    unassigned = 0,
    spectator = 1,
    terrorist = 2,
    counter_terrorist = 3
};

[[nodiscard]] bool is_playing(Team team) noexcept;
[[nodiscard]] std::optional<Team> team_from_u8(std::uint8_t value) noexcept;

enum class WeaponClass : std::uint8_t {
    unknown,
    knife,
    pistol,
    smg,
    heavy,
    shotgun,
    rifle,
    sniper,
    grenade,
    utility
};

enum class Weapon : std::uint16_t {
    none,
    cz75, desert_eagle, dual_berettas, five_seven, glock, p2000, p250,
    revolver, tec9, usp,
    mac10, mp5, mp7, mp9, p90, bizon, ump45,
    mag7, nova, sawed_off, xm1014,
    m249, negev,
    ak47, aug, famas, galil, m4a1s, m4a4, sg553,
    awp, g3sg1, scar20, ssg08,
    knife_ct, knife_t, knife_bayonet, knife_bowie, knife_butterfly,
    knife_classic, knife_falchion, knife_flip, knife_gut, knife_huntsman,
    knife_karambit, knife_kukri, knife_m9_bayonet, knife_navaja, knife_nomad,
    knife_paracord, knife_shadow_daggers, knife_skeleton, knife_stiletto,
    knife_survival, knife_talon, knife_ursus, knife_gold,
    flashbang, he, smoke, molotov, decoy, incendiary,
    taser, c4, healthshot
};

[[nodiscard]] Weapon weapon_from_index(std::uint16_t index) noexcept;
[[nodiscard]] WeaponClass weapon_class(Weapon weapon) noexcept;
[[nodiscard]] const char* weapon_name(Weapon weapon) noexcept;
[[nodiscard]] char32_t weapon_icon(Weapon weapon) noexcept;

enum class Bones : std::uint8_t {
    hip = 1, spine1 = 2, spine2 = 3, spine3 = 4, spine4 = 5,
    neck = 6, head = 7,
    left_shoulder = 9, left_elbow = 10, left_hand = 11,
    right_shoulder = 13, right_elbow = 14, right_hand = 15,
    left_hip = 17, left_knee = 18, left_foot = 19,
    right_hip = 20, right_knee = 21, right_foot = 22
};

inline constexpr std::array<std::pair<Bones, Bones>, 18> bone_connections{{
    {Bones::hip, Bones::spine1},
    {Bones::spine1, Bones::spine2},
    {Bones::spine2, Bones::spine3},
    {Bones::spine3, Bones::spine4},
    {Bones::spine4, Bones::neck},
    {Bones::neck, Bones::head},
    {Bones::neck, Bones::left_shoulder},
    {Bones::left_shoulder, Bones::left_elbow},
    {Bones::left_elbow, Bones::left_hand},
    {Bones::neck, Bones::right_shoulder},
    {Bones::right_shoulder, Bones::right_elbow},
    {Bones::right_elbow, Bones::right_hand},
    {Bones::hip, Bones::left_hip},
    {Bones::left_hip, Bones::left_knee},
    {Bones::left_knee, Bones::left_foot},
    {Bones::hip, Bones::right_hip},
    {Bones::right_hip, Bones::right_knee},
    {Bones::right_knee, Bones::right_foot}
}};

enum class ChickenBones : std::uint8_t {
    pelvis = 2, spine0 = 3, spine1 = 4,
    clav_l = 5, wing0_l = 6, wing1_l = 7, wing2_l = 8,
    neck0 = 9, neck1 = 10, neck2 = 11, head = 12,
    clav_r = 24, wing0_r = 25, wing1_r = 26, wing2_r = 27,
    leg0_l = 30, leg1_l = 31, leg2_l = 32, foot_l = 33,
    leg0_r = 41, leg1_r = 42, leg2_r = 43, foot_r = 44
};

inline constexpr std::array<std::pair<ChickenBones, ChickenBones>, 22> chicken_bone_connections{{
    {ChickenBones::pelvis, ChickenBones::spine0},
    {ChickenBones::spine0, ChickenBones::spine1},
    {ChickenBones::spine1, ChickenBones::neck0},
    {ChickenBones::neck0, ChickenBones::neck1},
    {ChickenBones::neck1, ChickenBones::neck2},
    {ChickenBones::neck2, ChickenBones::head},
    {ChickenBones::spine1, ChickenBones::clav_l},
    {ChickenBones::clav_l, ChickenBones::wing0_l},
    {ChickenBones::wing0_l, ChickenBones::wing1_l},
    {ChickenBones::wing1_l, ChickenBones::wing2_l},
    {ChickenBones::spine1, ChickenBones::clav_r},
    {ChickenBones::clav_r, ChickenBones::wing0_r},
    {ChickenBones::wing0_r, ChickenBones::wing1_r},
    {ChickenBones::wing1_r, ChickenBones::wing2_r},
    {ChickenBones::pelvis, ChickenBones::leg0_l},
    {ChickenBones::leg0_l, ChickenBones::leg1_l},
    {ChickenBones::leg1_l, ChickenBones::leg2_l},
    {ChickenBones::leg2_l, ChickenBones::foot_l},
    {ChickenBones::pelvis, ChickenBones::leg0_r},
    {ChickenBones::leg0_r, ChickenBones::leg1_r},
    {ChickenBones::leg1_r, ChickenBones::leg2_r},
    {ChickenBones::leg2_r, ChickenBones::foot_r}
}};

struct BoneTransform {
    Vec3 position{};
    Mat4 matrix{Mat4::identity()};
    float visibility{1.0F};

    [[nodiscard]] static BoneTransform from_memory(const std::array<float, 8>& raw) noexcept;
};

enum class SoundType : std::uint8_t {
    footstep,
    gunshot,
    weapon
};

struct BombData {
    bool planted{};
    float timer{};
    bool being_defused{};
    Vec3 position{};
    float defuse_remain_time{};
};

struct PlayerData {
    std::uint64_t steam_id{};
    std::int32_t money{};
    Team team{Team::unassigned};
    std::int32_t health{};
    std::int32_t max_health{};
    std::int32_t armor{};
    Vec3 position{};
    Vec3 head{};
    std::string name;
    std::string model_name;
    Weapon weapon{Weapon::none};
    std::pair<std::int32_t, std::int32_t> ammo{};
    std::unordered_map<Bones, Vec3> bones;
    std::vector<BoneTransform> skeleton;
    bool has_defuser{};
    bool has_helmet{};
    bool has_bomb{};
    bool visible{};
    std::int32_t color{};
    float rotation{};
    std::optional<SoundType> sound;
    Vec3 collision_mins{};
    Vec3 collision_maxs{};
    Mat4 collision_transform{Mat4::identity()};
};

struct WeaponInfo {
    Weapon weapon{Weapon::none};
    Vec3 position{};
    std::pair<std::int32_t, std::int32_t> ammo{};
};

struct GrenadeInfo {
    std::size_t entity{};
    Vec3 position{};
    std::string name;
};

struct InfernoInfo {
    std::size_t entity{};
    Vec3 position{};
    std::vector<Vec3> hull;
};

struct MolotovInfo {
    std::size_t entity{};
    Vec3 position{};
    bool is_incendiary{};
};

enum class GrenadeKind : std::uint8_t {
    smoke, flashbang, he_grenade, decoy
};

struct GrenadeEntity {
    GrenadeKind kind{GrenadeKind::smoke};
    GrenadeInfo info;
};

struct ChickenInfo {
    Vec3 position{};
    bool visible{};
    std::unordered_map<ChickenBones, Vec3> bones;
};

struct EntityInfo {
    std::variant<WeaponInfo, InfernoInfo, MolotovInfo, GrenadeEntity, ChickenInfo> value;
};

struct Data {
    bool in_game{};
    bool is_ffa{};
    Weapon weapon{Weapon::none};
    std::vector<PlayerData> players;
    std::vector<PlayerData> friendlies;
    std::vector<std::string> spectators;
    PlayerData local_player;
    std::vector<EntityInfo> entities;
    BombData bomb;
    std::string map_name;
    std::string map_build_date;
    bool bvh_available{};
    Mat4 view_matrix{Mat4::identity()};
    Vec2 view_angles{};
    Vec2 window_position{};
    Vec2 window_size{1.0F, 1.0F};
    bool aimbot_active{};
    bool triggerbot_active{};
    bool grenade_align_active{};
    bool esp_active{};
    std::uint64_t hit_sequence{};
    std::uint64_t kill_sequence{};
};

} // namespace deadlocked
