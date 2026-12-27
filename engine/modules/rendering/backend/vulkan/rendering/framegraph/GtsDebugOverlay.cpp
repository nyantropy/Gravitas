#include "GtsDebugOverlay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string>
#include <vulkan/vulkan.h>
#include "GlmConfig.h"
#include "BitmapFont.h"
#include "GtsFrameStats.h"
#include "UiCommand.h"
#include "IResourceProvider.h"
#include "GraphicsConstants.h"
#include "GlyphLayoutEngine.h"

void RollingStat::push(float v)
{
    cur = v;
    sum -= buf[head]; // evict oldest sample from sum
    buf[head] = v;
    head      = (head + 1) % WINDOW;
    if (count < WINDOW)
        ++count;
    sum += v;
}

float RollingStat::current() const
{
    return cur;
}

float RollingStat::average() const
{
    return count > 0 ? sum / static_cast<float>(count) : 0.0f;
}

float RollingStat::max() const
{
    float m = 0.0f;
    for (int i = 0; i < count; ++i)
        if (buf[i] > m)
            m = buf[i];
    return m;
}

GtsDebugOverlay::GtsDebugOverlay(IResourceProvider& resources)
{

    const font_id_type fontID     = resources.requestFont(DEBUG_FONT_PATH);
    const BitmapFont*  loadedFont = resources.getFont(fontID);
    if (loadedFont == nullptr)
        return;

    font        = *loadedFont;
    initialised = true;
}

void GtsDebugOverlay::setEnabled(bool e)
{
    enabled = e;
}

bool GtsDebugOverlay::isEnabled() const
{
    return enabled;
}

void GtsDebugOverlay::nextPage()
{
    int p = static_cast<int>(currentPage) + 1;
    if (p >= static_cast<int>(OverlayPage::COUNT))
        p = 0;
    currentPage = static_cast<OverlayPage>(p);
}

void GtsDebugOverlay::update(const GtsFrameStats& s)
{
    rsFrameTime.push(s.frameTimeMs);
    rsFrameCpu.push(s.frameCpuMs);
    rsGpu.push(s.gpuFrameMs);
    rsSim.push(s.simulationCpuMs);
    rsCtrl.push(s.controllerCpuMs);
    rsSnap.push(s.snapshotBuildCpuMs);
    rsVis.push(s.visibilityCpuMs);
    rsExt.push(s.renderExtractCpuMs);
    rsSort.push(s.renderExtractSortCpuMs);
    rsUi.push(s.uiCpuMs);
    rsSubmit.push(s.renderSubmitCpuMs);
}

void GtsDebugOverlay::appendToBuffer(UiCommandBuffer& output, const GtsFrameStats& stats, VkExtent2D extent) const
{
    if (!initialised || !extent.width || !extent.height)
        return;

    UiCommandBuffer buffer;
    const float la = font.lineHeight * FONT_SCALE + 4.0f;
    float       y  = OVERLAY_Y;

    // Page header — yellow, shows page name and number
    {
        char          hdr[32];
        constexpr int pageCount = static_cast<int>(OverlayPage::COUNT);
        const char*   names[]   = {"SUMMARY", "CPU PROF", "RENDER", "UI+ENG"};
        int           pn        = static_cast<int>(currentPage);
        if (pn < 0 || pn >= pageCount)
            pn = 0;
        snprintf(hdr, sizeof(hdr), "%s   %d/%d", names[pn], pn + 1, pageCount);
        appendLine(buffer, hdr, OVERLAY_X, y, {1.0f, 0.9f, 0.3f, 1.0f});
        y += la * 1.35f;
    }

    switch (currentPage)
    {
        // -----------------------------------------------------------------------
        // Page 1 — Summary
        // -----------------------------------------------------------------------
    case OverlayPage::Summary:
    {
        char ln[32];

        snprintf(ln, sizeof(ln), "FPS  %d", static_cast<int>(stats.fps));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "DT   %.1fMS", rsFrameTime.current());
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "CPU  %.1fMS", rsFrameCpu.current());
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        if (stats.gpuFrameMs > 0.0f)
            snprintf(ln, sizeof(ln), "GPU  %.1fMS", rsGpu.current());
        else
            snprintf(ln, sizeof(ln), "GPU  N/A");
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la * 1.3f;

        snprintf(
            ln, sizeof(ln), "VIS  %d/%d", static_cast<int>(stats.visibleObjects), static_cast<int>(stats.totalObjects));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "TRIS %d", static_cast<int>(stats.triangleCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "DC   %d", static_cast<int>(stats.drawCalls));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "ENTS %d", static_cast<int>(stats.sceneEntityCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "SYS  %d/%d",
                 static_cast<int>(stats.controllerSystemCount),
                 static_cast<int>(stats.simulationSystemCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        drawFooter(buffer, y + la * 0.8f);
        break;
    }
        // -----------------------------------------------------------------------
        // Page 2 — CPU Profiling  (cur / avg / max per bucket)
        //
        // Font is monospace: advance=1.0, so each char = FONT_SCALE = 0.026 wide.
        // Available: 0.40 / 0.026 ≈ 15 chars.
        // Format "%-3s %3.1f %3.1f %3.1f" → 15 chars at single-digit ms values.
        // -----------------------------------------------------------------------
    case OverlayPage::CpuProfiling:
    {
        char ln[32];

        // Open Sans is proportional, so align the values independently of the label width.
        constexpr float columns[] = {OVERLAY_X + 46, OVERLAY_X + 104, OVERLAY_X + 162};
        const glm::vec4 header{0.65f, 0.65f, 0.65f, 1.0f};
        appendLine(buffer, "CUR", columns[0], y, header);
        appendLine(buffer, "AVG", columns[1], y, header);
        appendLine(buffer, "MAX", columns[2], y, header);
        y += la;

        auto row = [&](const char* label, const RollingStat& rs, glm::vec4 col = {1.0f, 1.0f, 1.0f, 1.0f})
        {
            appendLine(buffer, label, OVERLAY_X, y, col);
            const float values[] = {rs.current(), rs.average(), rs.max()};
            for (size_t i = 0; i < std::size(columns); ++i)
            {
                snprintf(ln, sizeof(ln), "%.1f", values[i]);
                appendLine(buffer, ln, columns[i], y, col);
            }
            y += la;
        };

        row("SIM", rsSim);
        row("CTL", rsCtrl);
        row("SNP", rsSnap);
        row("VIS", rsVis);
        row("EXT", rsExt);
        row("SRT", rsSort);
        row("UI ", rsUi);
        row("SUB", rsSubmit);

        y += la * 0.3f;
        // Frame total highlighted
        row("FRM", rsFrameCpu, {1.0f, 0.9f, 0.6f, 1.0f});

        drawFooter(buffer, y + la * 0.5f);
        break;
    }
        // -----------------------------------------------------------------------
        // Page 3 — Render Pipeline
        // -----------------------------------------------------------------------
    case OverlayPage::RenderPipeline:
    {
        char ln[32];

        snprintf(
            ln, sizeof(ln), "VIS  %d/%d", static_cast<int>(stats.visibleObjects), static_cast<int>(stats.totalObjects));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "TRIS %d", static_cast<int>(stats.triangleCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "DC   %d", static_cast<int>(stats.drawCalls));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la * 1.3f;

        snprintf(ln,
                 sizeof(ln),
                 "PB/DB %d/%d",
                 static_cast<int>(stats.pipelineBinds),
                 static_cast<int>(stats.descriptorBinds));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        // Render command cache breakdown
        snprintf(ln,
                 sizeof(ln),
                 "CMD V/T %d/%d",
                 static_cast<int>(stats.renderCommandVisitedCount),
                 static_cast<int>(stats.renderCommandTotalCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "CMD U/S %d/%d",
                 static_cast<int>(stats.renderCommandUpdatedCount),
                 static_cast<int>(stats.renderCommandSortedCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "GPU UPD %d", static_cast<int>(stats.renderGpuUpdatedCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "PSW %d TSW %d",
                 static_cast<int>(stats.pipelineSwitches),
                 static_cast<int>(stats.textureSwitches));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la * 1.3f;

        // Snapshot static/dynamic split (from previous task)
        snprintf(ln,
                 sizeof(ln),
                 "SNP S/D %d/%d",
                 static_cast<int>(stats.snapshotStaticCount),
                 static_cast<int>(stats.snapshotDynamicCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "SNP D/R %d/%d",
                 static_cast<int>(stats.snapshotDirtyCount),
                 static_cast<int>(stats.snapshotReusedCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la * 1.3f;

        snprintf(ln,
                 sizeof(ln),
                 "MAT Q/S %d/%d",
                 static_cast<int>(stats.materialQueuedCount),
                 static_cast<int>(stats.materialSynchronizedCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "MAT I/F %d/%d",
                 static_cast<int>(stats.materialUserInvalidationCount),
                 static_cast<int>(stats.materialFullScanCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la * 1.3f;

        snprintf(ln,
                 sizeof(ln),
                 "WRT %d/%d",
                 static_cast<int>(stats.backendObjectWrites),
                 static_cast<int>(stats.backendObjectWritesSkipped));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "PMOD %s", presentModeLabel(stats.backendPresentMode));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        drawFooter(buffer, y + la * 0.8f);
        break;
    }
        // -----------------------------------------------------------------------
        // Page 4 — UI & Engine detail
        // -----------------------------------------------------------------------
    case OverlayPage::UiEngine:
    {
        char            ln[32];
        const glm::vec4 hdrCol{1.0f, 0.9f, 0.3f, 1.0f};

        appendLine(buffer, "[UI]", OVERLAY_X, y, hdrCol);
        y += la;

        snprintf(ln, sizeof(ln), "LYT  %.2fMS", stats.uiLayoutCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "VIS  %.2fMS", stats.uiVisualCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "CMD  %.2fMS", stats.uiCommandCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "TOT  %.2fMS", stats.uiCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "N/P/C %d/%d/%d",
                 static_cast<int>(stats.uiNodeCount),
                 static_cast<int>(stats.uiPrimitiveCount),
                 static_cast<int>(stats.uiCommandCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(
            ln, sizeof(ln), "V/I %d/%d", static_cast<int>(stats.uiVertexCount), static_cast<int>(stats.uiIndexCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "D/H %d/%d",
                 static_cast<int>(stats.uiRenderDrawCalls),
                 static_cast<int>(stats.uiCommandCacheHit));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "MMAP %d", static_cast<int>(stats.minimapCellCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la * 1.3f;

        appendLine(buffer, "[ENGINE]", OVERLAY_X, y, hdrCol);
        y += la;

        snprintf(ln,
                 sizeof(ln),
                 "SYS  %d/%d",
                 static_cast<int>(stats.controllerSystemCount),
                 static_cast<int>(stats.simulationSystemCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "PHYS %d", static_cast<int>(stats.physicsCollisionCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "PCOL %d", static_cast<int>(stats.playerCollisionCount));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la * 1.3f;

        appendLine(buffer, "[BACKEND]", OVERLAY_X, y, hdrCol);
        y += la;

        snprintf(ln, sizeof(ln), "FRM  %.2fMS", stats.backendFrameCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "FENC %.2fMS", stats.backendFenceWaitCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "ACQ  %.2fMS", stats.backendAcquireCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "REC  %.2fMS", stats.backendCmdRecordCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "SUBM %.2fMS", stats.backendQueueSubmitCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "PRS  %.2fMS", stats.backendPresentCpuMs);
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        snprintf(ln, sizeof(ln), "PMOD %s", presentModeLabel(stats.backendPresentMode));
        appendLine(buffer, ln, OVERLAY_X, y);
        y += la;

        drawFooter(buffer, y + la * 0.5f);
        break;
    }
    case OverlayPage::COUNT:
        return;
    }

    // Lay out at the atlas resolution before mapping to the normalized UI surface.
    const glm::vec2 pixels{extent.width, extent.height};
    glm::vec2 size{0};
    for (const auto& vertex : buffer.vertices)
        size = glm::max(size, vertex.pos);
    size = glm::ceil(size) + glm::vec2(OVERLAY_X, OVERLAY_Y);
    const float left = std::clamp(std::floor(0.60f * pixels.x), 0.0f, std::max(0.0f, pixels.x - size.x));
    output.addColoredQuad(left / pixels.x, 0, size.x / pixels.x, size.y / pixels.y, {0.015f, 0.025f, 0.04f, 0.9f});
    for (auto& vertex : buffer.vertices)
        vertex.pos = (glm::round(vertex.pos) + glm::vec2(left, 0)) / pixels;
    output.addGlyphBatch(buffer.vertices, buffer.indices, font.atlasTexture);
}

void GtsDebugOverlay::drawFooter(UiCommandBuffer& buf, float y) const
{
    appendLine(buf, "F3:HIDE TAB:NEXT", OVERLAY_X, y, {0.70f, 0.76f, 0.82f, 1.0f});
}

const char* GtsDebugOverlay::presentModeLabel(uint32_t mode)
{
    switch (static_cast<VkPresentModeKHR>(mode))
    {
    case VK_PRESENT_MODE_IMMEDIATE_KHR:
        return "IMMD";
    case VK_PRESENT_MODE_MAILBOX_KHR:
        return "MBX";
    case VK_PRESENT_MODE_FIFO_KHR:
        return "FIFO";
    case VK_PRESENT_MODE_FIFO_RELAXED_KHR:
        return "FREL";
    default:
        return "UNK";
    }
}

void GtsDebugOverlay::appendLine(
    UiCommandBuffer& buffer, const std::string& text, float x, float y, glm::vec4 color) const
{
    GlyphLayoutEngine::appendUiText(buffer, font, text, x, y, FONT_SCALE, color);
}
