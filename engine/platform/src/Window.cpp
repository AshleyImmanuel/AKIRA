#include "akira/platform/Window.hpp"
#include "akira/core/Log.hpp"

#if defined(_WIN32)

namespace akira::platform {

static KeyCode TranslateVirtualKey(WPARAM vk) {
    switch (vk) {
        case VK_ESCAPE: return KeyCode::Escape;
        case VK_SPACE:  return KeyCode::Space;
        case VK_RETURN: return KeyCode::Enter;
        case VK_LEFT:   return KeyCode::Left;
        case VK_RIGHT:  return KeyCode::Right;
        case VK_UP:     return KeyCode::Up;
        case VK_DOWN:   return KeyCode::Down;
        case 'W':       return KeyCode::W;
        case 'A':       return KeyCode::A;
        case 'S':       return KeyCode::S;
        case 'D':       return KeyCode::D;
        case 'R':       return KeyCode::R;
        case VK_F1:     return KeyCode::F1;
        case VK_F2:     return KeyCode::F2;
        case VK_F3:     return KeyCode::F3;
        case VK_F4:     return KeyCode::F4;
        case VK_F5:     return KeyCode::F5;
        default:        return KeyCode::Unknown;
    }
}

Window::Window(const WindowConfig& config)
    : m_config(config), m_width(config.width), m_height(config.height) {
    m_hinstance = GetModuleHandleW(nullptr);
}

Window::~Window() {
    Close();
}

bool Window::Initialize() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = StaticWndProc;
    wc.hInstance = m_hinstance;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = m_className.c_str();

    if (!RegisterClassExW(&wc)) {
        DWORD err = GetLastError();
        if (err != ERROR_CLASS_ALREADY_EXISTS) {
            core::Logger::Error("Failed to register Win32 window class (Error: {})", err);
            return false;
        }
    }

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    if (m_config.resizable) {
        style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
    }

    RECT rect{0, 0, static_cast<LONG>(m_width), static_cast<LONG>(m_height)};
    AdjustWindowRect(&rect, style, FALSE);

    int windowWidth = rect.right - rect.left;
    int windowHeight = rect.bottom - rect.top;

    int screenX = (GetSystemMetrics(SM_CXSCREEN) - windowWidth) / 2;
    int screenY = (GetSystemMetrics(SM_CYSCREEN) - windowHeight) / 2;

    int wideLen = MultiByteToWideChar(CP_UTF8, 0, m_config.title.c_str(), -1, nullptr, 0);
    std::wstring wideTitle(wideLen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, m_config.title.c_str(), -1, wideTitle.data(), wideLen);

    m_hwnd = CreateWindowExW(
        0,
        m_className.c_str(),
        wideTitle.c_str(),
        style,
        screenX, screenY,
        windowWidth, windowHeight,
        nullptr, nullptr,
        m_hinstance,
        this
    );

    if (!m_hwnd) {
        core::Logger::Error("Failed to create Win32 window");
        return false;
    }

    m_hdc = GetDC(m_hwnd);
    if (!m_hdc) {
        core::Logger::Error("Failed to acquire Device Context (HDC)");
        return false;
    }

    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);
    SetForegroundWindow(m_hwnd);
    SetFocus(m_hwnd);

    m_isOpen = true;
    core::Logger::Info("Native Win32 Window initialized: {}x{} (\"{}\")", m_width, m_height, m_config.title);
    return true;
}

bool Window::PollEvents() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            m_isOpen = false;
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return m_isOpen;
}

void Window::SwapBuffers() {
    if (m_hdc) {
        ::SwapBuffers(m_hdc);
    }
}

void Window::Close() {
    if (m_hwnd) {
        if (m_hdc) {
            ReleaseDC(m_hwnd, m_hdc);
            m_hdc = nullptr;
        }
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    m_isOpen = false;
}

bool Window::IsKeyDown(KeyCode key) const {
    auto idx = static_cast<size_t>(key);
    return idx < m_keyStates.size() ? m_keyStates[idx] : false;
}

LRESULT CALLBACK Window::StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Window* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<Window*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->WndProc(hwnd, msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT Window::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (m_messageHook && m_messageHook(hwnd, msg, wParam, lParam)) {
        return 0;
    }

    switch (msg) {
        case WM_CLOSE:
            m_isOpen = false;
            return 0;

        case WM_DESTROY:
            m_isOpen = false;
            PostQuitMessage(0);
            return 0;

        case WM_SIZE: {
            m_width = LOWORD(lParam);
            m_height = HIWORD(lParam);
            return 0;
        }

        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            KeyCode key = TranslateVirtualKey(wParam);
            if (key != KeyCode::Unknown) {
                m_keyStates[static_cast<size_t>(key)] = true;
            }
            return 0;
        }

        case WM_KEYUP:
        case WM_SYSKEYUP: {
            KeyCode key = TranslateVirtualKey(wParam);
            if (key != KeyCode::Unknown) {
                m_keyStates[static_cast<size_t>(key)] = false;
            }
            return 0;
        }

        case WM_KILLFOCUS: {
            m_keyStates.fill(false);
            m_mouseState.leftButton = false;
            m_mouseState.rightButton = false;
            m_mouseState.middleButton = false;
            return 0;
        }

        case WM_MOUSEMOVE: {
            m_mouseState.x = static_cast<int>(static_cast<int16_t>(LOWORD(lParam)));
            m_mouseState.y = static_cast<int>(static_cast<int16_t>(HIWORD(lParam)));
            return 0;
        }

        case WM_LBUTTONDOWN:
            m_mouseState.leftButton = true;
            return 0;
        case WM_LBUTTONUP:
            m_mouseState.leftButton = false;
            return 0;

        case WM_RBUTTONDOWN:
            m_mouseState.rightButton = true;
            return 0;
        case WM_RBUTTONUP:
            m_mouseState.rightButton = false;
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace akira::platform

#endif
