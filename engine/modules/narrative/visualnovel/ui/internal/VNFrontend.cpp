#include "VNFrontend.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "ECSWorld.h"
#include "UiControllerContext.h"
#include "UiLayout.h"
#include "UiSystem.h"
#include "VNDialogueUi.h"
#include "VNFrontendStateComponent.h"

namespace gts::vn
{
    namespace
    {
        UiRect interactionSlotBounds(const VNOverlaySlotLayout& slot)
        {
            const float width  = std::max(0.0f, slot.width.value);
            const float height = std::max(0.0f, slot.height.value);

            float x = slot.margin.left;
            if (slot.horizontalAlignment == UiLayoutAlignment::End)
                x = 1.0f - slot.margin.right - width;
            else if (slot.horizontalAlignment == UiLayoutAlignment::Center)
                x = 0.5f - width * 0.5f + (slot.margin.left - slot.margin.right) * 0.5f;

            float y = slot.margin.top;
            if (slot.verticalAlignment == UiLayoutAlignment::End)
                y = 1.0f - slot.margin.bottom - height;
            else if (slot.verticalAlignment == UiLayoutAlignment::Center)
                y = 0.5f - height * 0.5f + (slot.margin.top - slot.margin.bottom) * 0.5f;

            return UiRect{x, y, width, height};
        }

    } // namespace

    VNFrontend::VNFrontend(VNDialogueUiConfig inConfig) : config(std::move(inConfig)) {}

    int VNFrontend::consumeSelectedChoice(const EcsControllerContext& ctx, bool acceptChoices)
    {
        // Optional borrow for this call; the world owns its UI service.
        UiSystem* const ui = gts::ui::controllerContext(ctx).ui;
        if (!uiBuilt && ui != nullptr)
        {
            UiMountDesc desc;
            desc.name             = "vn-dialogue";
            dialogueCompositionId = ui->mountComposition(std::make_unique<VNDialogueUi>(config, presentation), desc);
            if (dialogueCompositionId != UI_INVALID_COMPOSITION)
            {
                const UiSurfaceId surface = ui->compositionSurface(dialogueCompositionId);
                const auto&       layout  = config.profile.interactionLayout;
                interactionLayerId        = ui->createLayer(surface, "interaction-frontend-view", 300);
                if (interactionLayerId != UI_INVALID_LAYER)
                {
                    UiMountDesc interactionSlotDesc;
                    interactionSlotDesc.name             = "interaction-slot";
                    interactionSlotDesc.attachment.layer = interactionLayerId;
                    interactionSlotMountId               = ui->createMount(surface, interactionSlotDesc);

                    const UiHandle interactionRoot = ui->mountRoot(surface, interactionSlotMountId);
                    if (interactionRoot != UI_INVALID_HANDLE)
                    {
                        const UiRect rect = interactionSlotBounds(layout.interactionSlot);
                        UiLayoutSpec slotLayout;
                        slotLayout.positionMode = UiPositionMode::Anchored;
                        slotLayout.widthMode    = UiSizeMode::FromAnchors;
                        slotLayout.heightMode   = UiSizeMode::FromAnchors;
                        slotLayout.anchorMin    = {std::clamp(rect.x, 0.0f, 1.0f), std::clamp(rect.y, 0.0f, 1.0f)};
                        slotLayout.anchorMax    = {std::clamp(rect.x + rect.width, 0.0f, 1.0f),
                                                   std::clamp(rect.y + rect.height, 0.0f, 1.0f)};
                        ui->setLayout(surface, interactionRoot, slotLayout);
                        ui->setStyleClass(surface, interactionRoot, VNThemeClass::InteractionSlot);
                        ui->setState(surface,
                                     interactionRoot,
                                     UiStateFlags{.visible = true, .enabled = true, .interactable = false});
                    }
                }

                modalLayerId = ui->createLayer(surface, "interaction-modal-slot", 400);
                if (modalLayerId != UI_INVALID_LAYER)
                {
                    UiMountDesc modalSlotDesc;
                    modalSlotDesc.name             = "interaction-modal-slot";
                    modalSlotDesc.attachment.layer = modalLayerId;
                    modalSlotMountId               = ui->createMount(surface, modalSlotDesc);
                }
                uiBuilt = true;
            }
        }

        if (!ctx.world.hasAny<VNFrontendStateComponent>())
            ctx.world.createSingleton<VNFrontendStateComponent>();

        VNFrontendStateComponent& state = ctx.world.getSingleton<VNFrontendStateComponent>();
        state.mounted                   = uiBuilt && ui != nullptr;
        state.surface              = ui == nullptr ? UI_DEFAULT_SURFACE : ui->compositionSurface(dialogueCompositionId);
        state.composition          = dialogueCompositionId;
        state.interactionLayer     = interactionLayerId;
        state.interactionSlotMount = interactionSlotMountId;
        state.interactionSlotRoot  = ui == nullptr || interactionSlotMountId == UI_INVALID_MOUNT
                                         ? UI_INVALID_HANDLE
                                         : ui->mountRoot(state.surface, interactionSlotMountId);
        state.interactionSlot      = interactionSlotBounds(config.profile.interactionLayout.interactionSlot);
        state.modalLayer           = modalLayerId;
        state.modalSlotMount       = modalSlotMountId;
        state.modalSlotRoot        = ui == nullptr || modalSlotMountId == UI_INVALID_MOUNT
                                         ? UI_INVALID_HANDLE
                                         : ui->mountRoot(state.surface, modalSlotMountId);

        if (!acceptChoices || ui == nullptr || dialogueCompositionId == UI_INVALID_COMPOSITION)
            return -1;

        if (auto* composition = dynamic_cast<VNDialogueUi*>(ui->findComposition(dialogueCompositionId)))
            return composition->consumeClickedChoiceIndex();
        return -1;
    }

    void VNFrontend::present(const EcsControllerContext& ctx, VNPresentationState inPresentation)
    {
        presentation       = std::move(inPresentation);
        UiSystem* const ui = gts::ui::controllerContext(ctx).ui;
        if (ui != nullptr && uiBuilt)
            ui->updateComposition(dialogueCompositionId);
    }
} // namespace gts::vn
