#include "InputWriter.h"

#include "InputManager.h"

InputWriter::InputWriter(InputManager& input) : input(input) {}

void InputWriter::beginFrame()
{
    input.beginFrame();
}

void InputWriter::onKeyEvent(GtsKey key, bool pressed, int mods)
{
    input.onKeyEvent(key, pressed, mods);
}

void InputWriter::onTextInput(char32_t codepoint)
{
    input.frameKeyboardEvents.push_back({.mods = static_cast<int>(input.currentModifiers), .textCodepoint = codepoint});
}

void InputWriter::onMouseButtonEvent(int button, bool pressed, int mods)
{
    input.onMouseButtonEvent(button, pressed, mods);
}

void InputWriter::onCursorPositionEvent(double x, double y)
{
    input.onCursorPositionEvent(x, y);
}

void InputWriter::onScrollEvent(double x, double y)
{
    input.onScrollEvent(x, y);
}
