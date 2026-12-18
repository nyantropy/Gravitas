#include "UiDocument.h"

#include <cstddef>
#include "UiNodeQueries.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

UiDocument::UiDocument()
{
    clear();
}

void UiDocument::clear()
{
    nodes.clear();
    layers.clear();
    visualList.primitives.clear();
    nextHandle  = 1;
    nextLayerId = UI_DEFAULT_LAYER + 1;
    dirtyFlags  = UiDirtyFlags::Structure | UiDirtyFlags::Layout | UiDirtyFlags::Visual;
    ++visualRevision;

    rootHandle = allocateNodeHandle();

    UiNode root;
    root.handle              = rootHandle;
    root.type                = UiNodeType::Container;
    root.parent              = UI_INVALID_HANDLE;
    root.state.visible       = true;
    root.state.enabled       = true;
    root.state.interactable  = false;
    root.layout.positionMode = UiPositionMode::Absolute;
    root.layout.widthMode    = UiSizeMode::Fixed;
    root.layout.heightMode   = UiSizeMode::Fixed;
    root.payload             = UiContainerData{};
    nodes.emplace(rootHandle, std::move(root));

    UiLayer defaultLayer;
    defaultLayer.id    = UI_DEFAULT_LAYER;
    defaultLayer.name  = "default";
    defaultLayer.order = 0;
    createLayerRoot(defaultLayer);
    defaultLayerRoot = defaultLayer.root;
    layers.emplace(defaultLayer.id, std::move(defaultLayer));
    sortLayerRoots();
}

UiLayerId UiDocument::createLayer(const std::string& name, int order)
{
    UiLayer layer;
    layer.id    = nextLayerId++;
    layer.name  = name;
    layer.order = order;
    createLayerRoot(layer);

    const UiLayerId id = layer.id;
    layers.emplace(id, std::move(layer));
    sortLayerRoots();
    markDirty(rootHandle, UiDirtyFlags::Structure | UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return id;
}

bool UiDocument::removeLayer(UiLayerId layerId)
{
    if (layerId == UI_INVALID_LAYER || layerId == UI_DEFAULT_LAYER)
        return false;

    auto it = layers.find(layerId);
    if (it == layers.end())
        return false;

    const UiHandle layerRoot = it->second.root;
    detachFromParent(layerRoot);
    removeNodeRecursive(layerRoot);
    layers.erase(it);
    markDirty(rootHandle, UiDirtyFlags::Structure | UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return true;
}

bool UiDocument::setLayerOrder(UiLayerId layerId, int order)
{
    auto it = layers.find(layerId);
    if (it == layers.end())
        return false;
    if (it->second.order == order)
        return true;

    it->second.order = order;
    sortLayerRoots();
    markDirty(rootHandle, UiDirtyFlags::Structure | UiDirtyFlags::Visual);
    return true;
}

bool UiDocument::setLayerState(UiLayerId layerId, const UiLayerState& state)
{
    auto it = layers.find(layerId);
    if (it == layers.end())
        return false;
    if (it->second.state == state)
        return true;

    it->second.state = state;

    UiNode* root = findNode(it->second.root);
    if (root != nullptr)
    {
        UiStateFlags rootState = root->state;
        rootState.visible      = state.visible;
        rootState.enabled      = state.inputEnabled;
        rootState.interactable = false;
        if (!state.visible || !state.inputEnabled)
        {
            rootState.hovered = false;
            rootState.focused = false;
            rootState.pressed = false;
        }
        setState(root->handle, rootState);
    }

    markDirty(rootHandle, UiDirtyFlags::Visual);
    return true;
}

UiHandle UiDocument::getLayerRoot(UiLayerId layerId) const
{
    const auto it = layers.find(layerId);
    return it == layers.end() ? UI_INVALID_HANDLE : it->second.root;
}

UiLayerId UiDocument::getNodeLayer(UiHandle handle) const
{
    const UiNode* node = findNode(handle);
    while (node != nullptr)
    {
        for (const auto& [layerId, layer] : layers)
        {
            if (layer.root == node->handle)
                return layerId;
        }

        if (node->parent == UI_INVALID_HANDLE)
            break;
        node = findNode(node->parent);
    }

    return UI_INVALID_LAYER;
}

bool UiDocument::getLayerOrder(UiLayerId layerId, int& outOrder) const
{
    const auto it = layers.find(layerId);
    if (it == layers.end())
        return false;

    outOrder = it->second.order;
    return true;
}

bool UiDocument::canRemoveNode(UiHandle handle) const
{
    return handle != UI_INVALID_HANDLE && handle != rootHandle && !isLayerRoot(handle) && findNode(handle) != nullptr;
}

bool UiDocument::isDescendantOf(UiHandle handle, UiHandle ancestor) const
{
    if (handle == UI_INVALID_HANDLE || ancestor == UI_INVALID_HANDLE)
        return false;

    const UiNode* node = findNode(handle);
    while (node != nullptr)
    {
        if (node->handle == ancestor)
            return true;

        if (node->parent == UI_INVALID_HANDLE)
            return false;

        node = findNode(node->parent);
    }

    return false;
}

std::vector<UiHandle> UiDocument::pathFromRoot(UiHandle handle) const
{
    std::vector<UiHandle> path;
    const UiNode*         node = findNode(handle);
    while (node != nullptr)
    {
        path.push_back(node->handle);
        if (node->parent == UI_INVALID_HANDLE)
            break;

        node = findNode(node->parent);
    }

    std::reverse(path.begin(), path.end());
    return path;
}

UiHandle UiDocument::createNode(UiNodeType type, UiHandle parent)
{
    const UiHandle effectiveParent = (parent == UI_INVALID_HANDLE) ? defaultLayerRoot : parent;
    if (effectiveParent == rootHandle)
        return UI_INVALID_HANDLE;
    if (findNode(effectiveParent) == nullptr)
        return UI_INVALID_HANDLE;

    UiNode node;
    node.handle = allocateNodeHandle();
    node.type   = type;
    node.parent = effectiveParent;

    switch (type)
    {
    case UiNodeType::Container:
        node.payload = UiContainerData{};
        break;
    case UiNodeType::Rect:
        node.payload = UiRectData{};
        break;
    case UiNodeType::Image:
        node.payload = UiImageData{};
        break;
    case UiNodeType::NineSlice:
        node.payload = UiNineSliceData{};
        break;
    case UiNodeType::Text:
        node.payload = UiTextData{};
        break;
    case UiNodeType::Grid:
        node.payload = UiGridData{};
        break;
    case UiNodeType::Line:
        node.payload = UiLineData{};
        break;
    case UiNodeType::Circle:
        node.payload = UiCircleData{};
        break;
    }

    const UiHandle handle = node.handle;
    nodes.emplace(handle, std::move(node));
    appendChild(effectiveParent, handle);
    markDirty(handle, UiDirtyFlags::Structure | UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return handle;
}

bool UiDocument::removeNode(UiHandle handle)
{
    if (!canRemoveNode(handle))
        return false;

    detachFromParent(handle);
    removeNodeRecursive(handle);
    markDirty(handle, UiDirtyFlags::Structure | UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return true;
}

bool UiDocument::reparentNode(UiHandle handle, UiHandle newParent)
{
    if (handle == UI_INVALID_HANDLE || handle == rootHandle || isLayerRoot(handle) || newParent == rootHandle)
    {
        return false;
    }
    if (findNode(handle) == nullptr || findNode(newParent) == nullptr)
        return false;

    detachFromParent(handle);
    nodes[handle].parent = newParent;
    appendChild(newParent, handle);
    markDirty(handle, UiDirtyFlags::Structure | UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return true;
}

UiNode* UiDocument::findNode(UiHandle handle)
{
    auto it = nodes.find(handle);
    return it == nodes.end() ? nullptr : &it->second;
}

const UiNode* UiDocument::findNode(UiHandle handle) const
{
    auto it = nodes.find(handle);
    return it == nodes.end() ? nullptr : &it->second;
}

bool UiDocument::setLayout(UiHandle handle, const UiLayoutSpec& layout)
{
    UiNode* node = findNode(handle);
    if (!node)
        return false;
    if (node->layout == layout)
        return true;

    node->layout = layout;
    markDirty(handle, UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return true;
}

bool UiDocument::setStyle(UiHandle handle, const UiStyle& style)
{
    UiNode* node = findNode(handle);
    if (!node)
        return false;
    if (node->style == style)
        return true;

    node->style = style;
    markDirty(handle, UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return true;
}

bool UiDocument::setState(UiHandle handle, const UiStateFlags& state)
{
    UiNode* node = findNode(handle);
    if (!node)
        return false;
    if (node->state == state)
        return true;

    node->state = state;
    markDirty(handle, UiDirtyFlags::Layout | UiDirtyFlags::Visual);
    return true;
}

bool UiDocument::setPayload(UiHandle handle, const UiNodePayload& payload)
{
    UiNode* node = findNode(handle);
    if (!node)
        return false;
    if (node->payload == payload)
        return true;

    node->payload                   = payload;
    const bool layoutAffectsPayload = std::holds_alternative<UiTextData>(payload) ||
                                      std::holds_alternative<UiImageData>(payload) ||
                                      std::holds_alternative<UiGridData>(payload);
    markDirty(handle, (layoutAffectsPayload ? UiDirtyFlags::Layout : UiDirtyFlags{}) | UiDirtyFlags::Visual);
    return true;
}

void UiDocument::markDirty(UiHandle /*handle*/, UiDirtyFlags flags)
{
    if (hasFlag(flags, UiDirtyFlags::Structure) || hasFlag(flags, UiDirtyFlags::Layout) ||
        hasFlag(flags, UiDirtyFlags::Visual))
    {
        ++visualRevision;
    }
    dirtyFlags |= flags;
}

void UiDocument::markSubtreeDirty(UiHandle handle, UiDirtyFlags flags)
{
    if (findNode(handle) == nullptr)
        return;
    markDirty(handle, flags);
}

void UiDocument::markAllDirty(UiDirtyFlags flags)
{
    markDirty(rootHandle, flags);
}

UiHandle UiDocument::allocateNodeHandle()
{
    return nextHandle++;
}

void UiDocument::removeNodeRecursive(UiHandle handle)
{
    const auto it = nodes.find(handle);
    if (it == nodes.end())
        return;

    const std::vector<UiHandle> children = it->second.children;
    for (UiHandle child : children)
        removeNodeRecursive(child);

    nodes.erase(handle);
}

void UiDocument::detachFromParent(UiHandle handle)
{
    UiNode* node = findNode(handle);
    if (!node || node->parent == UI_INVALID_HANDLE)
        return;

    UiNode* parent = findNode(node->parent);
    if (!parent)
        return;

    auto& children = parent->children;
    children.erase(std::remove(children.begin(), children.end(), handle), children.end());
}

void UiDocument::appendChild(UiHandle parent, UiHandle child)
{
    nodes[parent].children.push_back(child);
}

void UiDocument::sortLayerRoots()
{
    UiNode* root = findNode(rootHandle);
    if (root == nullptr)
        return;

    root->children.clear();
    root->children.reserve(layers.size());

    std::vector<const UiLayer*> sortedLayers;
    sortedLayers.reserve(layers.size());
    for (const auto& [_, layer] : layers)
        sortedLayers.push_back(&layer);

    std::sort(sortedLayers.begin(),
              sortedLayers.end(),
              [](const UiLayer* lhs, const UiLayer* rhs)
              {
                  if (lhs->order != rhs->order)
                      return lhs->order < rhs->order;
                  return lhs->id < rhs->id;
              });

    for (const UiLayer* layer : sortedLayers)
    {
        if (findNode(layer->root) != nullptr)
            root->children.push_back(layer->root);
    }
}

void UiDocument::createLayerRoot(UiLayer& layer)
{
    UiNode node;
    node.handle              = allocateNodeHandle();
    node.type                = UiNodeType::Container;
    node.parent              = rootHandle;
    node.payload             = UiContainerData{};
    node.state.visible       = layer.state.visible;
    node.state.enabled       = layer.state.inputEnabled;
    node.state.interactable  = false;
    node.layout.positionMode = UiPositionMode::Anchored;
    node.layout.widthMode    = UiSizeMode::FromAnchors;
    node.layout.heightMode   = UiSizeMode::FromAnchors;
    node.layout.anchorMin    = {0.0f, 0.0f};
    node.layout.anchorMax    = {1.0f, 1.0f};

    layer.root = node.handle;
    nodes.emplace(node.handle, std::move(node));
}

bool UiDocument::isLayerRoot(UiHandle handle) const
{
    for (const auto& [_, layer] : layers)
    {
        if (layer.root == handle)
            return true;
    }

    return false;
}

UiHandle UiDocument::getRoot() const
{
    return defaultLayerRoot;
}

UiHandle UiDocument::getDocumentRoot() const
{
    return rootHandle;
}

UiLayerId UiDocument::getDefaultLayer() const
{
    return UI_DEFAULT_LAYER;
}

const UiVisualList& UiDocument::getVisualList() const
{
    return visualList;
}

UiDirtyFlags UiDocument::getDirtyFlags() const
{
    return dirtyFlags;
}

uint64_t UiDocument::getVisualRevision() const
{
    return visualRevision;
}

std::size_t UiDocument::getNodeCount() const
{
    return nodes.size();
}
