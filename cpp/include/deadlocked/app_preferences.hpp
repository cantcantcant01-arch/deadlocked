#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace deadlocked::app {

struct UiPreferences {
    bool compact_layout{};
    bool show_diagnostics{true};
    std::uint8_t accent_variant{};
    // Page values: 0 = Overview, 1 = Preferences, 2 = About.
    std::uint8_t last_page{};
    std::uint32_t window_width{1020};
    std::uint32_t window_height{650};
    bool window_maximized{};
    // 0 = Segoe UI, 1 = Arial, 2 = Consolas.
    std::uint8_t font_variant{};
    // false = Dark (default), true = Light.
    bool light_theme{};

    friend constexpr bool operator==(const UiPreferences&, const UiPreferences&) = default;
};

[[nodiscard]] UiPreferences load_ui_preferences(
    const std::filesystem::path& file,
    std::string* error = nullptr,
    bool preserve_invalid = false
);

[[nodiscard]] bool save_ui_preferences(
    const std::filesystem::path& file,
    const UiPreferences& preferences,
    std::string* error = nullptr
);

} // namespace deadlocked::app
