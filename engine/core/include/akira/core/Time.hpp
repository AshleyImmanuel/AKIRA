#pragma once

#include <chrono>

namespace akira::core {

class Timer {
public:
    Timer() : m_startTime(std::chrono::high_resolution_clock::now()),
              m_lastFrameTime(m_startTime) {}

    void Reset() {
        m_startTime = std::chrono::high_resolution_clock::now();
        m_lastFrameTime = m_startTime;
        m_deltaTime = 0.0f;
        m_totalTime = 0.0f;
        m_frameCount = 0;
    }

    float Tick() {
        auto now = std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> delta = now - m_lastFrameTime;
        m_deltaTime = delta.count();
        m_lastFrameTime = now;

        std::chrono::duration<float> total = now - m_startTime;
        m_totalTime = total.count();
        m_frameCount++;

        return m_deltaTime;
    }

    [[nodiscard]] float DeltaTime() const { return m_deltaTime; }
    [[nodiscard]] float TotalTime() const { return m_totalTime; }
    [[nodiscard]] uint64_t FrameCount() const { return m_frameCount; }
    [[nodiscard]] float FramesPerSecond() const {
        return m_deltaTime > 0.00001f ? (1.0f / m_deltaTime) : 0.0f;
    }

private:
    std::chrono::high_resolution_clock::time_point m_startTime;
    std::chrono::high_resolution_clock::time_point m_lastFrameTime;
    float m_deltaTime{0.0f};
    float m_totalTime{0.0f};
    uint64_t m_frameCount{0};
};

} // namespace akira::core

