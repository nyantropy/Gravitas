#include "InputSnapshot.h"

#include "IInputSource.h"

InputSnapshot::InputSnapshot(const IInputSource* source)
    : source(source), modifiers(source != nullptr ? source->getModifiers() : ModifierFlags::None)
{
}

std::span<const GtsKeyEvent> InputSnapshot::keyboardEvents() const
{
    return source ? source->keyboardEvents() : std::span<const GtsKeyEvent>{};
}

bool InputSnapshot::isKeyDown(GtsKey key) const
{
    return source != nullptr && source->isKeyDown(key);
}

bool InputSnapshot::isKeyPressed(GtsKey key) const
{
    return source != nullptr && source->isKeyPressed(key);
}

bool InputSnapshot::isKeyReleased(GtsKey key) const
{
    return source != nullptr && source->isKeyReleased(key);
}

bool InputSnapshot::isMouseButtonDown(int button) const
{
    return source != nullptr && source->isMouseButtonDown(button);
}

bool InputSnapshot::isMouseButtonPressed(int button) const
{
    return source != nullptr && source->isMouseButtonPressed(button);
}

bool InputSnapshot::isMouseButtonReleased(int button) const
{
    return source != nullptr && source->isMouseButtonReleased(button);
}

double InputSnapshot::mouseX() const
{
    return source != nullptr ? source->mouseX() : 0.0;
}

double InputSnapshot::mouseY() const
{
    return source != nullptr ? source->mouseY() : 0.0;
}

double InputSnapshot::scrollX() const
{
    return source != nullptr ? source->scrollX() : 0.0;
}

double InputSnapshot::scrollY() const
{
    return source != nullptr ? source->scrollY() : 0.0;
}
