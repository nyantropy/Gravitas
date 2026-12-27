#pragma once

#include <cstdio>
#include <string>
#include <vulkan/vulkan.h>

#include "GlmConfig.h"
#include "BitmapFont.h"
#include "GtsFrameStats.h"
#include "UiCommand.h"
#include "IResourceProvider.h"
#include "GraphicsConstants.h"
#include "GlyphLayoutEngine.h"

// ---------------------------------------------------------------------------
// RollingStat — lightweight sliding-window statistics, fully stack-allocated.
// ---------------------------------------------------------------------------
struct RollingStat
{
    private:
    static constexpr int WINDOW = 120;

    float buf[WINDOW] = {};
    int   head        = 0;
    int   count       = 0;
    float sum         = 0.0f;
    float cur         = 0.0f;

    public:
    void push(float v);

    float current() const;
    float average() const;
    float max() const;
};

// ---------------------------------------------------------------------------
// OverlayPage — four focused views cycled with Tab while F3 is open.
// ---------------------------------------------------------------------------
enum class OverlayPage : int
{
    Summary        = 0,
    CpuProfiling   = 1,
    RenderPipeline = 2,
    UiEngine       = 3,
    COUNT          = 4
};

// ---------------------------------------------------------------------------
// GtsDebugOverlay — multi-page profiling HUD.
//
// Screen layout: OVERLAY_X=0.60 → ~15 chars per line at FONT_SCALE=0.026.
// All page renders stay within that constraint.
// Open Sans now uses pixel coordinates and explicit CPU columns to preserve its proportions.
//
// Call update() every frame regardless of visibility so rolling averages
// are warm when the overlay is first toggled on.
// ---------------------------------------------------------------------------
class GtsDebugOverlay
{
    public:
    static constexpr const char* DEBUG_FONT_PATH = GRAVITAS_ENGINE_RESOURCES "/fonts/open_sans_ui.font.json";

    static constexpr float FONT_SCALE = 16.0f;

    static constexpr float OVERLAY_X = 12.0f;
    static constexpr float OVERLAY_Y = 10.0f;

    explicit GtsDebugOverlay(IResourceProvider& resources);

    void setEnabled(bool e);
    bool isEnabled() const;

    // Advance to next page — wraps around.
    void nextPage();

    // Push current frame's stats into rolling windows.
    // Called every frame from UiRenderStage regardless of enabled state.
    void update(const GtsFrameStats& s);

    // Render the current page into the command buffer.
    // Pure render — does NOT update rolling stats.
    void appendToBuffer(UiCommandBuffer& buffer, const GtsFrameStats& stats, VkExtent2D extent) const;

    private:
    BitmapFont  font;
    bool        enabled     = false;
    bool        initialised = false;
    OverlayPage currentPage = OverlayPage::Summary;

    // Rolling stat buckets
    RollingStat rsFrameTime;
    RollingStat rsFrameCpu;
    RollingStat rsGpu;
    RollingStat rsSim;
    RollingStat rsCtrl;
    RollingStat rsSnap;
    RollingStat rsVis;
    RollingStat rsExt;
    RollingStat rsSort;
    RollingStat rsUi;
    RollingStat rsSubmit;

    // -----------------------------------------------------------------------
    // Shared footer — dim hint shown at the bottom of every page
    // -----------------------------------------------------------------------
    void drawFooter(UiCommandBuffer& buf, float y) const;

    // -----------------------------------------------------------------------
    // Helpers
    // -----------------------------------------------------------------------
    static const char* presentModeLabel(uint32_t mode);

    void appendLine(UiCommandBuffer&   buffer,
                    const std::string& text,
                    float              x,
                    float              y,
                    glm::vec4          color = {1.0f, 1.0f, 1.0f, 1.0f}) const;
};
