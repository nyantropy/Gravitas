#include "UiRenderResolver.h"
#include "UiGeometry.h"

#include <algorithm>
#include <cmath>
#include <type_traits>
#include <vector>

#include "GlyphLayoutEngine.h"

namespace
{
    using gts::ui::detail::intersectRect;
    using gts::ui::detail::isEmptyRect;
    glm::vec4 toGlm(const UiColor& color)
    {
        return {color.r, color.g, color.b, color.a};
    }

    int floorPixelBoundary(float normalizedValue, int pixelSpan)
    {
        if (pixelSpan <= 0)
            return 0;

        constexpr float PixelEpsilon = 0.0001f;
        return static_cast<int>(std::floor(normalizedValue * static_cast<float>(pixelSpan) + PixelEpsilon));
    }

    UiRect snapRectToPixels(const UiRect& rect, const UiSurfaceMetrics& metrics)
    {
        const int left   = floorPixelBoundary(rect.x, metrics.pixelWidth());
        const int top    = floorPixelBoundary(rect.y, metrics.pixelHeight());
        const int right  = floorPixelBoundary(rect.x + rect.width, metrics.pixelWidth());
        const int bottom = floorPixelBoundary(rect.y + rect.height, metrics.pixelHeight());
        return metrics.fromPixels({left, top, std::max(0, right - left), std::max(0, bottom - top)});
    }

    glm::vec2 snapPointToPixels(glm::vec2 point, const UiSurfaceMetrics& metrics)
    {
        return {metrics.normalizedWidth(floorPixelBoundary(point.x, metrics.pixelWidth())),
                metrics.normalizedHeight(floorPixelBoundary(point.y, metrics.pixelHeight()))};
    }

    glm::vec2 mixVec2(glm::vec2 from, glm::vec2 to, float t)
    {
        return from + (to - from) * t;
    }

    void emitTexturedQuadClipped(UiCommandBuffer&        buffer,
                                 const UiRect&           bounds,
                                 const UiRect&           clip,
                                 texture_id_type         textureId,
                                 glm::vec2               uvMin,
                                 glm::vec2               uvMax,
                                 glm::vec4               tint,
                                 const UiSurfaceMetrics& metrics)
    {
        if (bounds.width <= 0.0f || bounds.height <= 0.0f)
            return;

        const UiRect clipped = intersectRect(bounds, clip);
        if (isEmptyRect(clipped))
            return;

        const float leftT   = (clipped.x - bounds.x) / bounds.width;
        const float rightT  = (clipped.x + clipped.width - bounds.x) / bounds.width;
        const float topT    = (clipped.y - bounds.y) / bounds.height;
        const float bottomT = (clipped.y + clipped.height - bounds.y) / bounds.height;

        const glm::vec2 clippedUvMin = {mixVec2(uvMin, uvMax, leftT).x, mixVec2(uvMin, uvMax, topT).y};
        const glm::vec2 clippedUvMax = {mixVec2(uvMin, uvMax, rightT).x, mixVec2(uvMin, uvMax, bottomT).y};

        const UiRect snapped = snapRectToPixels(clipped, metrics);
        buffer.addTexturedQuadUv(
            snapped.x, snapped.y, snapped.width, snapped.height, textureId, clippedUvMin, clippedUvMax, tint);
    }

    struct UiAxisNineSlice
    {
        int   dstPixels[4] = {};
        float uvMin[3]     = {};
        float uvMax[3]     = {};
    };

    struct UiAxisSliceRatios
    {
        float leading  = 0.0f;
        float trailing = 0.0f;
    };

    int roundToPixels(float normalizedValue, int pixelSpan)
    {
        if (pixelSpan <= 0)
            return 0;

        return std::clamp(
            static_cast<int>(std::floor(normalizedValue * static_cast<float>(pixelSpan) + 0.5f)), 0, pixelSpan);
    }

    UiAxisSliceRatios normalizeSliceRatios(float leading, float trailing)
    {
        UiAxisSliceRatios ratios;
        ratios.leading  = std::clamp(leading, 0.0f, 0.49f);
        ratios.trailing = std::clamp(trailing, 0.0f, 0.49f);

        const float total = ratios.leading + ratios.trailing;
        if (total > 0.98f)
        {
            const float scale = 0.98f / total;
            ratios.leading *= scale;
            ratios.trailing *= scale;
        }

        return ratios;
    }

    void makeSourcePixelSlices(UiAxisNineSlice& axis, UiAxisSliceRatios& ratios, int sourcePixelSpan)
    {
        const int leadingPixels = std::clamp(roundToPixels(ratios.leading, sourcePixelSpan), 0, sourcePixelSpan);
        const int trailingPixels =
            std::clamp(roundToPixels(ratios.trailing, sourcePixelSpan), 0, sourcePixelSpan - leadingPixels);
        const int sourcePixels[4] = {0, leadingPixels, sourcePixelSpan - trailingPixels, sourcePixelSpan};

        ratios.leading  = static_cast<float>(leadingPixels) / sourcePixelSpan;
        ratios.trailing = static_cast<float>(trailingPixels) / sourcePixelSpan;

        for (int i = 0; i < 3; ++i)
        {
            const int start = sourcePixels[i];
            const int end   = sourcePixels[i + 1];
            if (end <= start)
            {
                axis.uvMin[i] = static_cast<float>(start) / sourcePixelSpan;
                axis.uvMax[i] = axis.uvMin[i];
                continue;
            }

            axis.uvMin[i] = (static_cast<float>(start) + 0.5f) / static_cast<float>(sourcePixelSpan);
            axis.uvMax[i] = (static_cast<float>(end) - 0.5f) / static_cast<float>(sourcePixelSpan);
        }
    }

    void makeNormalizedUvSlices(UiAxisNineSlice& axis, const UiAxisSliceRatios& ratios)
    {
        const float uv[4] = {0.0f, ratios.leading, 1.0f - ratios.trailing, 1.0f};

        for (int i = 0; i < 3; ++i)
        {
            axis.uvMin[i] = uv[i];
            axis.uvMax[i] = uv[i + 1];
        }
    }

    UiAxisNineSlice
    makeAxisSlice(float origin, float size, float leading, float trailing, int pixelSpan, int sourcePixelSpan)
    {
        UiAxisNineSlice   axis;
        UiAxisSliceRatios ratios = normalizeSliceRatios(leading, trailing);
        if (sourcePixelSpan > 0)
            makeSourcePixelSlices(axis, ratios, sourcePixelSpan);
        else
            makeNormalizedUvSlices(axis, ratios);

        const int originPixels = floorPixelBoundary(origin, pixelSpan);
        const int endPixels    = floorPixelBoundary(origin + size, pixelSpan);
        const int sizePixels   = std::max(0, endPixels - originPixels);
        const int leadingPixels =
            std::clamp(static_cast<int>(std::floor(static_cast<float>(sizePixels) * ratios.leading)), 0, sizePixels);
        const int trailingPixels =
            std::clamp(static_cast<int>(std::floor(static_cast<float>(sizePixels) * ratios.trailing)),
                       0,
                       sizePixels - leadingPixels);

        axis.dstPixels[0] = originPixels;
        axis.dstPixels[1] = originPixels + leadingPixels;
        axis.dstPixels[2] = endPixels - trailingPixels;
        axis.dstPixels[3] = endPixels;
        return axis;
    }

    void emitNineSlice(UiCommandBuffer&            buffer,
                       const UiNineSlicePrimitive& value,
                       texture_id_type             textureId,
                       TextureDimensions           textureDimensions,
                       const UiSurfaceMetrics&     metrics)
    {
        if (value.bounds.width <= 0.0f || value.bounds.height <= 0.0f)
            return;

        const UiRect clipped = intersectRect(value.bounds, value.clipRect);
        if (isEmptyRect(clipped))
            return;

        const UiAxisNineSlice x    = makeAxisSlice(value.bounds.x,
                                                   value.bounds.width,
                                                   value.slice.left,
                                                   value.slice.right,
                                                   metrics.pixelWidth(),
                                                   textureDimensions.width);
        const UiAxisNineSlice y    = makeAxisSlice(value.bounds.y,
                                                   value.bounds.height,
                                                   value.slice.top,
                                                   value.slice.bottom,
                                                   metrics.pixelHeight(),
                                                   textureDimensions.height);
        const glm::vec4       tint = toGlm(value.tint);

        for (int row = 0; row < 3; ++row)
        {
            for (int column = 0; column < 3; ++column)
            {
                const int leftPixels   = x.dstPixels[column];
                const int rightPixels  = x.dstPixels[column + 1];
                const int topPixels    = y.dstPixels[row];
                const int bottomPixels = y.dstPixels[row + 1];

                const UiRect segment = metrics.fromPixels({leftPixels,
                                                           topPixels,
                                                           std::max(0, rightPixels - leftPixels),
                                                           std::max(0, bottomPixels - topPixels)});

                emitTexturedQuadClipped(buffer,
                                        segment,
                                        value.clipRect,
                                        textureId,
                                        {x.uvMin[column], y.uvMin[row]},
                                        {x.uvMax[column], y.uvMax[row]},
                                        tint,
                                        metrics);
            }
        }
    }

    bool clipLineToRect(glm::vec2& start, glm::vec2& end, const UiRect& clip)
    {
        if (isEmptyRect(clip))
            return false;

        const float     minX  = clip.x;
        const float     minY  = clip.y;
        const float     maxX  = clip.x + clip.width;
        const float     maxY  = clip.y + clip.height;
        const glm::vec2 delta = end - start;
        float           t0    = 0.0f;
        float           t1    = 1.0f;

        auto clipEdge = [&](float p, float q) -> bool
        {
            if (p == 0.0f)
                return q >= 0.0f;

            const float r = q / p;
            if (p < 0.0f)
            {
                if (r > t1)
                    return false;
                if (r > t0)
                    t0 = r;
            }
            else
            {
                if (r < t0)
                    return false;
                if (r < t1)
                    t1 = r;
            }
            return true;
        };

        if (!clipEdge(-delta.x, start.x - minX))
            return false;
        if (!clipEdge(delta.x, maxX - start.x))
            return false;
        if (!clipEdge(-delta.y, start.y - minY))
            return false;
        if (!clipEdge(delta.y, maxY - start.y))
            return false;

        const glm::vec2 originalStart = start;
        start                         = originalStart + delta * t0;
        end                           = originalStart + delta * t1;
        return true;
    }

    enum class ClipEdge
    {
        Left,
        Right,
        Top,
        Bottom
    };

    bool insideEdge(glm::vec2 point, ClipEdge edge, const UiRect& clip)
    {
        switch (edge)
        {
        case ClipEdge::Left:
            return point.x >= clip.x;
        case ClipEdge::Right:
            return point.x <= clip.x + clip.width;
        case ClipEdge::Top:
            return point.y >= clip.y;
        case ClipEdge::Bottom:
            return point.y <= clip.y + clip.height;
        }
        return false;
    }

    glm::vec2 edgeIntersection(glm::vec2 start, glm::vec2 end, ClipEdge edge, const UiRect& clip)
    {
        const glm::vec2 delta = end - start;
        float           t     = 0.0f;

        switch (edge)
        {
        case ClipEdge::Left:
            if (std::abs(delta.x) <= 0.000001f)
                return start;
            t = (clip.x - start.x) / delta.x;
            break;
        case ClipEdge::Right:
            if (std::abs(delta.x) <= 0.000001f)
                return start;
            t = (clip.x + clip.width - start.x) / delta.x;
            break;
        case ClipEdge::Top:
            if (std::abs(delta.y) <= 0.000001f)
                return start;
            t = (clip.y - start.y) / delta.y;
            break;
        case ClipEdge::Bottom:
            if (std::abs(delta.y) <= 0.000001f)
                return start;
            t = (clip.y + clip.height - start.y) / delta.y;
            break;
        }

        return start + delta * std::clamp(t, 0.0f, 1.0f);
    }

    std::vector<glm::vec2> clipPolygonEdge(const std::vector<glm::vec2>& polygon, ClipEdge edge, const UiRect& clip)
    {
        std::vector<glm::vec2> result;
        if (polygon.empty())
            return result;

        glm::vec2 previous       = polygon.back();
        bool      previousInside = insideEdge(previous, edge, clip);

        for (glm::vec2 current : polygon)
        {
            const bool currentInside = insideEdge(current, edge, clip);
            if (currentInside)
            {
                if (!previousInside)
                    result.push_back(edgeIntersection(previous, current, edge, clip));
                result.push_back(current);
            }
            else if (previousInside)
            {
                result.push_back(edgeIntersection(previous, current, edge, clip));
            }

            previous       = current;
            previousInside = currentInside;
        }

        return result;
    }

    std::vector<glm::vec2> clipPolygonToRect(std::vector<glm::vec2> polygon, const UiRect& clip)
    {
        polygon = clipPolygonEdge(polygon, ClipEdge::Left, clip);
        polygon = clipPolygonEdge(polygon, ClipEdge::Right, clip);
        polygon = clipPolygonEdge(polygon, ClipEdge::Top, clip);
        polygon = clipPolygonEdge(polygon, ClipEdge::Bottom, clip);
        return polygon;
    }

    void emitClippedCircle(UiCommandBuffer& buffer, const UiCirclePrimitive& value, const UiSurfaceMetrics& metrics)
    {
        const auto& bounds = value.bounds;
        const auto& clip   = value.clipRect;
        if (isEmptyRect(intersectRect(bounds, clip)))
            return;
        const bool needsClip = bounds.x < clip.x || bounds.y < clip.y || bounds.x + bounds.width > clip.x + clip.width ||
                               bounds.y + bounds.height > clip.y + clip.height;

        constexpr float TwoPi    = 6.28318530717958647692f;
        const int       segments = std::clamp(value.segments, 12, 96);

        const glm::vec2 radius{bounds.width * 0.5f, bounds.height * 0.5f};
        const glm::vec2 center = glm::vec2{bounds.x, bounds.y} + radius;
        const auto      direction = [](float angle)
        {
            return glm::vec2{std::sin(angle), -std::cos(angle)};
        };

        std::vector<glm::vec2> points;
        points.reserve(static_cast<size_t>(segments));
        if (value.color.a > 0.0f)
        {
            for (int i = 0; i < segments; ++i)
                points.push_back(center + radius * direction(TwoPi * i / segments));
            if (needsClip)
                points = clipPolygonToRect(std::move(points), clip);
            buffer.addColoredPolygon(points, toGlm(value.color));
        }

        const auto& stroke = value.stroke;
        if (stroke.widthPixels <= 0.0f)
            return;

        const glm::vec2 inset{metrics.normalizedWidth(stroke.widthPixels),
                              metrics.normalizedHeight(stroke.widthPixels)};
        const auto      inner = glm::max(radius - inset, glm::vec2(0));
        const float     sweep = stroke.clockwise ? TwoPi : -TwoPi;
        // A ring is concave. Clip each convex strip separately and split exactly at the progress boundary.
        const auto arc = [&](float start, float end, UiColor color)
        {
            if (color.a <= 0.0f || end <= start)
                return;
            const int count    = static_cast<int>(std::ceil((end - start) * segments));
            auto      previous = direction(start * sweep);
            for (int i = 1; i <= count; ++i)
            {
                const auto next = direction(std::lerp(start, end, static_cast<float>(i) / count) * sweep);
                points          = {center + previous * radius,
                                   center + next * radius,
                                   center + next * inner,
                                   center + previous * inner};
                if (needsClip)
                    points = clipPolygonToRect(std::move(points), clip);
                buffer.addColoredPolygon(points, toGlm(color));
                previous = next;
            }
        };
        const float fraction = std::clamp(stroke.fraction, 0.0f, 1.0f);
        arc(0, fraction, stroke.color);
        arc(fraction, 1, stroke.trackColor);
    }

    std::vector<glm::vec2> roundedRectPoints(const UiRect& bounds, float cornerRadius, glm::vec2 unit)
    {
        const float radius = std::min(cornerRadius, std::min(bounds.width / unit.x, bounds.height / unit.y) * 0.5f);
        std::vector<glm::vec2> points;
        if (radius <= 0.000001f)
            return points;

        constexpr float Pi                = 3.14159265358979323846f;
        constexpr int   SegmentsPerCorner = 8;
        points.reserve(static_cast<size_t>((SegmentsPerCorner + 1) * 4));

        const float left   = bounds.x;
        const float top    = bounds.y;
        const float right  = bounds.x + bounds.width;
        const float bottom = bounds.y + bounds.height;

        const glm::vec2 radii        = unit * radius;
        auto            appendCorner = [&](glm::vec2 center, float startAngle, float endAngle)
        {
            for (int i = 0; i <= SegmentsPerCorner; ++i)
            {
                const float t     = static_cast<float>(i) / static_cast<float>(SegmentsPerCorner);
                const float angle = startAngle + (endAngle - startAngle) * t;
                points.push_back({center.x + std::cos(angle) * radii.x, center.y + std::sin(angle) * radii.y});
            }
        };

        appendCorner({right - radii.x, top + radii.y}, -Pi * 0.5f, 0.0f);
        appendCorner({right - radii.x, bottom - radii.y}, 0.0f, Pi * 0.5f);
        appendCorner({left + radii.x, bottom - radii.y}, Pi * 0.5f, Pi);
        appendCorner({left + radii.x, top + radii.y}, Pi, Pi * 1.5f);
        return points;
    }

    void emitRoundedRect(UiCommandBuffer& buffer, const UiRectPrimitive& value, const UiSurfaceMetrics& metrics)
    {
        const UiVec2    pixel  = metrics.unitsPerPixel();
        const glm::vec2 unit   = value.radiusInPixels ? glm::vec2{pixel.x, pixel.y} : glm::vec2{1.0f};
        UiRect          bounds = value.bounds;
        UiRect          clip   = value.clipRect;
        if (value.radiusInPixels)
        {
            // A fractional self-clip can cut a one-pixel border off the snapped rectangle.
            bounds = snapRectToPixels(bounds, metrics);
            clip   = snapRectToPixels(clip, metrics);
        }
        std::vector<glm::vec2> points = roundedRectPoints(bounds, value.cornerRadius, unit);
        if (points.size() < 3)
            return;

        std::vector<glm::vec2> clipped = clipPolygonToRect(std::move(points), clip);
        if (clipped.size() < 3)
            return;

        if (!value.radiusInPixels)
        {
            for (glm::vec2& point : clipped)
                point = snapPointToPixels(point, metrics);
        }

        buffer.addColoredPolygon(clipped, toGlm(value.color));
    }
} // namespace

void gts::ui::detail::buildUiCommandBuffer(UiCommandBuffer&                                 buffer,
                                           const UiVisualList&                              visualList,
                                           IUiResourceProvider*                             resources,
                                           const std::unordered_map<UiHandle, BitmapFont*>& textBindings,
                                           const UiSurfaceMetrics&                          metrics)
{
    buffer.clear();

    for (const UiVisualPrimitive& primitive : visualList.primitives)
    {
        std::visit(
            [&](const auto& value)
            {
                using T = std::decay_t<decltype(value)>;

                if constexpr (std::is_same_v<T, UiRectPrimitive>)
                {
                    const UiRect clipped = intersectRect(value.bounds, value.clipRect);
                    if (isEmptyRect(clipped))
                        return;

                    if (value.cornerRadius > 0.0f)
                    {
                        emitRoundedRect(buffer, value, metrics);
                        return;
                    }

                    const UiRect snapped = snapRectToPixels(clipped, metrics);
                    buffer.addColoredQuad(snapped.x, snapped.y, snapped.width, snapped.height, toGlm(value.color));
                }
                else if constexpr (std::is_same_v<T, UiImagePrimitive>)
                {
                    if (!resources && value.textureID == 0)
                        return;
                    if (value.textureID == 0 && value.imageAsset.empty())
                        return;

                    const texture_id_type textureId =
                        value.textureID != 0 ? value.textureID
                        : value.colorSpace   ? resources->requestTexture(value.imageAsset, *value.colorSpace)
                                             : resources->requestTexture(value.imageAsset);
                    if (textureId == 0)
                        return;

                    UiRect      bounds = value.bounds;
                    const float aspect = metrics.aspect();
                    if (value.fitInside && value.imageAspect > 0.0f)
                    {
                        const float c      = std::abs(std::cos(value.rotation));
                        const float s      = std::abs(std::sin(value.rotation));
                        const float height = std::min(bounds.width * aspect / (value.imageAspect * c + s),
                                                      bounds.height / (value.imageAspect * s + c));
                        const float width  = height * value.imageAspect / aspect;
                        bounds.x += (bounds.width - width) * 0.5f;
                        bounds.y += (bounds.height - height) * 0.5f;
                        bounds.width  = width;
                        bounds.height = height;
                    }

                    if (std::abs(value.rotation) > 0.000001f)
                    {
                        if (isEmptyRect(intersectRect(value.bounds, value.clipRect)))
                            return;
                        const UiRect snapped = snapRectToPixels(bounds, metrics);
                        buffer.addTexturedQuadUvRotated(snapped.x,
                                                        snapped.y,
                                                        snapped.width,
                                                        snapped.height,
                                                        textureId,
                                                        {0.0f, 0.0f},
                                                        {1.0f, 1.0f},
                                                        value.rotation,
                                                        toGlm(value.tint),
                                                        value.fitInside ? aspect : 1.0f);
                        return;
                    }

                    emitTexturedQuadClipped(buffer,
                                            bounds,
                                            value.clipRect,
                                            textureId,
                                            {0.0f, 0.0f},
                                            {1.0f, 1.0f},
                                            toGlm(value.tint),
                                            metrics);
                }
                else if constexpr (std::is_same_v<T, UiNineSlicePrimitive>)
                {
                    if (!resources || value.imageAsset.empty())
                        return;

                    const texture_id_type textureId = resources->requestClampedTexture(value.imageAsset);
                    if (textureId == 0)
                        return;

                    emitNineSlice(buffer, value, textureId, resources->getTextureDimensions(textureId), metrics);
                }
                else if constexpr (std::is_same_v<T, UiTextPrimitive>)
                {
                    const auto it = textBindings.find(value.source);
                    if (it == textBindings.end() || !it->second)
                        return;

                    const UiRect snappedBounds = snapRectToPixels(value.bounds, metrics);
                    const UiRect snappedClip   = snapRectToPixels(value.clipRect, metrics);

                    GlyphLayoutEngine::appendUiTextInRect(buffer,
                                                          *it->second,
                                                          value.text,
                                                          snappedBounds,
                                                          snappedClip,
                                                          value.scale,
                                                          toGlm(value.color),
                                                          value.wrapMode,
                                                          value.horizontalAlign,
                                                          value.verticalAlign,
                                                          value.maxLines,
                                                          value.lineHeight,
                                                          value.letterSpacing,
                                                          value.verticalScale);
                }
                else if constexpr (std::is_same_v<T, UiLinePrimitive>)
                {
                    glm::vec2 start = {value.start.x, value.start.y};
                    glm::vec2 end   = {value.end.x, value.end.y};
                    if (!clipLineToRect(start, end, value.clipRect))
                        return;

                    start = snapPointToPixels(start, metrics);
                    end   = snapPointToPixels(end, metrics);
                    buffer.addColoredLine(start, end, value.thickness, toGlm(value.color));
                }
                else if constexpr (std::is_same_v<T, UiCirclePrimitive>)
                {
                    emitClippedCircle(buffer, value, metrics);
                }
            },
            primitive);
    }
}
