#include "DialoguePlayback.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace gts::vn
{
    bool DialoguePlayback::acceptsInput(const dialogue::DialogueRuntime& dialogue) const
    {
        return revision == dialogue.getRevision() && mode != DialogueMode::Ambient && fade == 0;
    }

    bool DialoguePlayback::autoAdvance(const dialogue::DialogueRuntime& dialogue) const
    {
        return revision == dialogue.getRevision() && mode == DialogueMode::Ambient && elapsed >= holdSeconds;
    }

    DialoguePlayback::Step
    DialoguePlayback::decide(const dialogue::DialogueRuntime& dialogue, int visibleChoice, bool continuePressed) const
    {
        const auto& choices = dialogue.getVisibleChoices();
        if (acceptsInput(dialogue))
        {
            if (visibleChoice >= 0)
                return static_cast<std::size_t>(visibleChoice) < choices.size() ? Step::Choose : Step::Wait;
            if (continuePressed && choices.empty())
                return Step::Advance;
        }
        return choices.empty() && autoAdvance(dialogue) ? Step::Advance : Step::Wait;
    }

    VNPresentationState DialoguePlayback::snapshot(const VNRuntime& view) const
    {
        auto state    = view.presentationState();
        state.fade    = fade;
        state.ambient = mode == DialogueMode::Ambient;
        return state;
    }

    void DialoguePlayback::update(VNRuntime&                       view,
                                  const dialogue::DialogueRuntime& dialogue,
                                  const DialoguePresentation&      presentation,
                                  float                            dt)
    {
        const auto& node = *dialogue.getCurrentNode();
        const auto& cue  = presentation.cue(node.id);
        const float half = cue.fadeSeconds * .5f;
        if (revision != dialogue.getRevision())
        {
            // A direct jump has no outgoing scene to fade away.
            elapsed  = revision == 0 ? half : 0;
            revision = dialogue.getRevision();
            staged   = false;
        }
        elapsed += dt;
        fade = half > 0 ? std::max(0.f, 1.f - std::abs(elapsed - half) / half) : 0;
        if (elapsed < half)
            return;

        if (!staged)
        {
            staged = true;
            mode   = cue.mode.value_or(presentation.mode);
            view.presentExternalStage();
            auto& stage = view.getStage();
            stage.clear();
            stage.useCurrentSceneAsBackground();
            if (mode == DialogueMode::VisualNovel)
            {
                const auto& layout = presentation.stages.at(cue.stage);
                if (layout.background.empty())
                    stage.useSolidBackground({0, 0, 0, 1});
                else
                    stage.useImageBackground(presentation.imagePaths.at(layout.background));

                int index = 0;
                for (const auto& portrait : layout.portraits)
                {
                    VNSprite sprite;
                    sprite.imageAsset = presentation.imagePaths.at(portrait.image);
                    sprite.position   = portrait.position;
                    sprite.size       = portrait.size;
                    sprite.zOrder     = index;
                    const auto id     = std::to_string(index);
                    const bool target = index == cue.portrait;
                    stage.showSprite(id, sprite, target ? cue.appearSeconds : 0, tween::TweenEase::EaseOutQuad);
                    if (target && cue.shakeSeconds > 0)
                        stage.shakeSprite(id, cue.shakeSeconds, cue.amplitude, cue.frequency);
                    ++index;
                }
            }
            const float speed = view.getConfig().typewriterCharactersPerSecond;
            holdSeconds       = 2.f + static_cast<float>(node.text.size()) / (speed > 0 ? std::min(speed, 18.f) : 18.f);
        }
        std::vector<VNChoiceOption> choices;
        for (const auto& choice : dialogue.getVisibleChoices())
            choices.push_back({choice.text, choice.targetNode});
        view.presentExternalDialogue(node.speaker, node.text, choices);
        view.updatePresentation(dt);
    }
} // namespace gts::vn
