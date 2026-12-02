#pragma once

#if defined(_WIN32)

#include "deadlocked/offsets.hpp"
#include "deadlocked/config.hpp"
#include "deadlocked/shared.hpp"
#include "deadlocked/windows_input.hpp"

#include <chrono>
#include <cstdint>
#include <deque>
#include <unordered_map>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace deadlocked::win32 {

class GameReader;

class BaseEntity final {
public:
    explicit BaseEntity(std::uintptr_t address = 0) noexcept : address_(address) {}

    [[nodiscard]] std::uintptr_t address() const noexcept { return address_; }
    [[nodiscard]] std::int32_t health(const GameReader& game) const;
    [[nodiscard]] std::int32_t max_health(const GameReader& game) const;
    [[nodiscard]] Team team(const GameReader& game) const;
    [[nodiscard]] bool alive(const GameReader& game) const;
    [[nodiscard]] std::uintptr_t game_scene_node(const GameReader& game) const;
    [[nodiscard]] Vec3 position(const GameReader& game) const;
    [[nodiscard]] Vec3 velocity(const GameReader& game) const;
    [[nodiscard]] std::pair<Vec3, Vec3> collision_bounds(const GameReader& game) const;
    [[nodiscard]] Mat4 collision_transform(const GameReader& game) const;

private:
    std::uintptr_t address_{};
};

class Player final {
public:
    Player() = default;
    Player(std::uintptr_t controller, std::uintptr_t pawn) noexcept
        : controller_(controller), pawn_(pawn) {}

    [[nodiscard]] static std::optional<Player> local(const GameReader& game);
    [[nodiscard]] static std::optional<Player> from_controller(
        std::uintptr_t controller, const GameReader& game
    );
    [[nodiscard]] static std::optional<std::uintptr_t> client_entity(
        const GameReader& game, std::size_t index
    );

    [[nodiscard]] std::uintptr_t controller() const noexcept { return controller_; }
    [[nodiscard]] const BaseEntity& pawn() const noexcept { return pawn_; }
    [[nodiscard]] bool same_as(const Player& other) const noexcept;

    [[nodiscard]] std::int32_t armor(const GameReader& game) const;
    [[nodiscard]] std::uint64_t steam_id(const GameReader& game) const;
    [[nodiscard]] std::int32_t money(const GameReader& game) const;
    [[nodiscard]] std::string name(const GameReader& game) const;
    [[nodiscard]] std::optional<Player> spectator_target(const GameReader& game) const;
    [[nodiscard]] bool deathmatch_immunity(const GameReader& game) const;
    [[nodiscard]] bool scoped(const GameReader& game) const;
    [[nodiscard]] std::int32_t shots_fired(const GameReader& game) const;
    [[nodiscard]] float fov_multiplier(const GameReader& game) const;
    [[nodiscard]] Vec2 aim_punch(const GameReader& game) const;
    [[nodiscard]] Weapon weapon(const GameReader& game) const;
    [[nodiscard]] WeaponClass weapon_class(const GameReader& game) const;
    [[nodiscard]] std::int32_t clip_ammo(const GameReader& game) const;
    [[nodiscard]] std::int32_t reserve_ammo(const GameReader& game) const;
    [[nodiscard]] std::string model_name(const GameReader& game) const;
    [[nodiscard]] Vec3 eye_position(const GameReader& game) const;
    [[nodiscard]] Vec3 bone_position(const GameReader& game, std::size_t bone_index) const;
    [[nodiscard]] std::pair<std::unordered_map<Bones, Vec3>, std::vector<BoneTransform>>
        skeleton_and_bones(const GameReader& game, const Player& local_player) const;
    [[nodiscard]] bool valid(const GameReader& game) const;
    [[nodiscard]] bool flashed(const GameReader& game) const;
    [[nodiscard]] std::int32_t color(const GameReader& game) const;
    [[nodiscard]] float rotation(const GameReader& game) const;
    [[nodiscard]] Vec2 view_angles(const GameReader& game) const;
    [[nodiscard]] bool has_defuser(const GameReader& game) const;
    [[nodiscard]] bool has_helmet(const GameReader& game) const;
    [[nodiscard]] bool has_bomb(const GameReader& game) const;
    [[nodiscard]] std::optional<std::int32_t> round_kills(const GameReader& game) const;
    [[nodiscard]] std::optional<std::int32_t> total_hits(const GameReader& game) const;
    [[nodiscard]] bool visible(const GameReader& game, const Player& local_player) const;
    [[nodiscard]] std::optional<SoundType> sound(const GameReader& game) const;
    [[nodiscard]] PlayerData make_data(
        const GameReader& game, const Player& local_player, bool local_view = false
    ) const;

private:
    [[nodiscard]] static std::optional<std::uintptr_t> entity_from_handle(
        const GameReader& game, std::int32_t handle
    );
    [[nodiscard]] std::optional<std::uintptr_t> weapon_address(const GameReader& game) const;
    [[nodiscard]] std::vector<Weapon> all_weapons(const GameReader& game) const;
    [[nodiscard]] std::int64_t spotted_mask(const GameReader& game) const;
    [[nodiscard]] bool dormant(const GameReader& game) const;
    [[nodiscard]] bool in_air(const GameReader& game) const;

    std::uintptr_t controller_{};
    BaseEntity pawn_{};
};

class GameReader final {
public:
    GameReader() = default;

    [[nodiscard]] bool setup();
    [[nodiscard]] bool valid() const;
    [[nodiscard]] const std::wstring& memory_error() const noexcept { return memory_error_; }
    [[nodiscard]] bool update(Data& output, const Config& config);
    [[nodiscard]] bool key_pressed(KeyCode key) const noexcept { return input_.is_pressed(key); }
    [[nodiscard]] bool key_just_pressed(KeyCode key) const noexcept { return input_.just_pressed(key); }
    static void record_mouse_wheel(int delta) noexcept { InputState::record_mouse_wheel(delta); }

private:
    friend class BaseEntity;
    friend class Player;

    struct CachedEntity {
        enum class Kind : std::uint8_t {
            weapon, inferno, smoke, molotov, flashbang, he_grenade, decoy, chicken
        };
        Kind kind{};
        std::uintptr_t address{};
        Weapon weapon{Weapon::none};
    };

    struct RecoilState {
        Vec2 previous{};
        Vec2 unaccounted{};
        Vec2 velocity{};
        std::deque<Vec2> acceleration_history;
        void reset_smoothing() { velocity = {}; acceleration_history.clear(); }
    };
    struct AimState {
        bool active{};
        Vec2 inertia{};
    };
    struct TargetState {
        std::optional<Player> player;
        Vec2 angle{};
        float distance{};
        std::size_t bone_index{};
        Vec2 previous_aim_punch{};
        void reset() {
            player.reset();
            angle = {};
            distance = 0.0F;
            bone_index = 0;
        }
    };
    struct TriggerState {
        std::optional<std::chrono::steady_clock::time_point> shot_start;
        std::optional<std::chrono::steady_clock::time_point> shot_end;
        std::uintptr_t target_pawn{};
        bool mouse_down{};
        bool active{};
        std::chrono::milliseconds shot_duration{};
        std::mt19937 random{std::random_device{}()};
    };

    void cache_entities();
    void apply_config(const Config& config);
    void apply_recoil(const RcsConfig& config, const Player& local_player);
    [[nodiscard]] bool find_target(const Config& config, const Player& local_player);
    [[nodiscard]] bool update_aimbot(const Config& config, const Player& local_player);
    void update_triggerbot(const Config& config, const Player& local_player);
    void update_triggerbot_shoot();
    void cancel_triggerbot() noexcept;
    [[nodiscard]] bool target_is_enemy(const Player& local_player, const Player& target) const;
    [[nodiscard]] const AimbotConfig& selected_aimbot_config(const Config& config, Weapon weapon) const;
    [[nodiscard]] const RcsConfig& selected_rcs_config(const Config& config, Weapon weapon) const;
    [[nodiscard]] const TriggerbotConfig& selected_triggerbot_config(const Config& config, Weapon weapon) const;
    [[nodiscard]] bool check_hotkey(KeyMode mode, KeyCode key, bool& active) const;
    [[nodiscard]] float distance_scale(float distance) const noexcept;
    void get_entities_in_bucket(
        std::size_t bucket_index, std::uintptr_t bucket_pointer, const Player& local_player
    );
    [[nodiscard]] bool is_ffa() const;
    [[nodiscard]] float current_time() const;
    [[nodiscard]] std::string current_map() const;
    [[nodiscard]] std::string build_identifier() const;
    static void update_counter(
        std::optional<std::int32_t>& previous,
        std::optional<std::int32_t> current,
        std::uint64_t& sequence
    );

    Process process_;
    InputState input_;
    RecoilState recoil_;
    AimState aim_;
    TargetState target_;
    TriggerState trigger_;
    Offsets offsets_{};
    bool is_valid_{};
    bool esp_active_{true};
    std::wstring memory_error_;
    std::vector<Player> players_;
    std::vector<Player> dead_players_;
    std::vector<CachedEntity> entities_;
    std::optional<BaseEntity> planted_c4_;
    std::size_t local_pawn_index_{};
    std::chrono::steady_clock::time_point last_cache_{};
    std::optional<std::int32_t> previous_hits_;
    std::optional<std::int32_t> previous_kills_;
};

} // namespace deadlocked::win32

#endif // _WIN32
