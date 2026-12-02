#include "deadlocked/shared.hpp"
#include "deadlocked/math.hpp"
#include "deadlocked/config.hpp"
#include "deadlocked/constants.hpp"

#include <cassert>
#include <cmath>
#include <string_view>

int main() {
    using namespace deadlocked;

    assert(is_playing(Team::terrorist));
    assert(is_playing(Team::counter_terrorist));
    assert(!is_playing(Team::spectator));
    assert(team_from_u8(2).value() == Team::terrorist);
    assert(!team_from_u8(9).has_value());

    assert(weapon_from_index(7) == Weapon::ak47);
    assert(weapon_from_index(9) == Weapon::awp);
    assert(weapon_from_index(507) == Weapon::knife_karambit);
    assert(weapon_from_index(65535) == Weapon::none);

    assert(weapon_class(Weapon::awp) == WeaponClass::sniper);
    assert(weapon_class(Weapon::ak47) == WeaponClass::rifle);
    assert(weapon_class(Weapon::flashbang) == WeaponClass::grenade);
    assert(weapon_class(Weapon::taser) == WeaponClass::utility);
    assert(std::string_view(weapon_name(Weapon::desert_eagle)) == "Desert Eagle");
    assert(weapon_icon(Weapon::ak47) == 0xE008);

    assert(bone_connections.size() == 18);
    assert(chicken_bone_connections.size() == 22);

    Data data{};
    assert(data.window_size.x == 1.0F);
    assert(data.weapon == Weapon::none);

    const auto angles = math::angles_from_vector({1.0F, 1.0F, 0.0F});
    assert(std::abs(angles.x) < 0.001F);
    assert(std::abs(angles.y - 45.0F) < 0.001F);
    assert(std::abs(math::angles_to_fov({0.0F, 179.0F}, {0.0F, -179.0F}) - 2.0F) < 0.001F);

    Vec2 clamped{120.0F, 190.0F};
    math::clamp_angles(clamped);
    assert(std::abs(clamped.x - 89.0F) < 0.001F);
    assert(std::abs(clamped.y + 170.0F) < 0.001F);

    const auto sphere = math::ray_sphere_distance(
        {0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F},
        {0.0F, 0.0F, 5.0F}, 1.0F
    );
    assert(sphere && std::abs(*sphere - 4.0F) < 0.001F);

    const auto box = math::ray_box_distance(
        {0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F},
        {-1.0F, -1.0F, 4.0F}, {1.0F, 1.0F, 6.0F}
    );
    assert(box && std::abs(*box - 4.0F) < 0.001F);

    data.view_matrix = Mat4::identity();
    data.window_size = {800.0F, 600.0F};
    const auto screen = math::world_to_screen({0.0F, 0.0F, 0.0F}, data);
    assert(screen && std::abs(screen->x - 400.5F) < 0.001F);
    assert(std::abs(screen->y - 300.5F) < 0.001F);

    const auto transform = BoneTransform::from_memory({
        10.0F, 20.0F, 30.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F
    });
    assert(transform.position.x == 10.0F);
    assert(transform.matrix.values[0] == 1.0F);
    assert(transform.matrix.values[5] == 1.0F);
    assert(transform.matrix.values[10] == 1.0F);
    assert(transform.matrix.values[12] == 10.0F);
    assert(transform.matrix.values[13] == 20.0F);
    assert(transform.matrix.values[14] == 30.0F);

    const Config config{};
    assert(cs2::process_name == L"cs2.exe");
    assert(cs2::libraries.size() == 7);
    assert(cs2::default_fov == 90);
    assert(config.fps == 120);
    assert(config.font == Font::fira_sans);
    assert(config.player.enabled);
    assert(config.aim.aimbot_hotkey == KeyCode::mouse5);
    assert(config.aim.weapons.size() > 60);
    assert(config.hud.hitmarker.enabled);
    assert(config.radar.enabled);
    static_assert(static_cast<std::uint16_t>(KeyCode::num0) == 1);
    static_assert(static_cast<std::uint16_t>(KeyCode::x) == 34);
    static_assert(static_cast<std::uint16_t>(KeyCode::mouse_wheel_down) == 323);
    assert(weapon_config(config.aim, Weapon::ak47).aimbot.enabled);
    return 0;
}
