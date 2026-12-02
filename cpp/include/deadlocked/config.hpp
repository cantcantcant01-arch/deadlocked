#pragma once

#include "deadlocked/shared.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace deadlocked {

struct Color {
    std::uint8_t r{}, g{}, b{}, a{255};

    [[nodiscard]] static constexpr Color rgb(
        std::uint8_t red, std::uint8_t green, std::uint8_t blue
    ) noexcept { return {red, green, blue, 255}; }

    [[nodiscard]] static constexpr Color rgba(
        std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha
    ) noexcept { return {red, green, blue, alpha}; }
};

namespace colors {
inline constexpr Color backdrop = Color::rgb(24, 24, 28);
inline constexpr Color base = Color::rgb(30, 30, 35);
inline constexpr Color highlight = Color::rgb(50, 50, 60);
inline constexpr Color subtext = Color::rgb(140, 140, 140);
inline constexpr Color text = Color::rgb(255, 255, 255);
inline constexpr Color red = Color::rgb(240, 100, 100);
inline constexpr Color orange = Color::rgb(240, 140, 90);
inline constexpr Color yellow = Color::rgb(240, 200, 120);
inline constexpr Color green = Color::rgb(160, 240, 130);
inline constexpr Color teal = Color::rgb(80, 200, 200);
inline constexpr Color blue = Color::rgb(100, 150, 240);
inline constexpr Color purple = Color::rgb(180, 120, 240);
}

enum class Font : std::uint8_t {
    dm_sans, fira_sans, inter, nunito, ubuntu, jetbrains_mono
};

enum class KeyCode : std::uint16_t {
    none = 0,
    num0 = 1, num1, num2, num3, num4, num5, num6, num7, num8, num9,
    a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w, x, y, z,
    space = 66, backspace, tab,
    escape = 71, insert = 73, delete_key, home, end,
    left_shift = 80, left_alt = 82, left_control = 84,
    mouse_left = 317, mouse_right, mouse_middle, mouse4, mouse5, mouse_wheel_up, mouse_wheel_down
};

enum class KeyMode : std::uint8_t { hold, toggle };
enum class TargetingMode : std::uint8_t { fov, distance };

struct AimbotConfig {
    bool enable_override{};
    bool enabled{true};
    KeyMode mode{KeyMode::hold};
    bool target_friendlies{};
    bool distance_adjusted_fov{true};
    std::int32_t start_bullet{};
    bool visibility_check{true};
    bool flash_check{true};
    float fov{2.5F};
    float smooth{5.0F};
    float inertia{1.0F};
    float prediction_time{0.05F};
    std::vector<Bones> bones{
        Bones::head, Bones::neck, Bones::spine4, Bones::spine3,
        Bones::spine2, Bones::spine1, Bones::hip
    };
    TargetingMode targeting_mode{TargetingMode::fov};
    bool penetration_check{};
    std::uint32_t minimum_penetration_damage{50};
};

struct RcsConfig {
    bool enable_override{};
    bool enabled{};
    Vec2 strength{0.5F, 0.5F};
};

struct TriggerbotConfig {
    bool enable_override{};
    bool enabled{};
    std::uint64_t delay_min{100};
    std::uint64_t delay_max{200};
    std::uint64_t shot_duration{200};
    KeyMode mode{KeyMode::hold};
    bool flash_check{true};
    bool scope_check{true};
    bool velocity_check{true};
    float velocity_threshold{100.0F};
    bool head_only{};
    bool penetration_check{};
    std::uint32_t minimum_penetration_damage{50};
};

struct WeaponConfig {
    AimbotConfig aimbot;
    RcsConfig rcs;
    TriggerbotConfig triggerbot;

    [[nodiscard]] static WeaponConfig enabled(bool value);
};

struct GrenadeAlignConfig {
    bool enabled{};
    KeyCode hotkey{KeyCode::none};
    float fov{10.0F};
    float smooth{25.0F};
};

struct AimConfig {
    KeyCode aimbot_hotkey{KeyCode::mouse5};
    KeyCode triggerbot_hotkey{KeyCode::mouse4};
    GrenadeAlignConfig grenade_align;
    WeaponConfig global;
    std::unordered_map<Weapon, WeaponConfig> weapons;
    AimConfig();
};

enum class DrawMode : std::uint8_t { none, health, color, player_color };
enum class SnaplineMode : std::uint8_t { none, health, distance, color, player_color };
enum class SnaplineAnchor : std::uint8_t { center, bottom };
enum class SnaplineTarget : std::uint8_t { position, head };
enum class BoxMode : std::uint8_t { gap, full };
enum class ModelRenderMode : std::uint8_t { filled, wireframe };
enum class VisibilityMode : std::uint8_t { all, invisible_only, visible_only };

struct SoundConfig {
    bool enabled{};
    float footstep_diameter{2000.0F};
    float gunshot_diameter{3000.0F};
    float weapon_diameter{1000.0F};
    float fadeout_start{1.0F};
    float fadeout_duration{1.0F};
    bool show_visible{true};
};

struct PlayerConfig {
    bool enabled{true};
    bool chicken{true};
    KeyCode esp_hotkey{KeyCode::x};
    bool show_friendlies{};
    DrawMode draw_box{DrawMode::color};
    BoxMode box_mode{BoxMode::gap};
    Color box_visible_color{Color::rgb(0, 255, 255)};
    Color box_invisible_color{Color::rgb(255, 0, 0)};
    SnaplineMode snaplines{SnaplineMode::none};
    Color snapline_color{Color::rgba(128, 0, 128, 127)};
    SnaplineAnchor snapline_anchor{SnaplineAnchor::center};
    SnaplineTarget snapline_target{SnaplineTarget::position};
    float snapline_radius_gap{20.0F};
    DrawMode draw_skeleton{DrawMode::health};
    Color skeleton_color{Color::rgb(255, 255, 255)};
    DrawMode draw_model{DrawMode::health};
    ModelRenderMode model_mode{ModelRenderMode::filled};
    Color model_visible_color{Color::rgba(0, 255, 255, 127)};
    Color model_invisible_color{Color::rgba(255, 0, 0, 127)};
    bool head_circle{true};
    bool health_bar{true};
    bool armor_bar{true};
    bool player_name{true};
    bool weapon_icon{true};
    bool tool_tags{true};
    bool armor_tags{true};
    VisibilityMode visibility{VisibilityMode::all};
    SoundConfig sound;
};

enum class TextPosition : std::uint8_t {
    top_left, top_center, top_right,
    center_left, center, center_right,
    bottom_left, bottom_center, bottom_right
};
enum class TextAlign : std::uint8_t {
    left_top, left_center, left_bottom,
    center_top, center_center, center_bottom,
    right_top, right_center, right_bottom
};

struct TextCategory {
    float font_size{16.0F};
    Color color{colors::text};
    bool use_player_color{};
    TextPosition position{TextPosition::center};
    TextAlign align{TextAlign::center_center};

    TextCategory() = default;
    TextCategory(float size, Color text_color, TextPosition text_position, TextAlign text_align)
        : font_size(size), color(text_color), position(text_position), align(text_align) {}
};

struct OverlayTextConfig {
    TextCategory status_text{16.0F, colors::text, TextPosition::center, TextAlign::left_top};
    TextCategory player_name{14.0F, colors::text, TextPosition::top_right, TextAlign::left_top};
    TextCategory player_armor_tags{20.0F, colors::text, TextPosition::top_right, TextAlign::left_top};
    TextCategory player_tool_tags{20.0F, colors::text, TextPosition::top_right, TextAlign::left_top};
    TextCategory weapon_icon{20.0F, colors::text, TextPosition::bottom_center, TextAlign::center_top};
    TextCategory ammo_text{16.0F, colors::text, TextPosition::bottom_center, TextAlign::center_top};
    TextCategory weapon_name{16.0F, colors::text, TextPosition::center, TextAlign::center_center};
    TextCategory bomb_timer{24.0F, colors::text, TextPosition::center, TextAlign::center_center};
    TextCategory grenade_name{16.0F, colors::text, TextPosition::center, TextAlign::center_center};
    TextCategory grenade_lineup{14.0F, colors::text, TextPosition::center, TextAlign::center_top};
    TextCategory keybind_list{16.0F, colors::text, TextPosition::center_left, TextAlign::left_top};
    TextCategory spectator_list{16.0F, colors::text, TextPosition::center_left, TextAlign::left_top};
};

enum class BombRenderMode : std::uint8_t { default_mode, gradient, custom_colors };
struct BombConfig {
    bool enabled{true};
    BombRenderMode render_mode{BombRenderMode::default_mode};
    Color not_defusable_color{Color::rgb(255, 0, 0)};
    Color defusable_with_kit_color{Color::rgb(255, 255, 0)};
    Color defusable_without_kit_color{Color::rgb(0, 255, 255)};
    Color successfully_defused_color{Color::rgb(0, 255, 0)};
    Color defuse_failed_color{Color::rgb(255, 0, 0)};
};

enum class HitmarkerSound : std::uint8_t {
    beep, bell, bullet_casing, click, clink, knife_impact,
    rubber_tire, water_drip, wood, custom
};
struct HitmarkerConfig {
    bool enabled{true};
    float duration{0.5F};
    float line_length{7.0F};
    float line_width{2.0F};
    float gap{5.0F};
    Color color{Color::rgb(255, 255, 255)};
    Color kill_color{Color::rgb(255, 0, 0)};
    bool hit_sound_enabled{true};
    bool kill_sound_enabled{true};
    HitmarkerSound hit_sound{HitmarkerSound::beep};
    HitmarkerSound kill_sound{HitmarkerSound::rubber_tire};
    std::string hit_custom_sound_path;
    std::string kill_custom_sound_path;
    float hit_volume{1.0F};
    float kill_volume{1.0F};
};

struct CrosshairConfig {
    bool enabled{true};
    Color color{Color::rgb(255, 255, 255)};
    float line_length{50.0F};
    float line_width{2.0F};
    float gap{20.0F};
};

struct TrailConfig {
    bool enabled{true};
    bool inferno_poly{true};
    Color smoke{Color::rgb(0, 255, 0)};
    Color molotov{Color::rgb(255, 128, 128)};
    Color incendiary{Color::rgb(255, 128, 128)};
    Color flash{Color::rgb(0, 255, 255)};
    Color he{Color::rgb(255, 0, 0)};
    Color decoy{Color::rgb(128, 0, 128)};
};

struct BvhDebugConfig {
    bool enabled{};
    bool visible_only{true};
    float range{500.0F};
};

struct HudConfig {
    BombConfig bomb;
    HitmarkerConfig hitmarker;
    bool fov_circle{};
    CrosshairConfig sniper_crosshair;
    bool dropped_weapons{true};
    bool keybind_list{};
    bool spectator_list{};
    TrailConfig grenade_trails;
    bool text_outline{true};
    float line_width{2.0F};
    bool debug{};
    BvhDebugConfig bvh_debug;
    OverlayTextConfig overlay_text;
};

struct UnsafeConfig {
    bool no_flash{};
    float max_flash_alpha{127.0F};
    bool fov_changer{};
    std::uint32_t desired_fov{90};
    bool no_smoke{};
    bool change_smoke_color{};
    Color smoke_color{colors::red};
};

struct RadarConfig {
    bool enabled{true};
    std::string url{"relay.avitrano.com"};
};

struct Config {
    AimConfig aim;
    PlayerConfig player;
    HudConfig hud;
    UnsafeConfig misc;
    RadarConfig radar;
    Color accent_color{colors::blue};
    std::uint32_t fps{120};
    Font font{Font::fira_sans};
};

[[nodiscard]] const WeaponConfig& weapon_config(const AimConfig& config, Weapon weapon) noexcept;

} // namespace deadlocked
