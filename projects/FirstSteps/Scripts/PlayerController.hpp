#pragma once

#include "akira/scene/Entity.hpp"
#include "akira/scene/Components.hpp"
#include "akira/platform/Input.hpp"
#include "akira/audio/AudioEngine.hpp"
#include "akira/core/Log.hpp"

namespace akira::scripts {

class PlayerController {
public:
    static void Update(scene::Entity player, float dt, bool moveLeft, bool moveRight, bool jumpPressed) {
        if (!player.IsValid() || !player.HasComponent<scene::Rigidbody2DComponent>()) return;

        auto& rb = player.GetComponent<scene::Rigidbody2DComponent>();
        constexpr float moveSpeed = 220.0f;
        constexpr float jumpImpulse = 420.0f;

        if (moveLeft) {
            rb.linearVelocity.x = -moveSpeed;
        } else if (moveRight) {
            rb.linearVelocity.x = moveSpeed;
        } else {
            rb.linearVelocity.x *= 0.85f;
        }

        if (jumpPressed && std::abs(rb.linearVelocity.y) < 2.0f) {
            rb.linearVelocity.y = jumpImpulse;
            audio::AudioEngine::PlayEffect(audio::SoundEffect::Jump);
        }
    }
};

} // namespace akira::scripts

