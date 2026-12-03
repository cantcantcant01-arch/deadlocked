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

    friend constexpr bool operator==(const UiPreferences&, const UiPreferences&) = default;
};

[[nodiscard]] UiPreferences load_ui_preferences(
    const std::filesystem::path& file,
    std::string* error = nullptr
);

[[nodiscard]] bool save_ui_preferences(
    const std::filesystem::path& file,
    const UiPreferences& preferences,
    std::string* error = nullptr
);

} // namespace deadlocked::app
