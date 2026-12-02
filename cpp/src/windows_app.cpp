#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace {

constexpr wchar_t kWindowClass[] = L"DeadlockedDesktopWindow";
constexpr COLORREF kBackground = RGB(16, 19, 27);
constexpr COLORREF kPanel = RGB(27, 32, 43);
constexpr COLORREF kPanelEdge = RGB(48, 57, 73);
constexpr COLORREF kText = RGB(238, 242, 248);
constexpr COLORREF kMuted = RGB(157, 169, 187);
constexpr COLORREF kAccent = RGB(104, 190, 155);
constexpr COLORREF kWarning = RGB(235, 188, 112);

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
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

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

void draw_card(
    HDC dc,
    int left,
    int top,
    int right,
    int bottom,
    const wchar_t* heading,
    const wchar_t* detail,
    COLORREF detail_color) {
    HBRUSH brush = CreateSolidBrush(kPanel);
    HPEN pen = CreatePen(PS_SOLID, 1, kPanelEdge);
    const HGDIOBJ previous_brush = SelectObject(dc, brush);
    const HGDIOBJ previous_pen = SelectObject(dc, pen);

    RoundRect(dc, left, top, right, bottom, 16, 16);

    SelectObject(dc, previous_pen);
    SelectObject(dc, previous_brush);
    DeleteObject(pen);
    DeleteObject(brush);

    RECT heading_bounds{left + 20, top + 18, right - 18, top + 48};
    RECT detail_bounds{left + 20, top + 54, right - 18, bottom - 16};
    draw_text(dc, heading_bounds, heading, 17, FW_SEMIBOLD, kMuted);
    draw_text(dc, detail_bounds, detail, 22, FW_SEMIBOLD, detail_color);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    switch (message) {
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(l_param);
        limits->ptMinTrackSize.x = 720;
        limits->ptMinTrackSize.y = 520;
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);

        RECT client{};
        GetClientRect(window, &client);
        HBRUSH background = CreateSolidBrush(kBackground);
        FillRect(dc, &client, background);
        DeleteObject(background);

        RECT accent_bar{32, 30, 38, 88};
        HBRUSH accent = CreateSolidBrush(kAccent);
        FillRect(dc, &accent_bar, accent);
        DeleteObject(accent);

        RECT title{58, 26, client.right - 32, 66};
        RECT subtitle{60, 66, client.right - 32, 98};
        draw_text(dc, title, L"Deadlocked", 31, FW_BOLD, kText);
        draw_text(dc, subtitle, L"Windows desktop shell  /  C++20 development build",
                  16, FW_NORMAL, kMuted);

        RECT section{34, 120, client.right - 34, 150};
        draw_text(dc, section, L"BUILD STATUS", 15, FW_BOLD, kMuted);

        const int left = 34;
        const int gap = 16;
        const int right = client.right - 34;
        const int card_width = (right - left - gap * 2) / 3;
        const int card_top = 160;
        const int card_bottom = 284;

        draw_card(dc, left, card_top, left + card_width, card_bottom,
                  L"WINDOWS APP", L"Running", kAccent);
        draw_card(dc, left + card_width + gap, card_top,
                  left + card_width * 2 + gap, card_bottom,
                  L"GAME LINK", L"Not connected", kWarning);
        draw_card(dc, left + (card_width + gap) * 2, card_top, right, card_bottom,
                  L"FEATURE STATUS", L"Development", kWarning);

        const int info_top = 310;
        HBRUSH info_brush = CreateSolidBrush(kPanel);
        HPEN info_pen = CreatePen(PS_SOLID, 1, kPanelEdge);
        const HGDIOBJ old_brush = SelectObject(dc, info_brush);
        const HGDIOBJ old_pen = SelectObject(dc, info_pen);
        RoundRect(dc, left, info_top, right, client.bottom - 34, 16, 16);
        SelectObject(dc, old_pen);
        SelectObject(dc, old_brush);
        DeleteObject(info_pen);
        DeleteObject(info_brush);

        RECT info_heading{left + 22, info_top + 18, right - 20, info_top + 48};
        RECT info_body{left + 22, info_top + 56, right - 24, client.bottom - 58};
        draw_text(dc, info_heading, L"WHAT THIS BUILD DOES", 17, FW_SEMIBOLD, kText);
        draw_text(
            dc,
            info_body,
            L"This is the first native Windows window for the C++ port. It confirms that "
            L"the desktop application starts, but it is only a UI scaffold. It does not "
            L"attach to CS2, read or change game memory, draw an in-game overlay, or "
            L"implement gameplay features yet.",
            17,
            FW_NORMAL,
            kMuted,
            DT_LEFT | DT_TOP | DT_WORDBREAK);

        EndPaint(window, &paint);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, w_param, l_param);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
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
        940,
        610,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (window == nullptr) {
        MessageBoxW(nullptr, L"Could not create the desktop window.", L"Deadlocked",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(window, show_command);
    UpdateWindow(window);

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
