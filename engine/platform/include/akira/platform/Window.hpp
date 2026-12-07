#pragma once

#include "akira/platform/Input.hpp"
#include <string>
#include <memory>
#include <array>
#include <functional>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace akira::platform {

struct WindowConfig {
    std::string title{"AKIRA Engine"};
    uint32_t width{960};
    uint32_t height{540};
    bool vsync{true};
    bool resizable{true};
};

class Window {
public:
    explicit Window(const WindowConfig& config);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool Initialize();
    bool PollEvents();
    void SwapBuffers();
    void Close();

    [[nodiscard]] bool IsOpen() const { return m_isOpen; }
    [[nodiscard]] uint32_t GetWidth() const { return m_width; }
    [[nodiscard]] uint32_t GetHeight() const { return m_height; }
    [[nodiscard]] float GetAspectRatio() const {
        return m_height > 0 ? static_cast<float>(m_width) / static_cast<float>(m_height) : 1.0f;
    }

    [[nodiscard]] bool IsKeyDown(KeyCode key) const;
    [[nodiscard]] const MouseState& GetMouseState() const { return m_mouseState; }

    using MessageHook = std::function<bool(HWND, UINT, WPARAM, LPARAM)>;
    void SetMessageHook(MessageHook hook) { m_messageHook = std::move(hook); }

#if defined(_WIN32)
    [[nodiscard]] HWND GetHWND() const { return m_hwnd; }
    [[nodiscard]] HDC GetHDC() const { return m_hdc; }
#endif

private:
#if defined(_WIN32)
    static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    HWND m_hwnd{nullptr};
    HDC m_hdc{nullptr};
    HINSTANCE m_hinstance{nullptr};
    std::wstring m_className{L"AkiraWindowClass"};
    MessageHook m_messageHook;
#endif

    WindowConfig m_config;
    uint32_t m_width{960};
    uint32_t m_height{540};
    bool m_isOpen{false};
    std::array<bool, 512> m_keyStates{false};
    MouseState m_mouseState{};
};

} // namespace akira::platform

