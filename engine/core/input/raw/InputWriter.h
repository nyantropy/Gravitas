#pragma once

#include "GtsKey.h"

class InputManager;

// Borrowed raw-input access. The manager must outlive the writer.
class InputWriter
{
    public:
    explicit InputWriter(InputManager& input);

    void beginFrame();

    void onKeyEvent(GtsKey key, bool pressed, int mods);

    void onTextInput(char32_t codepoint);

    void onMouseButtonEvent(int button, bool pressed, int mods);

    void onCursorPositionEvent(double x, double y);

    void onScrollEvent(double x, double y);

    private:
    InputManager& input;
};
