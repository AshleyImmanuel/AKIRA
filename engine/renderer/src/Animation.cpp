#include "akira/renderer/Animation.hpp"
#include "akira/core/Log.hpp"

namespace akira::renderer {

void AnimationPlayer::AddClip(const AnimationClip& clip) {
    m_clips[clip.GetName()] = clip;
}

bool AnimationPlayer::Play(const std::string& clipName) {
    auto it = m_clips.find(clipName);
    if (it == m_clips.end()) {
        core::Logger::Warn("AnimationClip '{}' not found in player", clipName);
        return false;
    }

    if (m_currentClipName != clipName || !m_isPlaying) {
        m_currentClipName = clipName;
        m_currentFrameIndex = 0;
        m_frameTimer = 0.0f;
        m_isPlaying = true;

        const auto* frame = GetCurrentFrame();
        if (frame && !frame->eventTag.empty() && m_onEvent) {
            m_onEvent(frame->eventTag);
        }
    }
    return true;
}

void AnimationPlayer::Stop() {
    m_isPlaying = false;
    m_frameTimer = 0.0f;
    m_currentFrameIndex = 0;
}

void AnimationPlayer::Update(float deltaTime) {
    if (!m_isPlaying) return;

    auto it = m_clips.find(m_currentClipName);
    if (it == m_clips.end()) return;

    const auto& clip = it->second;
    if (clip.GetFrameCount() == 0) return;

    m_frameTimer += deltaTime;
    const auto& currentFrame = clip.GetFrames()[m_currentFrameIndex];

    if (m_frameTimer >= currentFrame.duration) {
        m_frameTimer -= currentFrame.duration;
        m_currentFrameIndex++;

        if (m_currentFrameIndex >= clip.GetFrameCount()) {
            if (clip.IsLooping()) {
                m_currentFrameIndex = 0;
            } else {
                m_currentFrameIndex = clip.GetFrameCount() - 1;
                m_isPlaying = false;
            }
        }

        const auto& newFrame = clip.GetFrames()[m_currentFrameIndex];
        if (!newFrame.eventTag.empty() && m_onEvent) {
            m_onEvent(newFrame.eventTag);
        }
    }
}

const AnimationFrame* AnimationPlayer::GetCurrentFrame() const {
    auto it = m_clips.find(m_currentClipName);
    if (it != m_clips.end() && !it->second.GetFrames().empty()) {
        return &it->second.GetFrames()[m_currentFrameIndex];
    }
    return nullptr;
}

} // namespace akira::renderer

