#pragma once

#include <array>
#include <cstddef>

#include "GtsKeyTranslator.h"

// GLFW-specific scancode translator.
//
// A single constexpr MAPPING table is the only source of truth.
// Both translation directions are derived from it at construction time,
// after glfwInit() has run, by calling glfwGetKeyScancode() for each entry.
//
// Hot-path lookups are O(1) array reads; no dynamic allocations occur during
// fromPlatformScancode() or toPlatformScancode().

class GLFWKeyTranslator : public GtsKeyTranslator
{
    // ── derived lookup tables (built once after glfwInit) ─────────────────
    // Scancodes are platform-specific but fit comfortably within 512 on all
    // supported backends (X11: 8–255, Windows: 0–127/255, evdev: < 512).
    static constexpr std::size_t MAX_SCANCODE = 512;
    static constexpr std::size_t KEY_COUNT    = static_cast<std::size_t>(GtsKey::COUNT);

    std::array<GtsKey, MAX_SCANCODE> scancodeToKey{}; // scancode → GtsKey
    std::array<int, KEY_COUNT>       keyToScancode{}; // GtsKey   → scancode

    public:
    // Must be constructed after glfwInit() so that glfwGetKeyScancode() works.
    GLFWKeyTranslator();

    // ── GtsKeyTranslator interface ────────────────────────────────────────

    GtsKey fromPlatformScancode(int scancode) const override;

    int toPlatformScancode(GtsKey key) const override;

    bool isReleaseAction(int platformAction) const override;
};
