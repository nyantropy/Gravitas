#include "InputManager.h"

void InputManager::onKeyEvent(GtsKey key, bool pressed, int mods)
{
    const size_t index = static_cast<size_t>(key);
    if (index < KEY_COUNT)
    {
        if (pressed && !currentState[index])
            frameKeyPressed[index] = true;
        if (!pressed && currentState[index])
            frameKeyReleased[index] = true;
        currentState[index] = pressed;
    }

    updateModifiers(mods);
    frameKeyboardEvents.push_back({key, pressed, static_cast<int>(currentModifiers)});
}

void InputManager::updateModifiers(int mods)
{
    currentModifiers = ModifierFlags::None;
    if ((mods & 0x0001) != 0)
        currentModifiers |= ModifierFlags::Shift;
    if ((mods & 0x0002) != 0)
        currentModifiers |= ModifierFlags::Ctrl;
    if ((mods & 0x0004) != 0)
        currentModifiers |= ModifierFlags::Alt;
    if ((mods & 0x0008) != 0)
        currentModifiers |= ModifierFlags::Super;
}

void InputManager::onMouseButtonEvent(int button, bool pressed, int mods)
{
    if (button >= 0 && static_cast<size_t>(button) < MOUSE_BUTTON_COUNT)
    {
        const size_t index = static_cast<size_t>(button);
        if (pressed && !currentMouseButtonState[index])
            frameMouseButtonPressed[index] = true;
        if (!pressed && currentMouseButtonState[index])
            frameMouseButtonReleased[index] = true;
        currentMouseButtonState[index] = pressed;
    }

    updateModifiers(mods);
}

void InputManager::onCursorPositionEvent(double x, double y)
{
    currentMouseX = x;
    currentMouseY = y;
}

void InputManager::onScrollEvent(double x, double y)
{
    frameScrollX += x;
    frameScrollY += y;
}

void InputManager::beginFrame()
{
    frameKeyboardEvents.clear();
    frameKeyPressed.fill(false);
    frameKeyReleased.fill(false);
    frameMouseButtonPressed.fill(false);
    frameMouseButtonReleased.fill(false);
    frameScrollX = 0.0;
    frameScrollY = 0.0;
}

std::span<const GtsKeyEvent> InputManager::keyboardEvents() const
{
    return frameKeyboardEvents;
}

bool InputManager::isKeyDown(GtsKey key) const
{
    const size_t index = static_cast<size_t>(key);
    return index < KEY_COUNT && currentState[index];
}

bool InputManager::isKeyPressed(GtsKey key) const
{
    const size_t index = static_cast<size_t>(key);
    return index < KEY_COUNT && frameKeyPressed[index];
}

bool InputManager::isKeyReleased(GtsKey key) const
{
    const size_t index = static_cast<size_t>(key);
    return index < KEY_COUNT && frameKeyReleased[index];
}

bool InputManager::isMouseButtonDown(int button) const
{
    return button >= 0 && static_cast<size_t>(button) < MOUSE_BUTTON_COUNT &&
           currentMouseButtonState[static_cast<size_t>(button)];
}

bool InputManager::isMouseButtonPressed(int button) const
{
    return button >= 0 && static_cast<size_t>(button) < MOUSE_BUTTON_COUNT &&
           frameMouseButtonPressed[static_cast<size_t>(button)];
}

bool InputManager::isMouseButtonReleased(int button) const
{
    return button >= 0 && static_cast<size_t>(button) < MOUSE_BUTTON_COUNT &&
           frameMouseButtonReleased[static_cast<size_t>(button)];
}

double InputManager::mouseX() const
{
    return currentMouseX;
}

double InputManager::mouseY() const
{
    return currentMouseY;
}

double InputManager::scrollX() const
{
    return frameScrollX;
}

double InputManager::scrollY() const
{
    return frameScrollY;
}

ModifierFlags InputManager::getModifiers() const
{
    return currentModifiers;
}

void InputManager::reset()
{
    currentState.fill(false);
    currentMouseButtonState.fill(false);
    beginFrame();
    currentMouseX    = 0.0;
    currentMouseY    = 0.0;
    currentModifiers = ModifierFlags::None;
}
