#include "VNFrontend.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "ECSWorld.hpp"
#include "UiControllerContext.h"
#include "UiSystem.h"
#include "VNDialogueComposition.h"
#include "VNFrontendStateComponent.h"

namespace gts::vn
{
    VNFrontend::VNFrontend(VNDialogueUiConfig inConfig) : config(std::move(inConfig)) {}

    int VNFrontend::consumeSelectedChoice(const EcsControllerContext& ctx, bool acceptChoices)
    {
        UiSystem* const ui = gts::ui::controllerContext(ctx).ui;
        mountIfNeeded(ctx.world, ui);
        writeFrontendState(ctx.world, ui);
        if (!acceptChoices)
            return -1;

        if (VNDialogueComposition* composition = dialogueComposition(ui))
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

    void VNFrontend::mountIfNeeded(ECSWorld& world, UiSystem* ui)
    {
        if (uiBuilt || ui == nullptr)
            return;

        UiMountDesc desc;
        desc.name = "vn-dialogue";
        dialogueCompositionId =
            ui->mountComposition(std::make_unique<VNDialogueComposition>(config, presentation), desc);
        if (dialogueCompositionId == UI_INVALID_COMPOSITION)
            return;

        const UiSurfaceId         surface = ui->compositionSurface(dialogueCompositionId);
        const VNInteractionLayout layout  = resolveVNInteractionLayout(config.profile);

        interactionLayerId = ui->createLayer(surface, "interaction-frontend-view", 300);
        if (interactionLayerId != UI_INVALID_LAYER)
        {
            UiMountDesc interactionSlotDesc;
            interactionSlotDesc.name             = "interaction-slot";
            interactionSlotDesc.attachment.layer = interactionLayerId;
            interactionSlotMountId               = ui->createMount(surface, interactionSlotDesc);

            const UiHandle interactionRoot = ui->mountRoot(surface, interactionSlotMountId);
            if (interactionRoot != UI_INVALID_HANDLE)
            {
                ui->setLayout(surface, interactionRoot, slotLayout(layout.interactionSlot));
                ui->setStyleClass(surface, interactionRoot, VNThemeClass::InteractionSlot);
                ui->setState(
                    surface, interactionRoot, UiStateFlags{.visible = true, .enabled = true, .interactable = false});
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
        writeFrontendState(world, ui);
    }

    UiLayoutSpec VNFrontend::slotLayout(const VNOverlaySlotLayout& slot)
    {
        const UiRect rect = vnCompatibilityRectFromOverlaySlot(slot);
        UiLayoutSpec layout;
        layout.positionMode = UiPositionMode::Anchored;
        layout.widthMode    = UiSizeMode::FromAnchors;
        layout.heightMode   = UiSizeMode::FromAnchors;
        layout.anchorMin    = {std::clamp(rect.x, 0.0f, 1.0f), std::clamp(rect.y, 0.0f, 1.0f)};
        layout.anchorMax = {std::clamp(rect.x + rect.width, 0.0f, 1.0f), std::clamp(rect.y + rect.height, 0.0f, 1.0f)};
        return layout;
    }

    VNDialogueComposition* VNFrontend::dialogueComposition(UiSystem* ui) const
    {
        if (ui == nullptr || dialogueCompositionId == UI_INVALID_COMPOSITION)
            return nullptr;

        return dynamic_cast<VNDialogueComposition*>(ui->findComposition(dialogueCompositionId));
    }

    void VNFrontend::writeFrontendState(ECSWorld& world, UiSystem* ui) const
    {
        if (!world.hasAny<VNFrontendStateComponent>())
            world.createSingleton<VNFrontendStateComponent>();

        VNFrontendStateComponent& state = world.getSingleton<VNFrontendStateComponent>();
        state.mounted                   = uiBuilt && ui != nullptr;
        state.surface              = ui == nullptr ? UI_DEFAULT_SURFACE : ui->compositionSurface(dialogueCompositionId);
        state.composition          = dialogueCompositionId;
        state.interactionLayer     = interactionLayerId;
        state.interactionSlotMount = interactionSlotMountId;
        state.interactionSlotRoot  = ui == nullptr || interactionSlotMountId == UI_INVALID_MOUNT
                                         ? UI_INVALID_HANDLE
                                         : ui->mountRoot(state.surface, interactionSlotMountId);
        state.interactionSlot =
            vnCompatibilityRectFromOverlaySlot(resolveVNInteractionLayout(config.profile).interactionSlot);
        state.modalLayer     = modalLayerId;
        state.modalSlotMount = modalSlotMountId;
        state.modalSlotRoot  = ui == nullptr || modalSlotMountId == UI_INVALID_MOUNT
                                   ? UI_INVALID_HANDLE
                                   : ui->mountRoot(state.surface, modalSlotMountId);
    }

} // namespace gts::vn
