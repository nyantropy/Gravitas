#include "UiSurface.h"
#include "UiNodeQueries.h"

#include <algorithm>

UiSurface::UiSurface()
{
    reset(UI_INVALID_SURFACE, UiSurfaceDesc{});
}

UiSurface::UiSurface(UiSurfaceId inSurfaceId, const UiSurfaceDesc& desc)
{
    reset(inSurfaceId, desc);
}

void UiSurface::reset(UiSurfaceId inSurfaceId, const UiSurfaceDesc& desc)
{
    surfaceId   = inSurfaceId;
    const auto& output = documentState.surfaceMetrics().output();
    documentState.setSurfaceMetrics(UiSurfaceMetrics(output.width, output.height, desc.rect));
    surfaceDesc = desc;
    if (surfaceDesc.name.empty())
        surfaceDesc.name = surfaceId == UI_DEFAULT_SURFACE ? "default-screen" : "surface";
    themeState = defaultUiTheme();

    clear();
}

void UiSurface::clear()
{
    documentState.clear();
    focusState.clear();
    modalState.clear();
    mountState.reset(documentState);
    dragDropState.clear();
    navigationState.clear();
    animationState.clear();
    accessibilityState.clear();
    bindingState.clear();
    dispatcher.clear();
}

void UiSurface::clearInteractionState()
{
    modalState.clear(documentState, focusState);
    focusState.clear(documentState);
    dragDropState.clearContext(focusState);
    dispatcher.clear();
}

bool UiSurface::setDesc(const UiSurfaceDesc& desc)
{
    if (surfaceDesc.name == desc.name && surfaceDesc.kind == desc.kind && surfaceDesc.order == desc.order &&
        surfaceDesc.rect == desc.rect && surfaceDesc.visible == desc.visible && surfaceDesc.enabled == desc.enabled &&
        surfaceDesc.inputEnabled == desc.inputEnabled && surfaceDesc.renderEnabled == desc.renderEnabled &&
        surfaceDesc.passThroughEmpty == desc.passThroughEmpty)
    {
        return false;
    }

    if (surfaceDesc.rect != desc.rect)
    {
        const auto& output = documentState.surfaceMetrics().output();
        documentState.setSurfaceMetrics(UiSurfaceMetrics(output.width, output.height, desc.rect));
    }
    surfaceDesc = desc;
    if (surfaceDesc.name.empty())
        surfaceDesc.name = surfaceId == UI_DEFAULT_SURFACE ? "default-screen" : "surface";

    if (!surfaceDesc.visible)
    {
        // A hidden viewport keeps its modal scopes until the scene becomes visible again.
        focusState.clearPointer(documentState, UI_PRIMARY_POINTER);
        dragDropState.clearContext(focusState);
        dispatcher.clear();
    }
    else if (!participatesInInput())
        clearInteractionState();

    return true;
}

bool UiSurface::participatesInInput() const
{
    return surfaceDesc.visible && surfaceDesc.enabled && surfaceDesc.inputEnabled && surfaceDesc.rect.width > 0.0f &&
           surfaceDesc.rect.height > 0.0f;
}

bool UiSurface::participatesInRendering() const
{
    return surfaceDesc.visible && surfaceDesc.enabled && surfaceDesc.renderEnabled && surfaceDesc.rect.width > 0.0f &&
           surfaceDesc.rect.height > 0.0f;
}

bool UiSurface::containsScreenPoint(float x, float y) const
{
    const UiRect& r = surfaceDesc.rect;
    return r.width > 0.0f && r.height > 0.0f && gts::ui::detail::containsUiPoint(r, x, y);
}

bool UiSurface::hasPointerOwnership(UiPointerId pointerId) const
{
    return focusState.capturedNode(pointerId) != UI_INVALID_HANDLE ||
           focusState.activePointerNode(pointerId) != UI_INVALID_HANDLE;
}

bool UiSurface::hasKeyboardOwnership() const
{
    return focusState.keyboardFocusedNode() != UI_INVALID_HANDLE ||
           focusState.textInputFocusedNode() != UI_INVALID_HANDLE ||
           focusState.navigationFocusedNode(UI_PRIMARY_INPUT_DEVICE) != UI_INVALID_HANDLE || modalState.hasModal();
}

UiInputFrame UiSurface::toLocalInput(const UiInputFrame& input) const
{
    UiInputFrame local   = input;
    const auto   pointer = documentState.surfaceMetrics().toLocal({input.pointerX, input.pointerY});
    local.pointerX       = pointer.x;
    local.pointerY       = pointer.y;
    return local;
}

void UiSurface::setTheme(const UiTheme& theme)
{
    themeState = theme;
}

UiSurfaceId UiSurface::id() const
{
    return surfaceId;
}

const UiSurfaceDesc& UiSurface::desc() const
{
    return surfaceDesc;
}

const std::string& UiSurface::name() const
{
    return surfaceDesc.name;
}

UiSurfaceKind UiSurface::kind() const
{
    return surfaceDesc.kind;
}

int UiSurface::order() const
{
    return surfaceDesc.order;
}

const UiRect& UiSurface::rect() const
{
    return surfaceDesc.rect;
}

bool UiSurface::isVisible() const
{
    return surfaceDesc.visible;
}

bool UiSurface::isEnabled() const
{
    return surfaceDesc.enabled;
}

bool UiSurface::inputEnabled() const
{
    return surfaceDesc.inputEnabled;
}

bool UiSurface::renderEnabled() const
{
    return surfaceDesc.renderEnabled;
}

UiDocument& UiSurface::document()
{
    return documentState;
}

const UiDocument& UiSurface::document() const
{
    return documentState;
}

UiFocusManager& UiSurface::focusManager()
{
    return focusState;
}

const UiFocusManager& UiSurface::focusManager() const
{
    return focusState;
}

UiModalManager& UiSurface::modalManager()
{
    return modalState;
}

const UiModalManager& UiSurface::modalManager() const
{
    return modalState;
}

UiMountManager& UiSurface::mountManager()
{
    return mountState;
}

const UiMountManager& UiSurface::mountManager() const
{
    return mountState;
}

UiInputDispatcher& UiSurface::inputDispatcher()
{
    return dispatcher;
}

const UiInputDispatcher& UiSurface::inputDispatcher() const
{
    return dispatcher;
}

UiDragDropManager& UiSurface::dragDropManager()
{
    return dragDropState;
}

const UiDragDropManager& UiSurface::dragDropManager() const
{
    return dragDropState;
}

UiNavigationGraph& UiSurface::navigationGraph()
{
    return navigationState;
}

const UiNavigationGraph& UiSurface::navigationGraph() const
{
    return navigationState;
}

UiAnimationManager& UiSurface::animationManager()
{
    return animationState;
}

const UiAnimationManager& UiSurface::animationManager() const
{
    return animationState;
}

UiAccessibilityFrameResult UiSurface::updateAccessibility()
{
    const auto revision = documentState.getVisualRevision();
    if (accessibilityState.surfaceRevision == revision)
    {
        return {.semanticNodes = static_cast<uint32_t>(accessibilityState.lastSnapshots.size()),
                .announcements = static_cast<uint32_t>(accessibilityState.announcements().size())};
    }

    auto result = accessibilityState.update(documentState);
    accessibilityState.surfaceRevision = revision;
    return result;
}

UiAccessibilityManager& UiSurface::accessibilityManager()
{
    return accessibilityState;
}

const UiAccessibilityManager& UiSurface::accessibilityManager() const
{
    return accessibilityState;
}

UiBindingManager& UiSurface::bindingManager()
{
    return bindingState;
}

const UiBindingManager& UiSurface::bindingManager() const
{
    return bindingState;
}

UiTheme& UiSurface::theme()
{
    return themeState;
}

const UiTheme& UiSurface::theme() const
{
    return themeState;
}
