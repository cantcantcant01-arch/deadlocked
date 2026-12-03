#include "deadlocked/app_preferences.hpp"

#include <charconv>
#include <fstream>
#include <string_view>
#include <utility>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace deadlocked::app {
namespace {

[[nodiscard]] std::string_view trim(const std::string_view value) noexcept {
    constexpr std::string_view whitespace = " \t\r\n";
    const auto first = value.find_first_not_of(whitespace);
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

void set_error(std::string* error, std::string message) {
    if (error != nullptr) {
        *error = std::move(message);
    }
}

[[nodiscard]] bool parse_bool(const std::string_view value, bool& result) noexcept {
    if (value == "true" || value == "1") {
        result = true;
        return true;
    }
    if (value == "false" || value == "0") {
        result = false;
        return true;
    }
    return false;
}

[[nodiscard]] bool parse_bounded_u8(
    const std::string_view value,
    const std::uint8_t maximum,
    std::uint8_t& result
) noexcept {
    unsigned int parsed{};
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (error != std::errc{} || end != value.data() + value.size() || parsed > maximum) {
        return false;
    }
    result = static_cast<std::uint8_t>(parsed);
    return true;
}

[[nodiscard]] bool parse_bounded_u32(
    const std::string_view value,
    const std::uint32_t minimum,
    const std::uint32_t maximum,
    std::uint32_t& result
) noexcept {
    std::uint64_t parsed{};
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (error != std::errc{} || end != value.data() + value.size() ||
        parsed < minimum || parsed > maximum) {
        return false;
    }
    result = static_cast<std::uint32_t>(parsed);
    return true;
}

void report_invalid_preferences(
    const std::filesystem::path& file,
    std::string message,
    const bool preserve_invalid,
    std::string* error
) {
    if (preserve_invalid) {
        std::error_code filesystem_error;
        auto backup = file;
        backup += ".bak";

        std::uint32_t suffix = 1;
        while (std::filesystem::exists(backup, filesystem_error) && !filesystem_error) {
            backup = file;
            backup += ".bak." + std::to_string(suffix++);
        }

        if (!filesystem_error) {
            std::filesystem::rename(file, backup, filesystem_error);
        }

        if (!filesystem_error) {
            message += " A non-overwriting .bak backup was preserved beside the original file.";
        } else {
            message += " Could not create a backup: " + filesystem_error.message() + ".";
        }
    }

    set_error(error, std::move(message));
}

} // namespace

UiPreferences load_ui_preferences(
    const std::filesystem::path& file,
    std::string* error,
    const bool preserve_invalid
) {
    if (error != nullptr) {
        error->clear();
    }

    UiPreferences preferences{};
    std::ifstream input(file);
    if (!input.is_open()) {
        std::error_code exists_error;
        const bool exists = std::filesystem::exists(file, exists_error);
        if (exists || exists_error) {
            set_error(error, "Could not open the preferences file.");
        }
        return preferences;
    }

    const auto invalid_preferences = [&](std::string message) {
        input.close();
        report_invalid_preferences(file, std::move(message), preserve_invalid, error);
        return UiPreferences{};
    };

    bool saw_compact_layout = false;
    bool saw_show_diagnostics = false;
    bool saw_accent_variant = false;
    bool saw_last_page = false;
    bool saw_window_width = false;
    bool saw_window_height = false;
    bool saw_window_maximized = false;
    bool saw_font_variant = false;
    bool saw_light_theme = false;
    std::string line;
    std::size_t line_number{};
    while (std::getline(input, line)) {
        ++line_number;
        const auto text = trim(line);
        if (text.empty() || text.starts_with('#') || text.starts_with(';')) {
            continue;
        }

        const auto separator = text.find('=');
        if (separator == std::string_view::npos) {
            return invalid_preferences(
                "Malformed preferences entry on line " + std::to_string(line_number) + ".");
        }

        const auto key = trim(text.substr(0, separator));
        const auto value = trim(text.substr(separator + 1));
        bool valid = true;

        if (key == "compact_layout") {
            bool parsed{};
            valid = !saw_compact_layout && parse_bool(value, parsed);
            if (valid) {
                preferences.compact_layout = parsed;
                saw_compact_layout = true;
            }
        } else if (key == "show_diagnostics") {
            bool parsed{};
            valid = !saw_show_diagnostics && parse_bool(value, parsed);
            if (valid) {
                preferences.show_diagnostics = parsed;
                saw_show_diagnostics = true;
            }
        } else if (key == "accent_variant") {
            std::uint8_t parsed{};
            valid = !saw_accent_variant && parse_bounded_u8(value, 2, parsed);
            if (valid) {
                preferences.accent_variant = parsed;
                saw_accent_variant = true;
            }
        } else if (key == "last_page") {
            std::uint8_t parsed{};
            valid = !saw_last_page && parse_bounded_u8(value, 2, parsed);
            if (valid) {
                preferences.last_page = parsed;
                saw_last_page = true;
            }
        } else if (key == "window_width") {
            std::uint32_t parsed{};
            valid = !saw_window_width && parse_bounded_u32(value, 760, 4096, parsed);
            if (valid) {
                preferences.window_width = parsed;
                saw_window_width = true;
            }
        } else if (key == "window_height") {
            std::uint32_t parsed{};
            valid = !saw_window_height && parse_bounded_u32(value, 540, 4096, parsed);
            if (valid) {
                preferences.window_height = parsed;
                saw_window_height = true;
            }
        } else if (key == "window_maximized") {
            bool parsed{};
            valid = !saw_window_maximized && parse_bool(value, parsed);
            if (valid) {
                preferences.window_maximized = parsed;
                saw_window_maximized = true;
            }
        } else if (key == "font_variant") {
            std::uint8_t parsed{};
            valid = !saw_font_variant && parse_bounded_u8(value, 2, parsed);
            if (valid) {
                preferences.font_variant = parsed;
                saw_font_variant = true;
            }
        } else if (key == "light_theme") {
            bool parsed{};
            valid = !saw_light_theme && parse_bool(value, parsed);
            if (valid) {
                preferences.light_theme = parsed;
                saw_light_theme = true;
            }
        } else {
            // Ignore unknown keys so newer profile files remain forward-compatible.
            continue;
        }

        if (!valid) {
            return invalid_preferences(
                "Invalid or duplicate value for '" + std::string(key) +
                "' on line " + std::to_string(line_number) + ".");
        }
    }

    if (input.bad()) {
        set_error(error, "An error occurred while reading the preferences file.");
        return {};
    }
    return preferences;
}

bool save_ui_preferences(
    const std::filesystem::path& file,
    const UiPreferences& preferences,
    std::string* error
) {
    if (error != nullptr) {
        error->clear();
    }

    if (file.empty()) {
        set_error(error, "The preferences file path is empty.");
        return false;
    }
    if (preferences.accent_variant > 2) {
        set_error(error, "The selected accent variant is out of range.");
        return false;
    }
    if (preferences.font_variant > 2) {
        set_error(error, "The selected interface font is out of range.");
        return false;
    }
    if (preferences.last_page > 2) {
        set_error(error, "The selected desktop page is out of range.");
        return false;
    }
    if (preferences.window_width < 760 || preferences.window_width > 4096) {
        set_error(error, "The desktop window width must be between 760 and 4096 pixels.");
        return false;
    }
    if (preferences.window_height < 540 || preferences.window_height > 4096) {
        set_error(error, "The desktop window height must be between 540 and 4096 pixels.");
        return false;
    }

    std::error_code filesystem_error;
    const auto parent = file.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, filesystem_error);
        if (filesystem_error) {
            set_error(error, "Could not create the preferences directory.");
            return false;
        }
    }

    auto temporary = file;
    temporary += ".tmp";

    {
        std::ofstream output(temporary, std::ios::out | std::ios::trunc);
        if (!output.is_open()) {
            set_error(error, "Could not create a temporary preferences file.");
            return false;
        }

        output << "# Deadlocked desktop UI preferences\n"
               << "compact_layout=" << (preferences.compact_layout ? "true" : "false") << '\n'
               << "show_diagnostics=" << (preferences.show_diagnostics ? "true" : "false") << '\n'
               << "accent_variant=" << static_cast<unsigned int>(preferences.accent_variant) << '\n'
               << "last_page=" << static_cast<unsigned int>(preferences.last_page) << '\n'
               << "window_width=" << preferences.window_width << '\n'
               << "window_height=" << preferences.window_height << '\n'
               << "window_maximized=" << (preferences.window_maximized ? "true" : "false") << '\n'
               << "font_variant=" << static_cast<unsigned int>(preferences.font_variant) << '\n'
               << "light_theme=" << (preferences.light_theme ? "true" : "false") << '\n';
        output.flush();
        if (!output.good()) {
            set_error(error, "Could not write the preferences file.");
            output.close();
            std::filesystem::remove(temporary, filesystem_error);
            return false;
        }
        output.close();
        if (output.fail()) {
            set_error(error, "Could not finish writing the preferences file.");
            std::filesystem::remove(temporary, filesystem_error);
            return false;
        }
    }

#ifdef _WIN32
    if (!MoveFileExW(
            temporary.c_str(),
            file.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        set_error(error, "Could not replace the preferences file.");
        std::filesystem::remove(temporary, filesystem_error);
        return false;
    }
#else
    // POSIX rename replaces an existing destination atomically.
    std::filesystem::rename(temporary, file, filesystem_error);
    if (filesystem_error) {
        set_error(error, "Could not replace the preferences file.");
        std::filesystem::remove(temporary, filesystem_error);
        return false;
    }
#endif

    return true;
}

} // namespace deadlocked::app
