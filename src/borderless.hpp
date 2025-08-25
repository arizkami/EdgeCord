#pragma once

#include <Windows.h>
#include <wrl.h>
#include <wil/com.h>
#include "WebView2.h"

class BorderlessWindow {
public:
    BorderlessWindow();
    ~BorderlessWindow();
    
    bool create_window();
    void show_window();
    void run();
    auto set_borderless(bool enabled) -> void;
    auto set_borderless_shadow(bool enabled) -> void;
    auto create_webview() -> void;

private:
    void inject_discord_patch();
    void setup_webview_message_handlers();
    void handle_webview_message(const std::wstring& message);
    void send_webview_message(const std::wstring& message);
    
    // Window management
    void minimize_window();
    void maximize_window();
    void restore_window();
    void close_window();
    bool is_maximized();
    bool is_normal();
    
    // Configuration management
    void save_window_state();
    void load_window_state();
    std::wstring get_config_path();
    
    // Theme and mod management removed - vanilla Discord only
    
    // System integration
    void open_storage_folder();
    void open_themes_folder();
    void copy_debug_info();
    void set_always_on_top(bool flag);
    void flash_frame(bool flag);
    void start_window_drag();
    
    static auto CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) noexcept -> LRESULT;
    auto hit_test(POINT cursor) const -> LRESULT;

    bool borderless        = true; // is the window currently borderless
    bool borderless_resize = true; // should the window allow resizing by dragging the borders while borderless
    bool borderless_drag   = true; // should the window allow moving my dragging the client area
    bool borderless_shadow = true; // should the window display a native aero shadow while borderless

    HWND handle;
    wil::com_ptr<ICoreWebView2Controller> webviewController;
    wil::com_ptr<ICoreWebView2> webview;
};