#include "UiPanelSkinNode.h"

#include "UiWidget.h"
#include "UiSystem.h"

namespace gts::ui
{
    UiPanelSkinNodeHandles
    UiPanelSkinNode::build(UiSystem& ui, UiHandle parent, const UiLayoutSpec& layout, bool interactable)
    {
        UiPanelSkinNodeHandles handles;

        handles.root = ui.createNode(UiNodeType::Container, parent);
        ui.setLayout(handles.root, layout);
        setNodeState(ui, handles.root, true, interactable);

        handles.solid = ui.createNode(UiNodeType::Rect, handles.root);
        ui.setLayout(handles.solid, fillLayout());
        setNodeState(ui, handles.solid, false, false);

        handles.image = ui.createNode(UiNodeType::Image, handles.root);
        ui.setLayout(handles.image, fillLayout());
        setNodeState(ui, handles.image, false, false);

        handles.nineSlice = ui.createNode(UiNodeType::NineSlice, handles.root);
        ui.setLayout(handles.nineSlice, fillLayout());
        setNodeState(ui, handles.nineSlice, false, false);

        handles.content = ui.createNode(UiNodeType::Container, handles.root);
        ui.setLayout(handles.content, fillLayout());
        setNodeState(ui, handles.content, true, false);

        return handles;
    }

    void UiPanelSkinNode::destroy(UiSystem& ui, UiPanelSkinNodeHandles& handles)
    {
        if (handles.root != UI_INVALID_HANDLE)
            ui.removeNode(handles.root);

        handles = UiPanelSkinNodeHandles{};
    }

    void UiPanelSkinNode::setLayout(UiSystem& ui, const UiPanelSkinNodeHandles& handles, const UiLayoutSpec& layout)
    {
        ui.setLayout(handles.root, layout);
    }

    void UiPanelSkinNode::setState(UiSystem& ui, const UiPanelSkinNodeHandles& handles, bool visible, bool interactable)
    {
        setNodeState(ui, handles.root, visible, interactable);
        setNodeState(ui, handles.content, visible, false);
    }

    void UiPanelSkinNode::applySkin(UiSystem& ui, const UiPanelSkinNodeHandles& handles, const UiPanelSkin& skin)
    {
        const bool showSolid     = skin.type == UiPanelSkinType::SolidColor;
        const bool showImage     = skin.type == UiPanelSkinType::Image && !skin.imageAsset.empty();
        const bool showNineSlice = skin.type == UiPanelSkinType::NineSlice && !skin.imageAsset.empty();

        setNodeState(ui, handles.solid, showSolid, false);
        setNodeState(ui, handles.image, showImage, false);
        setNodeState(ui, handles.nineSlice, showNineSlice, false);

        if (showSolid)
            ui.setPayload(handles.solid, UiRectData{skin.color});

        if (showImage)
        {
            UiImageData image;
            image.imageAsset = skin.imageAsset;
            image.tint       = skin.tint;
            ui.setPayload(handles.image, image);
        }

        if (showNineSlice)
        {
            UiNineSliceData nineSlice;
            nineSlice.imageAsset = skin.imageAsset;
            nineSlice.tint       = skin.tint;
            nineSlice.slice      = skin.slice;
            ui.setPayload(handles.nineSlice, nineSlice);
        }

        UiLayoutSpec contentLayout = fillLayout();
        contentLayout.padding      = skin.contentPadding;
        ui.setLayout(handles.content, contentLayout);
    }

    void
    UiPanelSkinNode::applyStateSkin(UiSystem& ui, const UiPanelSkinNodeHandles& handles, const UiPanelStateSkin& skin)
    {
        const UiNode* node = ui.findNode(handles.root);
        if (node == nullptr)
            return;

        applySkin(ui, handles, resolvePanelSkin(skin, node->state));
    }

    void UiPanelSkinNode::setNodeState(UiSystem& ui, UiHandle handle, bool visible, bool interactable)
    {
        UiWidgetContext context(ui);
        setWidgetState(context, handle, visible, visible, interactable);
    }
} // namespace gts::ui
