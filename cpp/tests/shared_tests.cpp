#include "deadlocked/shared.hpp"
#include "deadlocked/math.hpp"
#include "deadlocked/config.hpp"
#include "deadlocked/constants.hpp"
#include "deadlocked/app_preferences.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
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
        10.0F, 20.0F, 30.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F
    });
    assert(transform.position.x == 10.0F);
    assert(transform.matrix.values[0] == 1.0F);
    assert(transform.matrix.values[5] == 1.0F);
    assert(transform.matrix.values[10] == 1.0F);
    assert(transform.matrix.values[12] == 10.0F);
    assert(transform.matrix.values[13] == 20.0F);
    assert(transform.matrix.values[14] == 30.0F);

    const auto half_turn = BoneTransform::from_memory({
        0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F
    });
    assert(std::abs(half_turn.matrix.values[0] + 1.0F) < 0.001F);
    assert(std::abs(half_turn.matrix.values[5] + 1.0F) < 0.001F);
    assert(std::abs(half_turn.matrix.values[10] - 1.0F) < 0.001F);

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

    const auto test_directory =
        std::filesystem::temp_directory_path() / "deadlocked-ui-preferences-test";
    const auto preferences_file = test_directory / "ui.ini";
    std::error_code filesystem_error;
    std::filesystem::remove_all(test_directory, filesystem_error);

    auto loaded_preferences = app::load_ui_preferences(preferences_file);
    assert(loaded_preferences == app::UiPreferences{});

    app::UiPreferences saved_preferences{true, false, 2, 2, 1280, 800, true, 2, true};
    std::string preferences_error;
    assert(app::save_ui_preferences(preferences_file, saved_preferences, &preferences_error));
    assert(preferences_error.empty());
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == saved_preferences);

    app::UiPreferences updated_preferences{false, true, 1, 1, 1440, 900, false, 1};
    assert(app::save_ui_preferences(preferences_file, updated_preferences, &preferences_error));
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(loaded_preferences == updated_preferences);

    // A failed temporary-file creation must not damage the last saved settings.
    auto blocked_temporary_file = preferences_file;
    blocked_temporary_file += ".tmp";
    assert(std::filesystem::create_directory(blocked_temporary_file));
    assert(!app::save_ui_preferences(
        preferences_file, saved_preferences, &preferences_error));
    assert(!preferences_error.empty());
    preferences_error.clear();
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == updated_preferences);
    std::filesystem::remove_all(blocked_temporary_file, filesystem_error);

    app::UiPreferences invalid_preferences{true, false, 3, 1};
    assert(!app::save_ui_preferences(preferences_file, invalid_preferences, &preferences_error));
    assert(!preferences_error.empty());
    preferences_error.clear();
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == updated_preferences);

    app::UiPreferences invalid_page_preferences{true, false, 1, 3, 1020, 650};
    assert(!app::save_ui_preferences(preferences_file, invalid_page_preferences, &preferences_error));
    assert(!preferences_error.empty());
    preferences_error.clear();
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == updated_preferences);

    app::UiPreferences invalid_width_preferences{true, false, 1, 1, 500, 650};
    assert(!app::save_ui_preferences(preferences_file, invalid_width_preferences, &preferences_error));
    assert(!preferences_error.empty());
    preferences_error.clear();
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == updated_preferences);

    app::UiPreferences invalid_height_preferences{true, false, 1, 1, 1020, 400};
    assert(!app::save_ui_preferences(preferences_file, invalid_height_preferences, &preferences_error));
    assert(!preferences_error.empty());
    preferences_error.clear();
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == updated_preferences);

    app::UiPreferences invalid_font_preferences{true, false, 1, 1, 1020, 650, false, 3};
    assert(!app::save_ui_preferences(preferences_file, invalid_font_preferences, &preferences_error));
    assert(!preferences_error.empty());
    preferences_error.clear();
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == updated_preferences);

    assert(!app::save_ui_preferences({}, updated_preferences, &preferences_error));
    assert(!preferences_error.empty());
    preferences_error.clear();
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert(loaded_preferences == updated_preferences);

    const auto assert_invalid_backup_contents = [](const std::filesystem::path& backup_path) {
        std::ifstream backup_file(backup_path);
        assert(backup_file.is_open());
        std::string line;
        assert(std::getline(backup_file, line) && line == "accent_variant=1");
        assert(std::getline(backup_file, line) && line == "accent_variant=2");
        assert(!std::getline(backup_file, line));
    };

    {
        std::ofstream duplicate_file(preferences_file, std::ios::trunc);
        assert(duplicate_file.is_open());
        duplicate_file << "accent_variant=1\n"
                       << "accent_variant=2\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error, true);
    assert(!preferences_error.empty());
    assert(preferences_error.find("non-overwriting .bak backup") != std::string::npos);
    assert(loaded_preferences == app::UiPreferences{});
    assert(!std::filesystem::exists(preferences_file));
    assert(std::filesystem::exists(test_directory / "ui.ini.bak"));
    assert_invalid_backup_contents(test_directory / "ui.ini.bak");
    preferences_error.clear();

    {
        std::ofstream repeated_invalid_file(preferences_file, std::ios::trunc);
        assert(repeated_invalid_file.is_open());
        repeated_invalid_file << "accent_variant=1\n"
                              << "accent_variant=2\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error, true);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    assert(std::filesystem::exists(test_directory / "ui.ini.bak.1"));
    assert_invalid_backup_contents(test_directory / "ui.ini.bak");
    assert_invalid_backup_contents(test_directory / "ui.ini.bak.1");
    preferences_error.clear();

    {
        std::ofstream invalid_dimensions_file(preferences_file, std::ios::trunc);
        assert(invalid_dimensions_file.is_open());
        invalid_dimensions_file << "window_width=500\n"
                                << "window_height=768\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    assert(std::filesystem::exists(preferences_file));
    preferences_error.clear();

    {
        std::ofstream invalid_file(preferences_file, std::ios::trunc);
        assert(invalid_file.is_open());
        invalid_file << "compact_layout=perhaps\n"
                     << "show_diagnostics=false\n"
                     << "accent_variant=99\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    {
        std::ofstream malformed_file(preferences_file, std::ios::trunc);
        assert(malformed_file.is_open());
        malformed_file << "this-is-not-a-setting\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    {
        std::ofstream duplicate_maximized_file(preferences_file, std::ios::trunc);
        assert(duplicate_maximized_file.is_open());
        duplicate_maximized_file << "window_maximized=true\n"
                                 << "window_maximized=false\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    {
        std::ofstream invalid_maximized_file(preferences_file, std::ios::trunc);
        assert(invalid_maximized_file.is_open());
        invalid_maximized_file << "window_maximized=maybe\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    {
        std::ofstream compatible_file(preferences_file, std::ios::trunc);
        assert(compatible_file.is_open());
        compatible_file << "# comments and unknown future keys are allowed\n"
                        << "future_setting=enabled\n"
                        << " compact_layout = 1 \n"
                        << "show_diagnostics = false\n"
                        << "accent_variant = 2\n"
                        << "last_page = 2\n"
                        << "window_width = 1366\n"
                        << "window_height = 768\n"
                        << "window_maximized = true\n"
                        << "font_variant = 2\n"
                        << "light_theme = true\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert((loaded_preferences == app::UiPreferences{true, false, 2, 2, 1366, 768, true, 2, true}));

    {
        std::ofstream legacy_file(preferences_file, std::ios::trunc);
        assert(legacy_file.is_open());
        legacy_file << "compact_layout=true\n"
                    << "show_diagnostics=false\n"
                    << "accent_variant=1\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(preferences_error.empty());
    assert((loaded_preferences == app::UiPreferences{true, false, 1, 0, 1020, 650, false}));

    {
        std::ofstream invalid_font_file(preferences_file, std::ios::trunc);
        assert(invalid_font_file.is_open());
        invalid_font_file << "font_variant=3\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    {
        std::ofstream duplicate_font_file(preferences_file, std::ios::trunc);
        assert(duplicate_font_file.is_open());
        duplicate_font_file << "font_variant=1\n"
                            << "font_variant=2\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    {
        std::ofstream invalid_theme_file(preferences_file, std::ios::trunc);
        assert(invalid_theme_file.is_open());
        invalid_theme_file << "light_theme=maybe\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    {
        std::ofstream duplicate_theme_file(preferences_file, std::ios::trunc);
        assert(duplicate_theme_file.is_open());
        duplicate_theme_file << "light_theme=true\n"
                             << "light_theme=false\n";
    }
    loaded_preferences = app::load_ui_preferences(preferences_file, &preferences_error);
    assert(!preferences_error.empty());
    assert(loaded_preferences == app::UiPreferences{});
    preferences_error.clear();

    std::filesystem::remove_all(test_directory, filesystem_error);
    return 0;
}
