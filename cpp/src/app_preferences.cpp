#include "deadlocked/app_preferences.hpp"

#include <charconv>
#include <fstream>
#include <string_view>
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

void set_error(std::string* error, const char* message) {
    if (error != nullptr) {
        *error = message;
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

[[nodiscard]] bool parse_accent(const std::string_view value, std::uint8_t& result) noexcept {
    unsigned int parsed{};
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (error != std::errc{} || end != value.data() + value.size() || parsed > 2) {
        return false;
    }
    result = static_cast<std::uint8_t>(parsed);
    return true;
}

} // namespace

UiPreferences load_ui_preferences(const std::filesystem::path& file, std::string* error) {
    if (error != nullptr) {
        error->clear();
    }

    UiPreferences preferences{};
    std::ifstream input(file);
    if (!input.is_open()) {
        std::error_code exists_error;
        if (std::filesystem::exists(file, exists_error) && !exists_error) {
            set_error(error, "Could not open the preferences file.");
        }
        return preferences;
    }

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
            continue;
        }

        const auto key = trim(text.substr(0, separator));
        const auto value = trim(text.substr(separator + 1));
        if (key == "compact_layout") {
            bool parsed{};
            if (parse_bool(value, parsed)) {
                preferences.compact_layout = parsed;
            }
        } else if (key == "show_diagnostics") {
            bool parsed{};
            if (parse_bool(value, parsed)) {
                preferences.show_diagnostics = parsed;
            }
        } else if (key == "accent_variant") {
            std::uint8_t parsed{};
            if (parse_accent(value, parsed)) {
                preferences.accent_variant = parsed;
            }
        }
    }

    if (input.bad()) {
        set_error(error, "An error occurred while reading the preferences file.");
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

    if (preferences.accent_variant > 2) {
        set_error(error, "The selected accent variant is out of range.");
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
               << "accent_variant=" << static_cast<unsigned int>(preferences.accent_variant) << '\n';
        output.flush();
        if (!output.good()) {
            set_error(error, "Could not write the preferences file.");
            output.close();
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
    std::filesystem::rename(temporary, file, filesystem_error);
    if (filesystem_error) {
        filesystem_error.clear();
        std::filesystem::remove(file, filesystem_error);
        filesystem_error.clear();
        std::filesystem::rename(temporary, file, filesystem_error);
    }
    if (filesystem_error) {
        set_error(error, "Could not replace the preferences file.");
        std::filesystem::remove(temporary, filesystem_error);
        return false;
    }
#endif

    return true;
}

} // namespace deadlocked::app
