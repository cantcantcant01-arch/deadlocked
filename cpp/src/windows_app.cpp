#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>

#include "deadlocked/app_preferences.hpp"
#include "deadlocked/windows_process.hpp"

#include <array>
#include <filesystem>
#include <optional>
#include <string>

namespace {

using deadlocked::app::UiPreferences;

constexpr wchar_t kWindowClass[] = L"DeadlockedDesktopWindow";
constexpr COLORREF kDarkBackground = RGB(16, 19, 27);
constexpr COLORREF kDarkSidebar = RGB(20, 24, 33);
constexpr COLORREF kDarkPanel = RGB(27, 32, 43);
constexpr COLORREF kDarkPanelEdge = RGB(48, 57, 73);
constexpr COLORREF kDarkText = RGB(238, 242, 248);
constexpr COLORREF kDarkMuted = RGB(157, 169, 187);
constexpr COLORREF kWarning = RGB(235, 188, 112);
constexpr std::array<COLORREF, 3> kAccents{
    RGB(104, 190, 155), RGB(105, 160, 240), RGB(178, 132, 235)
};
constexpr std::array<const wchar_t*, 3> kUiFonts{
    L"Segoe UI", L"Arial", L"Consolas"
};

enum class Page { overview, preferences, about };

UiPreferences g_preferences{};
std::filesystem::path g_preferences_file;
Page g_page{Page::overview};
std::wstring g_status{L"Default preferences loaded"};
std::optional<std::uint32_t> g_cs2_pid;
bool g_window_ready{};

void update_game_process_status() {
    // Enumerate process names only; do not open CS2 or inspect its memory.
    g_cs2_pid = deadlocked::win32::Process::find_process_id(L"cs2.exe");
}

[[nodiscard]] COLORREF accent_color() noexcept {
    const auto index = g_preferences.accent_variant < kAccents.size()
        ? g_preferences.accent_variant
        : 0;
    return kAccents[index];
}

[[nodiscard]] const wchar_t* ui_font_family() noexcept {
    const auto index = g_preferences.font_variant < kUiFonts.size()
        ? g_preferences.font_variant
        : 0;
    return kUiFonts[index];
}

[[nodiscard]] COLORREF background_color() noexcept {
    return g_preferences.light_theme ? RGB(245, 247, 251) : kDarkBackground;
}

[[nodiscard]] COLORREF sidebar_color() noexcept {
    return g_preferences.light_theme ? RGB(235, 239, 245) : kDarkSidebar;
}

[[nodiscard]] COLORREF panel_color() noexcept {
    return g_preferences.light_theme ? RGB(255, 255, 255) : kDarkPanel;
}

[[nodiscard]] COLORREF panel_edge_color() noexcept {
    return g_preferences.light_theme ? RGB(214, 221, 231) : kDarkPanelEdge;
}

[[nodiscard]] COLORREF text_color() noexcept {
    return g_preferences.light_theme ? RGB(31, 40, 54) : kDarkText;
}

[[nodiscard]] COLORREF muted_color() noexcept {
    return g_preferences.light_theme ? RGB(99, 111, 128) : kDarkMuted;
}

void draw_text(
    HDC dc,
    const RECT& bounds,
    const wchar_t* value,
    int font_height,
    int font_weight,
    COLORREF color,
    UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
    HFONT font = CreateFontW(
        font_height, 0, 0, 0, font_weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, ui_font_family());
    const HGDIOBJ previous_font = SelectObject(dc, font);
    const int previous_mode = SetBkMode(dc, TRANSPARENT);
    const COLORREF previous_color = SetTextColor(dc, color);

    RECT text_bounds = bounds;
    DrawTextW(dc, value, -1, &text_bounds, format);

    SetTextColor(dc, previous_color);
    SetBkMode(dc, previous_mode);
    SelectObject(dc, previous_font);
    DeleteObject(font);
}

void fill_rect(HDC dc, const RECT& bounds, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &bounds, brush);
    DeleteObject(brush);
}

void draw_panel(HDC dc, const RECT& bounds) {
    HBRUSH brush = CreateSolidBrush(panel_color());
    HPEN pen = CreatePen(PS_SOLID, 1, panel_edge_color());
    const HGDIOBJ old_brush = SelectObject(dc, brush);
    const HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, 14, 14);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void draw_navigation_item(HDC dc, const RECT& bounds, const wchar_t* label, bool selected) {
    if (selected) {
        RECT highlight = bounds;
        highlight.right -= 14;
        fill_rect(dc, highlight, g_preferences.light_theme ? RGB(225, 233, 244) : RGB(37, 47, 59));
        RECT marker{bounds.left, bounds.top + 8, bounds.left + 3, bounds.bottom - 8};
        fill_rect(dc, marker, accent_color());
    }
    RECT text_bounds = bounds;
    text_bounds.left += 18;
    draw_text(dc, text_bounds, label, 16, selected ? FW_SEMIBOLD : FW_NORMAL,
              selected ? text_color() : muted_color());
}

void draw_action_button(HDC dc, const RECT& bounds, const wchar_t* label, COLORREF color) {
    fill_rect(dc, bounds, color);
    RECT text_bounds = bounds;
    draw_text(dc, text_bounds, label, 13, FW_BOLD, RGB(12, 19, 23));
}

void draw_toggle(HDC dc, const RECT& bounds, const wchar_t* heading,
                 const wchar_t* description, bool enabled) {
    draw_panel(dc, bounds);
    RECT title{bounds.left + 20, bounds.top + 11, bounds.right - 100, bounds.top + 37};
    RECT detail{bounds.left + 20, bounds.top + 39, bounds.right - 100, bounds.bottom - 8};
    draw_text(dc, title, heading, 16, FW_SEMIBOLD, text_color());
    draw_text(dc, detail, description, 13, FW_NORMAL, muted_color());

    RECT switch_bounds{bounds.right - 76, bounds.top + 20, bounds.right - 22, bounds.top + 48};
    const COLORREF switch_color = enabled ? accent_color() : RGB(67, 76, 91);
    HBRUSH brush = CreateSolidBrush(switch_color);
    HPEN pen = CreatePen(PS_NULL, 0, switch_color);
    const HGDIOBJ old_brush = SelectObject(dc, brush);
    const HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, switch_bounds.left, switch_bounds.top,
              switch_bounds.right, switch_bounds.bottom, 14, 14);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);

    const int knob_x = enabled ? switch_bounds.right - 24 : switch_bounds.left + 10;
    RECT knob{knob_x, switch_bounds.top + 4, knob_x + 20, switch_bounds.bottom - 4};
    HBRUSH knob_brush = CreateSolidBrush(RGB(245, 247, 250));
    const HGDIOBJ old_knob = SelectObject(dc, knob_brush);
    Ellipse(dc, knob.left, knob.top, knob.right, knob.bottom);
    SelectObject(dc, old_knob);
    DeleteObject(knob_brush);
}

void draw_page(HDC dc, const RECT& client) {
    const int content_left = 222;
    const int content_right = client.right - 32;

    if (g_page == Page::overview) {
        RECT heading{content_left, 34, content_right, 76};
        RECT subheading{content_left, 78, content_right, 108};
        draw_text(dc, heading, L"Overview", 29, FW_BOLD, text_color());
        draw_text(dc, subheading, L"Windows desktop development build", 15, FW_NORMAL, muted_color());

        const int gap = 14;
        const int card_width = (content_right - content_left - gap * 2) / 3;
        const int top = g_preferences.compact_layout ? 128 : 142;
        const int bottom = g_preferences.compact_layout ? 232 : 262;
        const std::array<const wchar_t*, 3> names{L"DESKTOP APP", L"CS2 PROCESS", L"FEATURES"};
        const wchar_t* process_status = g_cs2_pid.has_value() ? L"Detected" : L"Not detected";
        const std::array<const wchar_t*, 3> values{L"Running", process_status, L"Scaffold only"};
        const std::array<COLORREF, 3> colors{accent_color(), kWarning, kWarning};

        for (int index = 0; index < 3; ++index) {
            RECT card{
                content_left + index * (card_width + gap), top,
                content_left + index * (card_width + gap) + card_width, bottom
            };
            draw_panel(dc, card);
            RECT title{card.left + 16, card.top + 16, card.right - 12, card.top + 42};
            RECT value{card.left + 16, card.top + 52, card.right - 12, card.bottom - 12};
            draw_text(dc, title, names[index], 12, FW_BOLD, muted_color());
            draw_text(dc, value, values[index], 19, FW_SEMIBOLD, colors[index]);
        }

        if (g_preferences.show_diagnostics) {
            const int note_top = g_preferences.compact_layout ? 250 : 284;
            RECT note{content_left, note_top, content_right, client.bottom - 28};
            draw_panel(dc, note);
            RECT note_title{note.left + 20, note.top + 18, note.right - 16, note.top + 48};
            RECT note_body{note.left + 20, note.top + 56, note.right - 20, note.bottom - 18};
            draw_text(dc, note_title, L"Current milestone", 17, FW_SEMIBOLD, text_color());
            std::wstring diagnostics_text =
                L"CS2 check: Windows process list only; no game-memory access.\n";
            if (g_cs2_pid.has_value()) {
                diagnostics_text += L"Detected process ID: " + std::to_wstring(*g_cs2_pid) + L"\n";
            } else {
                diagnostics_text += L"CS2 process: Not detected\n";
            }
            diagnostics_text += L"\nUI preferences file:\n" + g_preferences_file.wstring();
            draw_text(dc, note_body, diagnostics_text.c_str(),
                      14, FW_NORMAL, muted_color(), DT_LEFT | DT_TOP | DT_WORDBREAK);
        }
        return;
    }

    if (g_page == Page::preferences) {
        RECT heading{content_left, 34, content_right, 76};
        RECT subheading{content_left, 78, content_right, 108};
        draw_text(dc, heading, L"Preferences", 29, FW_BOLD, text_color());
        draw_text(dc, subheading, L"Desktop settings save automatically", 15, FW_NORMAL, muted_color());

        RECT compact{content_left, 142, content_right, 212};
        RECT diagnostics{content_left, 226, content_right, 296};
        RECT accent{content_left, 310, content_right, 380};
        draw_toggle(dc, compact, L"Compact layout",
                    L"Use tighter spacing in the desktop interface",
                    g_preferences.compact_layout);
        draw_toggle(dc, diagnostics, L"Show diagnostics",
                    L"Show build and connection information on the overview",
                    g_preferences.show_diagnostics);

        draw_panel(dc, accent);
        RECT accent_title{accent.left + 20, accent.top + 11, accent.right - 20, accent.top + 36};
        RECT accent_detail{accent.left + 20, accent.top + 39, accent.right - 115, accent.bottom - 8};
        draw_text(dc, accent_title, L"Accent color", 16, FW_SEMIBOLD, text_color());
        const std::array<const wchar_t*, 3> accent_names{L"Mint", L"Blue", L"Violet"};
        draw_text(dc, accent_detail, accent_names[g_preferences.accent_variant],
                  13, FW_NORMAL, muted_color());
        RECT swatch{accent.right - 78, accent.top + 18, accent.right - 30, accent.bottom - 18};
        fill_rect(dc, swatch, accent_color());

        RECT font_panel{content_left, 402, content_right, 450};
        draw_panel(dc, font_panel);
        const int preference_midpoint = font_panel.left +
            (font_panel.right - font_panel.left) / 2;
        RECT font_title{font_panel.left + 20, font_panel.top + 4,
                        preference_midpoint - 10, font_panel.top + 23};
        RECT font_value{font_panel.left + 20, font_panel.top + 23,
                        preference_midpoint - 10, font_panel.bottom - 4};
        RECT theme_title{preference_midpoint + 10, font_panel.top + 4,
                         font_panel.right - 20, font_panel.top + 23};
        RECT theme_value{preference_midpoint + 10, font_panel.top + 23,
                         font_panel.right - 20, font_panel.bottom - 4};
        draw_text(dc, font_title, L"Interface font", 12, FW_BOLD, muted_color());
        draw_text(dc, font_value, kUiFonts[g_preferences.font_variant],
                  14, FW_SEMIBOLD, accent_color());
        draw_text(dc, theme_title, L"Color theme", 12, FW_BOLD, muted_color());
        draw_text(dc, theme_value, g_preferences.light_theme ? L"Light" : L"Dark",
                  14, FW_SEMIBOLD, accent_color());

        RECT profile_heading{content_left, 458, content_right, 476};
        draw_text(dc, profile_heading, L"Profile tools", 12, FW_BOLD, muted_color());
        RECT status{content_left + 128, 458, content_right, 476};
        draw_text(dc, status, g_status.c_str(), 11, FW_NORMAL, muted_color(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        constexpr int profile_button_gap = 9;
        const int profile_button_width =
            (content_right - content_left - profile_button_gap * 3) / 4;
        RECT import_button{
            content_left, 480, content_left + profile_button_width, 522
        };
        RECT export_button{
            content_left + profile_button_width + profile_button_gap, 480,
            content_left + profile_button_width * 2 + profile_button_gap, 522
        };
        RECT open_folder_button{
            content_left + profile_button_width * 2 + profile_button_gap * 2,
            480,
            content_left + profile_button_width * 3 + profile_button_gap * 2, 522
        };
        RECT reset_button{
            content_left + profile_button_width * 3 + profile_button_gap * 3,
            480, content_right, 522
        };
        draw_action_button(dc, import_button, L"Import", accent_color());
        draw_action_button(dc, export_button, L"Export", accent_color());
        draw_action_button(dc, open_folder_button, L"Open folder", accent_color());
        draw_action_button(dc, reset_button, L"Restore defaults", RGB(206, 174, 124));
        return;
    }

    RECT heading{content_left, 34, content_right, 76};
    RECT subheading{content_left, 78, content_right, 108};
    draw_text(dc, heading, L"About", 29, FW_BOLD, text_color());
    draw_text(dc, subheading, L"Project status, limitations, and keyboard shortcuts", 15, FW_NORMAL, muted_color());

    RECT body{content_left, 142, content_right, client.bottom - 28};
    draw_panel(dc, body);
    RECT body_title{body.left + 20, body.top + 20, body.right - 20, body.top + 52};
    RECT body_text{body.left + 20, body.top + 64, body.right - 20, body.bottom - 18};
    draw_text(dc, body_title, L"Development build", 18, FW_SEMIBOLD, text_color());
    draw_text(
        dc, body_text,
        L"This application is an early native Windows UI scaffold for the C++ port. "
        L"The CS2 status only checks whether cs2.exe appears in the Windows process list; "
        L"it does not open the game process or inspect its memory. The app is not a finished "
        L"CS2 client and includes no anti-cheat bypass, stealth component, or kernel driver.\n\n"
        L"Keyboard shortcuts: Ctrl+1 Overview, Ctrl+2 Preferences, Ctrl+3 About, "
        L"Ctrl+S save, Ctrl+O import profile, Ctrl+E export profile, "
        L"Ctrl+G open settings folder, Ctrl+R restore defaults, F5 refresh process status.",
        15, FW_NORMAL, muted_color(), DT_LEFT | DT_TOP | DT_WORDBREAK);
}

[[nodiscard]] std::filesystem::path preferences_path() {
    const DWORD length = GetEnvironmentVariableW(L"APPDATA", nullptr, 0);
    if (length == 0) {
        return std::filesystem::temp_directory_path() / L"Deadlocked" / L"ui.ini";
    }
    std::wstring value(length, L'\0');
    const DWORD written = GetEnvironmentVariableW(L"APPDATA", value.data(), length);
    if (written == 0 || written >= length) {
        return std::filesystem::temp_directory_path() / L"Deadlocked" / L"ui.ini";
    }
    value.resize(written);
    return std::filesystem::path(value) / L"Deadlocked" / L"ui.ini";
}

void save_preferences() {
    std::string error;
    if (deadlocked::app::save_ui_preferences(g_preferences_file, g_preferences, &error)) {
        g_status = L"Saved to your Windows AppData folder";
    } else {
        g_status = L"Could not save preferences";
        if (!error.empty()) {
            g_status += L": " + std::wstring(error.begin(), error.end());
        }
    }
}

void open_preferences_folder(HWND owner) {
    const auto folder = g_preferences_file.parent_path();
    std::error_code filesystem_error;
    std::filesystem::create_directories(folder, filesystem_error);
    if (filesystem_error) {
        g_status = L"Could not create the preferences folder";
        InvalidateRect(owner, nullptr, FALSE);
        return;
    }

    const auto result = reinterpret_cast<INT_PTR>(
        ShellExecuteW(owner, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    g_status = result > 32 ? L"Opened the preferences folder"
                           : L"Could not open the preferences folder";
    InvalidateRect(owner, nullptr, FALSE);
}

[[nodiscard]] std::filesystem::path choose_profile_path(HWND owner, bool save) {
    std::array<wchar_t, 32768> selected_path{};
    constexpr wchar_t filter[] =
        L"Deadlocked UI profile (*.ini)\0*.ini\0All files (*.*)\0*.*\0";
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = selected_path.data();
    dialog.nMaxFile = static_cast<DWORD>(selected_path.size());
    dialog.lpstrDefExt = L"ini";
    dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
        (save ? OFN_OVERWRITEPROMPT : (OFN_FILEMUSTEXIST | OFN_HIDEREADONLY));

    const BOOL accepted = save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog);
    return accepted != FALSE ? std::filesystem::path(selected_path.data())
                             : std::filesystem::path{};
}

void import_profile(HWND owner) {
    const auto selected = choose_profile_path(owner, false);
    if (selected.empty()) {
        return;
    }

    std::string error;
    const auto imported = deadlocked::app::load_ui_preferences(selected, &error);
    if (!error.empty()) {
        g_status = L"Import failed: " + std::wstring(error.begin(), error.end());
        InvalidateRect(owner, nullptr, FALSE);
        return;
    }

    constexpr std::array<const wchar_t*, 3> accent_names{
        L"Mint", L"Blue", L"Violet"
    };
    constexpr std::array<const wchar_t*, 3> page_names{
        L"Overview", L"Preferences", L"About"
    };
    std::wstring preview =
        L"Import profile: " + selected.filename().wstring() +
        L"\n\nCompact layout: " + (imported.compact_layout ? L"On" : L"Off") +
        L"\nShow diagnostics: " + (imported.show_diagnostics ? L"On" : L"Off") +
        L"\nInterface font: " + std::wstring(kUiFonts[imported.font_variant]) +
        L"\nColor theme: " + (imported.light_theme ? L"Light" : L"Dark") +
        L"\nAccent: " + std::wstring(accent_names[imported.accent_variant]) +
        L"\nStartup page: " + std::wstring(page_names[imported.last_page]) +
        L"\nWindow size: " + std::to_wstring(imported.window_width) +
        L" x " + std::to_wstring(imported.window_height) +
        L"\nWindow state: " + (imported.window_maximized ? L"Maximized" : L"Windowed") +
        L"\n\nApply these settings?";
    if (MessageBoxW(
            owner,
            preview.c_str(),
            L"Confirm profile import",
            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
        g_status = L"Profile import cancelled";
        InvalidateRect(owner, nullptr, FALSE);
        return;
    }

    g_preferences = imported;
    g_page = static_cast<Page>(g_preferences.last_page);
    g_window_ready = false;
    ShowWindow(owner, SW_RESTORE);
    SetWindowPos(
        owner, nullptr, 0, 0,
        static_cast<int>(g_preferences.window_width),
        static_cast<int>(g_preferences.window_height),
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_preferences.window_maximized) {
        ShowWindow(owner, SW_MAXIMIZE);
    }
    g_window_ready = true;
    if (deadlocked::app::save_ui_preferences(g_preferences_file, g_preferences, &error)) {
        g_status = L"Profile imported and saved";
    } else {
        g_status = L"Profile imported, but saving active settings failed";
        if (!error.empty()) {
            g_status += L": " + std::wstring(error.begin(), error.end());
        }
    }
    InvalidateRect(owner, nullptr, FALSE);
}

void export_profile(HWND owner) {
    const auto selected = choose_profile_path(owner, true);
    if (selected.empty()) {
        return;
    }

    std::string error;
    if (deadlocked::app::save_ui_preferences(selected, g_preferences, &error)) {
        g_status = L"Profile exported";
    } else {
        g_status = L"Export failed";
        if (!error.empty()) {
            g_status += L": " + std::wstring(error.begin(), error.end());
        }
    }
    InvalidateRect(owner, nullptr, FALSE);
}

void restore_default_preferences(HWND owner) {
    const int answer = MessageBoxW(
        owner,
        L"Restore all desktop UI preferences to their defaults? This will replace your saved layout, accent, page, window size, and maximized state.",
        L"Restore defaults",
        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
    if (answer != IDYES) {
        return;
    }

    g_preferences = UiPreferences{};
    g_page = Page::overview;
    g_window_ready = false;
    ShowWindow(owner, SW_RESTORE);
    SetWindowPos(
        owner, nullptr, 0, 0,
        static_cast<int>(g_preferences.window_width),
        static_cast<int>(g_preferences.window_height),
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    g_window_ready = true;
    save_preferences();
    if (g_status == L"Saved to your Windows AppData folder") {
        g_status = L"Defaults restored and saved";
    }
    InvalidateRect(owner, nullptr, FALSE);
}

void save_window_size(HWND window) {
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    if (!GetWindowPlacement(window, &placement)) {
        return;
    }

    const auto width = placement.rcNormalPosition.right - placement.rcNormalPosition.left;
    const auto height = placement.rcNormalPosition.bottom - placement.rcNormalPosition.top;
    if (width < 760 || width > 4096 || height < 540 || height > 4096) {
        return;
    }

    const auto new_width = static_cast<std::uint32_t>(width);
    const auto new_height = static_cast<std::uint32_t>(height);
    // IsZoomed is false for minimized windows, so preserve the pre-minimize state.
    const bool maximized = IsIconic(window) != FALSE
        ? g_preferences.window_maximized
        : IsZoomed(window) != FALSE;
    if (g_preferences.window_width == new_width &&
        g_preferences.window_height == new_height &&
        g_preferences.window_maximized == maximized) {
        return;
    }

    g_preferences.window_width = new_width;
    g_preferences.window_height = new_height;
    g_preferences.window_maximized = maximized;
    save_preferences();
}

[[nodiscard]] bool contains(const RECT& bounds, POINT point) noexcept {
    return point.x >= bounds.left && point.x < bounds.right &&
           point.y >= bounds.top && point.y < bounds.bottom;
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    switch (message) {
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(l_param);
        limits->ptMinTrackSize.x = 760;
        limits->ptMinTrackSize.y = 580;
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (g_window_ready && w_param != SIZE_MINIMIZED &&
            (w_param == SIZE_MAXIMIZED ||
             (w_param == SIZE_RESTORED && g_preferences.window_maximized))) {
            save_window_size(window);
        }
        return 0;
    case WM_TIMER:
        if (w_param == 1) {
            const auto previous_pid = g_cs2_pid;
            update_game_process_status();
            if (previous_pid != g_cs2_pid) {
                InvalidateRect(window, nullptr, FALSE);
            }
        }
        return 0;
    case WM_KEYDOWN: {
        const bool control_down = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (control_down && (w_param == '1' || w_param == '2' || w_param == '3')) {
            const auto selected_page = static_cast<Page>(w_param - '1');
            if (g_page != selected_page) {
                g_page = selected_page;
                g_preferences.last_page = static_cast<std::uint8_t>(g_page);
                save_preferences();
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        }
        if (control_down && w_param == 'S') {
            save_preferences();
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        if (control_down && w_param == 'O') {
            import_profile(window);
            return 0;
        }
        if (control_down && w_param == 'E') {
            export_profile(window);
            return 0;
        }
        if (control_down && w_param == 'G') {
            open_preferences_folder(window);
            return 0;
        }
        if (control_down && w_param == 'R') {
            restore_default_preferences(window);
            return 0;
        }
        if (w_param == VK_F5) {
            update_game_process_status();
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        return DefWindowProcW(window, message, w_param, l_param);
    }
    case WM_LBUTTONDOWN: {
        const POINT point{GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param)};
        if (point.x < 190) {
            const Page previous_page = g_page;
            if (point.y >= 116 && point.y < 164) {
                g_page = Page::overview;
            } else if (point.y >= 174 && point.y < 222) {
                g_page = Page::preferences;
            } else if (point.y >= 232 && point.y < 280) {
                g_page = Page::about;
            }
            if (g_page != previous_page) {
                g_preferences.last_page = static_cast<std::uint8_t>(g_page);
                save_preferences();
            }
        } else if (g_page == Page::preferences) {
            RECT compact{222, 142, 10000, 212};
            RECT diagnostics{222, 226, 10000, 296};
            RECT accent{222, 310, 10000, 380};
            RECT client{};
            GetClientRect(window, &client);
            const int preference_midpoint = 222 + (client.right - 32 - 222) / 2;
            RECT font{222, 402, preference_midpoint, 450};
            RECT theme{preference_midpoint, 402, 10000, 450};
            constexpr int profile_left = 222;
            constexpr int profile_gap = 9;
            const int profile_right = client.right - 32;
            const int profile_button_width =
                (profile_right - profile_left - profile_gap * 3) / 4;
            RECT import_bounds{
                profile_left, 480, profile_left + profile_button_width, 522
            };
            RECT export_bounds{
                profile_left + profile_button_width + profile_gap, 480,
                profile_left + profile_button_width * 2 + profile_gap, 522
            };
            RECT open_folder_bounds{
                profile_left + profile_button_width * 2 + profile_gap * 2,
                480,
                profile_left + profile_button_width * 3 + profile_gap * 2, 522
            };
            RECT reset{
                profile_left + profile_button_width * 3 + profile_gap * 3,
                480, profile_right, 522
            };
            if (contains(compact, point)) {
                g_preferences.compact_layout = !g_preferences.compact_layout;
                save_preferences();
            } else if (contains(diagnostics, point)) {
                g_preferences.show_diagnostics = !g_preferences.show_diagnostics;
                save_preferences();
            } else if (contains(accent, point)) {
                g_preferences.accent_variant =
                    static_cast<std::uint8_t>((g_preferences.accent_variant + 1) % kAccents.size());
                save_preferences();
            } else if (contains(font, point)) {
                g_preferences.font_variant = static_cast<std::uint8_t>(
                    (g_preferences.font_variant + 1) % kUiFonts.size());
                save_preferences();
            } else if (contains(theme, point)) {
                g_preferences.light_theme = !g_preferences.light_theme;
                save_preferences();
            } else if (contains(import_bounds, point)) {
                import_profile(window);
            } else if (contains(export_bounds, point)) {
                export_profile(window);
            } else if (contains(open_folder_bounds, point)) {
                open_preferences_folder(window);
            } else if (contains(reset, point)) {
                restore_default_preferences(window);
            }
        }
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        RECT client{};
        GetClientRect(window, &client);
        fill_rect(dc, client, background_color());

        RECT sidebar{0, 0, 190, client.bottom};
        fill_rect(dc, sidebar, sidebar_color());

        RECT brand_mark{26, 28, 31, 68};
        fill_rect(dc, brand_mark, accent_color());
        RECT brand{46, 23, 176, 66};
        RECT version{47, 60, 176, 84};
        draw_text(dc, brand, L"Deadlocked", 19, FW_BOLD, text_color());
        draw_text(dc, version, L"WINDOWS / C++20", 10, FW_BOLD, muted_color());

        RECT nav_overview{14, 116, 190, 164};
        RECT nav_preferences{14, 174, 190, 222};
        RECT nav_about{14, 232, 190, 280};
        draw_navigation_item(dc, nav_overview, L"Overview", g_page == Page::overview);
        draw_navigation_item(dc, nav_preferences, L"Preferences", g_page == Page::preferences);
        draw_navigation_item(dc, nav_about, L"About", g_page == Page::about);

        RECT footer{20, client.bottom - 56, 176, client.bottom - 18};
        draw_text(dc, footer, L"Development build", 11, FW_NORMAL, muted_color());

        draw_page(dc, client);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_EXITSIZEMOVE:
        save_window_size(window);
        return 0;
    case WM_DESTROY:
        save_window_size(window);
        KillTimer(window, 1);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, w_param, l_param);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    g_preferences_file = preferences_path();
    std::string load_error;
    g_preferences = deadlocked::app::load_ui_preferences(g_preferences_file, &load_error, true);
    g_page = static_cast<Page>(g_preferences.last_page);
    if (!load_error.empty()) {
        g_status = L"Could not load saved preferences; using defaults";
        g_status += L": " + std::wstring(load_error.begin(), load_error.end());
    }

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    window_class.lpszClassName = kWindowClass;

    if (RegisterClassExW(&window_class) == 0) {
        MessageBoxW(nullptr, L"Could not register the desktop window.", L"Deadlocked",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    HWND window = CreateWindowExW(
        0,
        kWindowClass,
        L"Deadlocked - Windows Development Build",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        static_cast<int>(g_preferences.window_width),
        static_cast<int>(g_preferences.window_height),
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (window == nullptr) {
        MessageBoxW(nullptr, L"Could not create the desktop window.", L"Deadlocked",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    update_game_process_status();
    SetTimer(window, 1, 1500, nullptr);
    ShowWindow(window, g_preferences.window_maximized ? SW_SHOWMAXIMIZED : show_command);
    UpdateWindow(window);
    g_window_ready = true;

    MSG message{};
    for (;;) {
        const BOOL result = GetMessageW(&message, nullptr, 0, 0);
        if (result == 0) {
            break;
        }
        if (result == -1) {
            return 1;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    return static_cast<int>(message.wParam);
}
