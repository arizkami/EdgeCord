#include "borderless.hpp"

#include <stdexcept>
#include <system_error>
#include <fstream>
#include <sstream>
#include <vector>

#include <Windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <ShlObj.h>
#include <shellapi.h>

namespace {
    // we cannot just use WS_POPUP style
    // WS_THICKFRAME: without this the window cannot be resized and so aero snap, de-maximizing and minimizing won't work
    // WS_SYSMENU: enables the context menu with the move, close, maximize, minize... commands (shift + right-click on the task bar item)
    // WS_CAPTION: enables aero minimize animation/transition
    // WS_MAXIMIZEBOX, WS_MINIMIZEBOX: enable minimize/maximize
    enum class Style : DWORD {
        windowed         = WS_OVERLAPPEDWINDOW | WS_THICKFRAME | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
        aero_borderless  = WS_POPUP            | WS_THICKFRAME | WS_CAPTION | WS_SYSMENU | WS_MAXIMIZEBOX | WS_MINIMIZEBOX,
        basic_borderless = WS_POPUP            | WS_THICKFRAME              | WS_SYSMENU | WS_MAXIMIZEBOX | WS_MINIMIZEBOX
    };

    auto maximized(HWND hwnd) -> bool {
        WINDOWPLACEMENT placement;
        if (!::GetWindowPlacement(hwnd, &placement)) {
              return false;
        }

        return placement.showCmd == SW_MAXIMIZE;
    }

    /* Adjust client rect to not spill over monitor edges when maximized.
     * rect(in/out): in: proposed window rect, out: calculated client rect
     * Does nothing if the window is not maximized.
     */
    auto adjust_maximized_client_rect(HWND window, RECT& rect) -> void {
        if (!maximized(window)) {
            return;
        }

        auto monitor = ::MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
        if (!monitor) {
            return;
        }

        MONITORINFO monitor_info{};
        monitor_info.cbSize = sizeof(monitor_info);
        if (!::GetMonitorInfoW(monitor, &monitor_info)) {
            return;
        }

        // when maximized, make the client area fill just the monitor (without task bar) rect,
        // not the whole window rect which extends beyond the monitor.
        rect = monitor_info.rcWork;
    }

    auto last_error(const std::string& message) -> std::system_error {
        return std::system_error(
            std::error_code(::GetLastError(), std::system_category()),
            message
        );
    }

    auto window_class(WNDPROC wndproc) -> const wchar_t* {
        static const wchar_t* window_class_name = [&] {
            WNDCLASSEXW wcx{};
            wcx.cbSize = sizeof(wcx);
            wcx.style = CS_HREDRAW | CS_VREDRAW;
            wcx.hInstance = nullptr;
            wcx.lpfnWndProc = wndproc;
            wcx.lpszClassName = L"BorderlessWindowClass";
            wcx.hbrBackground = ::CreateSolidBrush(RGB(0x28, 0x29, 0x2e));
            wcx.hCursor = ::LoadCursor(nullptr, IDC_ARROW);
            const ATOM result = ::RegisterClassExW(&wcx);
            if (!result) {
                throw last_error("failed to register window class");
            }
            return wcx.lpszClassName;
        }();
        return window_class_name;
    }

    auto composition_enabled() -> bool {
        BOOL composition_enabled = FALSE;
        bool success = ::DwmIsCompositionEnabled(&composition_enabled) == S_OK;
        return composition_enabled && success;
    }

    auto select_borderless_style() -> Style {
        return composition_enabled() ? Style::aero_borderless : Style::basic_borderless;
    }

    auto set_shadow(HWND handle, bool enabled) -> void {
        if (composition_enabled()) {
            static const MARGINS shadow_state[2]{ { 0,0,0,0 },{ 1,1,1,1 } };
            ::DwmExtendFrameIntoClientArea(handle, &shadow_state[enabled]);
        }
    }

    auto create_window(WNDPROC wndproc, void* userdata) -> HWND {
        // Calculate center position
        int screen_width = ::GetSystemMetrics(SM_CXSCREEN);
        int screen_height = ::GetSystemMetrics(SM_CYSCREEN);
        int window_width = 1280;
        int window_height = 720;
        int x = (screen_width - window_width) / 2;
        int y = (screen_height - window_height) / 2;
        
        auto handle = CreateWindowExW(
            0, window_class(wndproc), L"Borderless Window",
            static_cast<DWORD>(Style::aero_borderless), x, y,
            window_width, window_height, nullptr, nullptr, nullptr, userdata
        );
        if (!handle) {
            throw last_error("failed to create window");
        }
        return handle;
    }
}

BorderlessWindow::BorderlessWindow() {
    if (!create_window()) {
        throw std::runtime_error("Failed to create window");
    }
    show_window();
}

BorderlessWindow::~BorderlessWindow() {
    if (webview) {
        webview->Stop();
    }
    if (handle) {
        ::DestroyWindow(handle);
    }
}

bool BorderlessWindow::create_window() {
    handle = ::create_window(&BorderlessWindow::WndProc, this);
    return handle != nullptr;
}

void BorderlessWindow::show_window() {
    set_borderless(borderless);
    set_borderless_shadow(borderless_shadow);
    ::ShowWindow(handle, SW_SHOW);
    create_webview();
}



void BorderlessWindow::set_borderless(bool enabled) {
    Style new_style = (enabled) ? select_borderless_style() : Style::windowed;
    Style old_style = static_cast<Style>(::GetWindowLongPtrW(handle, GWL_STYLE));

    if (new_style != old_style) {
        borderless = enabled;

        ::SetWindowLongPtrW(handle, GWL_STYLE, static_cast<LONG>(new_style));

        // when switching between borderless and windowed, restore appropriate shadow state
        set_shadow(handle, borderless_shadow && (new_style != Style::windowed));

        // redraw frame
        ::SetWindowPos(handle, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE);
        ::ShowWindow(handle, SW_SHOW);
    }
}

void BorderlessWindow::set_borderless_shadow(bool enabled) {
    if (borderless) {
        borderless_shadow = enabled;
        set_shadow(handle, enabled);
    }
}

auto CALLBACK BorderlessWindow::WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) noexcept -> LRESULT {
    if (msg == WM_NCCREATE) {
        auto userdata = reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams;
        // store window instance pointer in window user data
        ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(userdata));
    }
    if (auto window_ptr = reinterpret_cast<BorderlessWindow*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA))) {
        auto& window = *window_ptr;

        switch (msg) {
            case WM_NCCALCSIZE: {
                if (wparam == TRUE && window.borderless) {
                    auto& params = *reinterpret_cast<NCCALCSIZE_PARAMS*>(lparam);
                    adjust_maximized_client_rect(hwnd, params.rgrc[0]);
                    return 0;
                }
                break;
            }
            case WM_NCHITTEST: {
                // When we have no border or title bar, we need to perform our
                // own hit testing to allow resizing and moving.
                if (window.borderless) {
                    // Get cursor position
                    POINT cursor = { GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam) };
                    ScreenToClient(hwnd, &cursor);
                    
                    // Get window dimensions
                    RECT windowRect;
                    GetClientRect(hwnd, &windowRect);
                    
                    // Define titlebar area (top 32px of window)
                    const int titlebarHeight = 32;
                    
                    // Check if cursor is in titlebar area
                    if (cursor.y >= 0 && cursor.y <= titlebarHeight && 
                        cursor.x >= 0 && cursor.x <= windowRect.right) {
                        // Check if cursor is over window controls (right 138px for 3 buttons)
                        const int controlsWidth = 138; // 46px * 3 buttons
                        if (cursor.x >= windowRect.right - controlsWidth) {
                            return HTCLIENT; // Let controls handle clicks
                        }
                        return HTCAPTION; // Enable dragging
                    }
                    
                    // Perform normal hit testing for resize borders
                    return window.hit_test(POINT{
                        GET_X_LPARAM(lparam),
                        GET_Y_LPARAM(lparam)
                    });
                }
                break;
            }
            case WM_NCACTIVATE: {
                if (!composition_enabled()) {
                    // Prevents window frame reappearing on window activation
                    // in "basic" theme, where no aero shadow is present.
                    return 1;
                }
                break;
            }

            case WM_CLOSE: {
                ::DestroyWindow(hwnd);
                return 0;
            }

            case WM_DESTROY: {
                PostQuitMessage(0);
                return 0;
            }

            case WM_TIMER: {
                if (wparam == 1) { // Our script injection timer
                    KillTimer(hwnd, 1); // Kill the timer
                    window.inject_discord_patch(); // Inject the scripts
                }
                return 0;
            }

        }
    }

    return ::DefWindowProcW(hwnd, msg, wparam, lparam);
}

auto BorderlessWindow::hit_test(POINT cursor) const -> LRESULT {
    // identify borders and corners to allow resizing the window.
    // Note: On Windows 10, windows behave differently and
    // allow resizing outside the visible window frame.
    // This implementation does not replicate that behavior.
    const POINT border{
        ::GetSystemMetrics(SM_CXFRAME) + ::GetSystemMetrics(SM_CXPADDEDBORDER),
        ::GetSystemMetrics(SM_CYFRAME) + ::GetSystemMetrics(SM_CXPADDEDBORDER)
    };
    RECT window;
    if (!::GetWindowRect(handle, &window)) {
        return HTNOWHERE;
    }

    const auto drag = borderless_drag ? HTCAPTION : HTCLIENT;

    enum region_mask {
        client = 0b0000,
        left   = 0b0001,
        right  = 0b0010,
        top    = 0b0100,
        bottom = 0b1000,
    };

    const auto result =
        left    * (cursor.x <  (window.left   + border.x)) |
        right   * (cursor.x >= (window.right  - border.x)) |
        top     * (cursor.y <  (window.top    + border.y)) |
        bottom  * (cursor.y >= (window.bottom - border.y));

    switch (result) {
        case left          : return borderless_resize ? HTLEFT        : drag;
        case right         : return borderless_resize ? HTRIGHT       : drag;
        case top           : return borderless_resize ? HTTOP         : drag;
        case bottom        : return borderless_resize ? HTBOTTOM      : drag;
        case top | left    : return borderless_resize ? HTTOPLEFT     : drag;
        case top | right   : return borderless_resize ? HTTOPRIGHT    : drag;
        case bottom | left : return borderless_resize ? HTBOTTOMLEFT  : drag;
        case bottom | right: return borderless_resize ? HTBOTTOMRIGHT : drag;
        case client        : return drag;
        default            : return HTNOWHERE;
    }
}

void BorderlessWindow::create_webview() {
    CreateCoreWebView2EnvironmentWithOptions(nullptr, nullptr, nullptr,
        Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (SUCCEEDED(result)) {
                    env->CreateCoreWebView2Controller(handle,
                        Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                            [this](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                                if (SUCCEEDED(result)) {
                                    webviewController = controller;
                                    webviewController->get_CoreWebView2(&webview);
                                    
                                    // Set transparent background
                                    wil::com_ptr<ICoreWebView2Controller2> controller2;
                                    if (SUCCEEDED(webviewController->QueryInterface(IID_PPV_ARGS(&controller2)))) {
                                        COREWEBVIEW2_COLOR transparentColor = {0, 0, 0, 0}; // ARGB: fully transparent
                                        controller2->put_DefaultBackgroundColor(transparentColor);
                                    }
                                    
                                    RECT bounds;
                                    GetClientRect(handle, &bounds);
                                    webviewController->put_Bounds(bounds);
                                    
                                    // Setup navigation completed handler to inject scripts after page loads
                                    webview->add_NavigationCompleted(
                                        Microsoft::WRL::Callback<ICoreWebView2NavigationCompletedEventHandler>(
                                            [this](ICoreWebView2* sender, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                                                BOOL success;
                                                args->get_IsSuccess(&success);
                                                if (success) {
                                                    // Wait a bit more for Discord to initialize, then inject scripts
                                                    SetTimer(handle, 1, 2000, nullptr); // 2 second delay
                                                }
                                                return S_OK;
                                            }).Get(), nullptr);
                                    
                                    webview->Navigate(L"https://discord.com/app");
                                    
                                    // Setup message handlers
                                    setup_webview_message_handlers();
                                }
                                return S_OK;
                            }).Get());
                }
                return S_OK;
            }).Get());
}

void BorderlessWindow::inject_discord_patch() {
    // First inject the main Discord patch
    std::ifstream file("app/index.js");
    if (file.is_open()) {
        std::string script((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
        file.close();
        
        // Convert to wide string
        std::vector<wchar_t> wideScript(script.size() + 1);
        MultiByteToWideChar(CP_UTF8, 0, script.c_str(), -1, wideScript.data(), static_cast<int>(wideScript.size()));
        
        // Execute the script
        webview->ExecuteScript(wideScript.data(), nullptr);
    }
    
    // Then inject the EdgeCord port
    std::ifstream edgecordFile("app/edgecord-port.js");
    if (edgecordFile.is_open()) {
        std::string edgecordScript((std::istreambuf_iterator<char>(edgecordFile)),
                                  std::istreambuf_iterator<char>());
        edgecordFile.close();
        
        // Convert to wide string
        std::vector<wchar_t> wideEdgecordScript(edgecordScript.size() + 1);
        MultiByteToWideChar(CP_UTF8, 0, edgecordScript.c_str(), -1, wideEdgecordScript.data(), static_cast<int>(wideEdgecordScript.size()));
        
        // Execute the EdgeCord port script
        webview->ExecuteScript(wideEdgecordScript.data(), nullptr);
    }
    
    // Setup message handlers for WebView2 communication
    setup_webview_message_handlers();
}

void BorderlessWindow::setup_webview_message_handlers() {
    if (!webview) return;
    
    // Add web message received event handler
    webview->add_WebMessageReceived(
        Microsoft::WRL::Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [this](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                wil::unique_cotaskmem_string message;
                args->TryGetWebMessageAsString(&message);
                if (message.get()) {
                    handle_webview_message(message.get());
                }
                return S_OK;
            }).Get(),
        nullptr);
}

void BorderlessWindow::handle_webview_message(const std::wstring& message) {
    // Parse JSON message
    try {
        // Simple JSON parsing for message type
        size_t typePos = message.find(L"\"type\":\"");
        if (typePos == std::wstring::npos) return;
        
        typePos += 8; // Skip '"type":"'
        size_t typeEnd = message.find(L'"', typePos);
        if (typeEnd == std::wstring::npos) return;
        
        std::wstring messageType = message.substr(typePos, typeEnd - typePos);
        
        // Handle different message types
        if (messageType == L"window-show") {
            ShowWindow(handle, SW_SHOW);
            SetForegroundWindow(handle);
        }
        else if (messageType == L"window-hide") {
            ShowWindow(handle, SW_HIDE);
        }
        else if (messageType == L"window-minimize") {
            minimize_window();
        }
        else if (messageType == L"window-maximize") {
            maximize_window();
        }
        else if (messageType == L"window-restore") {
            restore_window();
        }
        else if (messageType == L"window-close") {
            close_window();
        }
        else if (messageType == L"window-quit") {
            PostQuitMessage(0);
        }
        else if (messageType == L"config-changed") {
            save_window_state();
        }
        else if (messageType == L"open-storage-folder") {
            open_storage_folder();
        }
        else if (messageType == L"open-themes-folder") {
            open_themes_folder();
        }
        else if (messageType == L"copy-debug-info") {
            copy_debug_info();
        }
        else if (messageType == L"window-start-drag") {
            start_window_drag();
        }
        // Mod and theme handlers removed - vanilla Discord only
    }
    catch (...) {
        // Handle JSON parsing errors
    }
}

void BorderlessWindow::send_webview_message(const std::wstring& message) {
    if (webview) {
        webview->PostWebMessageAsString(message.c_str());
    }
}

void BorderlessWindow::minimize_window() {
    ShowWindow(handle, SW_MINIMIZE);
}

void BorderlessWindow::maximize_window() {
    if (IsZoomed(handle)) {
        ShowWindow(handle, SW_RESTORE);
    } else {
        ShowWindow(handle, SW_MAXIMIZE);
    }
}

void BorderlessWindow::restore_window() {
    ShowWindow(handle, SW_RESTORE);
}

void BorderlessWindow::close_window() {
    PostMessage(handle, WM_CLOSE, 0, 0);
}

bool BorderlessWindow::is_maximized() {
    return IsZoomed(handle) != 0;
}

bool BorderlessWindow::is_normal() {
    WINDOWPLACEMENT wp = { sizeof(wp) };
    GetWindowPlacement(handle, &wp);
    return wp.showCmd == SW_NORMAL;
}

void BorderlessWindow::save_window_state() {
    RECT rect;
    GetWindowRect(handle, &rect);
    
    std::wstring configPath = get_config_path();
    std::wstring windowStatePath = configPath + L"\\window.json";
    
    // Create JSON for window state
    std::wstring json = L"{\n";
    json += L"  \"x\": " + std::to_wstring(rect.left) + L",\n";
    json += L"  \"y\": " + std::to_wstring(rect.top) + L",\n";
    json += L"  \"width\": " + std::to_wstring(rect.right - rect.left) + L",\n";
    json += L"  \"height\": " + std::to_wstring(rect.bottom - rect.top) + L",\n";
    json += L"  \"maximized\": ";
    json += is_maximized() ? L"true" : L"false";
    json += L"\n";
    json += L"}";
    
    // Write to file
    std::wofstream file(windowStatePath);
    if (file.is_open()) {
        file << json;
        file.close();
    }
}

void BorderlessWindow::load_window_state() {
    std::wstring configPath = get_config_path();
    std::wstring windowStatePath = configPath + L"\\window.json";
    
    std::wifstream file(windowStatePath);
    if (file.is_open()) {
        std::wstring json((std::istreambuf_iterator<wchar_t>(file)),
                          std::istreambuf_iterator<wchar_t>());
        file.close();
        
        // Simple JSON parsing for window state
        // In a real implementation, you'd use a proper JSON library
        // For now, we'll use basic string parsing
        
        auto findValue = [&json](const std::wstring& key) -> int {
            std::wstring search = L"\"" + key + L"\":";
            size_t pos = json.find(search);
            if (pos != std::wstring::npos) {
                pos += search.length();
                while (pos < json.length() && (json[pos] == L' ' || json[pos] == L'\t')) pos++;
                size_t end = pos;
                while (end < json.length() && json[end] != L',' && json[end] != L'}' && json[end] != L'\n') end++;
                if (end > pos) {
                    return std::stoi(json.substr(pos, end - pos));
                }
            }
            return -1;
        };
        
        int x = findValue(L"x");
        int y = findValue(L"y");
        int width = findValue(L"width");
        int height = findValue(L"height");
        
        if (x >= 0 && y >= 0 && width > 0 && height > 0) {
            SetWindowPos(handle, nullptr, x, y, width, height, SWP_NOZORDER);
        }
    }
}

std::wstring BorderlessWindow::get_config_path() {
    wchar_t* appDataPath;
    if (SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &appDataPath) == S_OK) {
        std::wstring path = appDataPath;
        CoTaskMemFree(appDataPath);
        path += L"\\EdgeCord\\storage";
        
        // Create directory if it doesn't exist
        CreateDirectoryW(path.c_str(), nullptr);
        
        return path;
    }
    return L"";
}

// Mod and theme loading removed - vanilla Discord only

void BorderlessWindow::open_storage_folder() {
    std::wstring configPath = get_config_path();
    ShellExecuteW(nullptr, L"open", configPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void BorderlessWindow::open_themes_folder() {
    std::wstring configPath = get_config_path();
    std::wstring themesPath = configPath + L"\\..\\themes";
    CreateDirectoryW(themesPath.c_str(), nullptr);
    ShellExecuteW(nullptr, L"open", themesPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void BorderlessWindow::copy_debug_info() {
    std::wstring debugInfo = L"EdgeCord Debug Info\n";
    debugInfo += L"Version: 1.0.0-webview2\n";
    debugInfo += L"Platform: Windows\n";
    debugInfo += L"WebView2: Enabled\n";
    
    // Copy to clipboard
    if (OpenClipboard(handle)) {
        EmptyClipboard();
        
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (debugInfo.length() + 1) * sizeof(wchar_t));
        if (hMem) {
            wchar_t* pMem = static_cast<wchar_t*>(GlobalLock(hMem));
            wcscpy_s(pMem, debugInfo.length() + 1, debugInfo.c_str());
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
        
        CloseClipboard();
    }
}

void BorderlessWindow::set_always_on_top(bool flag) {
    SetWindowPos(handle, flag ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, 
                 SWP_NOMOVE | SWP_NOSIZE);
}

void BorderlessWindow::flash_frame(bool flag) {
    FLASHWINFO fwi = { sizeof(fwi) };
    fwi.hwnd = handle;
    fwi.dwFlags = flag ? FLASHW_ALL : FLASHW_STOP;
    fwi.uCount = flag ? 3 : 0;
    fwi.dwTimeout = 0;
    FlashWindowEx(&fwi);
}

void BorderlessWindow::start_window_drag() {
    // Release any existing mouse capture
    ReleaseCapture();
    
    // Send WM_NCLBUTTONDOWN message to start window dragging
    // This simulates clicking on the title bar to drag the window
    SendMessage(handle, WM_NCLBUTTONDOWN, HTCAPTION, 0);
}