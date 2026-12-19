#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "VNTypes.h"

namespace gts::vn
{
    class VNStage
    {
        public:
        void clear();

        void clearSprites();

        void useCurrentSceneAsBackground();

        void useImageBackground(const std::string& imageAsset);

        void useSolidBackground(const glm::vec4& color);

        void clearBackgroundOverride();

        void setBackground(const VNBackground& inBackground);

        const VNBackground& getBackground() const;

        void setDimming(float                 alpha,
                        float                 durationSeconds = 0.0f,
                        gts::tween::TweenEase ease            = gts::tween::TweenEase::SmoothStep);

        float getDimming() const;

        void showSprite(const std::string&    id,
                        const VNSprite&       sprite,
                        float                 durationSeconds = 0.0f,
                        gts::tween::TweenEase ease            = gts::tween::TweenEase::SmoothStep);

        void hideSprite(const std::string&    id,
                        float                 durationSeconds = 0.0f,
                        gts::tween::TweenEase ease            = gts::tween::TweenEase::SmoothStep);

        void moveSprite(const std::string&    id,
                        const glm::vec2&      position,
                        float                 durationSeconds,
                        gts::tween::TweenEase ease = gts::tween::TweenEase::SmoothStep);

        void scaleSprite(const std::string&    id,
                         const glm::vec2&      scale,
                         float                 durationSeconds,
                         gts::tween::TweenEase ease = gts::tween::TweenEase::SmoothStep);

        void fadeSprite(const std::string&    id,
                        float                 alpha,
                        float                 durationSeconds,
                        gts::tween::TweenEase ease = gts::tween::TweenEase::SmoothStep);

        void rotateSprite(const std::string&    id,
                          float                 rotation,
                          float                 durationSeconds,
                          gts::tween::TweenEase ease = gts::tween::TweenEase::SmoothStep);

        void shakeSprite(const std::string&    id,
                         float                 durationSeconds,
                         float                 amplitude = 0.012f,
                         float                 frequency = 18.0f,
                         gts::tween::TweenEase ease      = gts::tween::TweenEase::EaseOutQuad);

        void changeExpression(const std::string& id, const std::string& imageAsset, const std::string& expression = {});

        const VNSprite* findSprite(const std::string& id) const;

        bool update(float dt);

        bool hasActiveTweens() const;

        std::vector<VNSpriteView> spritesForRender() const;

        private:
        struct VNSpriteRuntime
        {
            VNSprite                     sprite;
            gts::tween::Tween<glm::vec2> position;
            gts::tween::Tween<glm::vec2> scale;
            gts::tween::Tween<float>     rotation;
            gts::tween::Tween<float>     alpha;
            gts::tween::Tween<float>     shake;
            float                        shakeAmplitude = 0.012f;
            float                        shakeFrequency = 18.0f;
            bool                         hideAfterFade  = false;

            bool hasActiveTweens() const;
        };

        VNBackground                                     background;
        std::unordered_map<std::string, VNSpriteRuntime> sprites;
        float                                            dimAlpha = 0.0f;
        gts::tween::Tween<float>                         dimTween;
    };
} // namespace gts::vn
