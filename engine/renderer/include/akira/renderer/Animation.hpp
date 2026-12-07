#pragma once

#include "akira/core/Math.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>

namespace akira::renderer {

struct AnimationFrame {
    core::Vec2 uvMin{0.0f, 0.0f};
    core::Vec2 uvMax{1.0f, 1.0f};
    float duration{0.1f};
    std::string eventTag;
};

class AnimationClip {
public:
    AnimationClip() = default;
    explicit AnimationClip(std::string name, bool looping = true)
        : m_name(std::move(name)), m_isLooping(looping) {}

    void AddFrame(const AnimationFrame& frame) {
        m_frames.push_back(frame);
        m_totalDuration += frame.duration;
    }

    [[nodiscard]] const std::string& GetName() const { return m_name; }
    [[nodiscard]] bool IsLooping() const { return m_isLooping; }
    [[nodiscard]] float GetTotalDuration() const { return m_totalDuration; }
    [[nodiscard]] size_t GetFrameCount() const { return m_frames.size(); }
    [[nodiscard]] const std::vector<AnimationFrame>& GetFrames() const { return m_frames; }

private:
    std::string m_name;
    std::vector<AnimationFrame> m_frames;
    float m_totalDuration{0.0f};
    bool m_isLooping{true};
};

using AnimationEventCallback = std::function<void(const std::string&)>;

class AnimationPlayer {
public:
    AnimationPlayer() = default;

    void AddClip(const AnimationClip& clip);
    bool Play(const std::string& clipName);
    void Stop();
    void Update(float deltaTime);

    [[nodiscard]] const AnimationFrame* GetCurrentFrame() const;
    [[nodiscard]] bool IsPlaying() const { return m_isPlaying; }
    [[nodiscard]] const std::string& GetCurrentClipName() const { return m_currentClipName; }

    void SetEventCallback(AnimationEventCallback cb) { m_onEvent = std::move(cb); }

private:
    std::unordered_map<std::string, AnimationClip> m_clips;
    std::string m_currentClipName;
    size_t m_currentFrameIndex{0};
    float m_frameTimer{0.0f};
    bool m_isPlaying{false};
    AnimationEventCallback m_onEvent;
};

} // namespace akira::renderer

