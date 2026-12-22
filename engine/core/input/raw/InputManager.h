#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <vector>
#include "GtsKeyEvent.h"

#include "InputBinding.h"
#include "GtsKey.h"
#include "IInputSource.h"

// manage inputs on a frame/tick basis instead of an event basis
class InputManager : public IInputSource
{
    private:
    static constexpr size_t              KEY_COUNT          = static_cast<size_t>(GtsKey::COUNT);
    static constexpr size_t              MOUSE_BUTTON_COUNT = 8;
    std::array<bool, KEY_COUNT>          currentState{};
    std::array<bool, KEY_COUNT>          frameKeyPressed{};
    std::array<bool, KEY_COUNT>          frameKeyReleased{};
    std::array<bool, MOUSE_BUTTON_COUNT> currentMouseButtonState{};
    std::array<bool, MOUSE_BUTTON_COUNT> frameMouseButtonPressed{};
    std::array<bool, MOUSE_BUTTON_COUNT> frameMouseButtonReleased{};
    double                               currentMouseX    = 0.0;
    double                               currentMouseY    = 0.0;
    double                               frameScrollX     = 0.0;
    double                               frameScrollY     = 0.0;
    ModifierFlags                        currentModifiers = ModifierFlags::None;

    std::vector<GtsKeyEvent> frameKeyboardEvents;

    void onKeyEvent(GtsKey key, bool pressed, int mods);

    void updateModifiers(int mods);

    void onMouseButtonEvent(int button, bool pressed, int mods);

    void onCursorPositionEvent(double x, double y);

    void onScrollEvent(double x, double y);

    // only the raw input writer can signal the start of a new frame
    friend class InputWriter;
    void beginFrame();

    public:
    std::span<const GtsKeyEvent> keyboardEvents() const override;

    // check if a key is currently being held down
    bool isKeyDown(GtsKey key) const override;

    // check if a key is pressed on this update tick
    bool isKeyPressed(GtsKey key) const override;

    // check if a key was released this update tick
    bool isKeyReleased(GtsKey key) const override;

    bool isMouseButtonDown(int button) const override;

    bool isMouseButtonPressed(int button) const override;

    bool isMouseButtonReleased(int button) const override;

    double mouseX() const override;
    double mouseY() const override;
    double scrollX() const override;
    double scrollY() const override;

    ModifierFlags getModifiers() const override;

    // reset the input manager completely
    void reset();
};
