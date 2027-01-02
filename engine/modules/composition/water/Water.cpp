#include "Water.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <map>

namespace gts::scene
{
    namespace
    {
        void require(bool valid, std::string_view reason)
        {
            if (!valid)
                throw std::invalid_argument(std::string(reason));
        }
        void checkMask(const PaintedWater& surface)
        {
            require(surface.size.x >= 1 && surface.size.x <= 1024 && surface.size.y >= 1 && surface.size.y <= 1024 &&
                        surface.size.x * surface.size.y <= 262144,
                    "Water mask needs 1 to 1024 cells per axis and at most 262144 cells");
            int z = -1, end = 0;
            for (const auto& run : surface.runs)
            {
                require(run.z >= 0 && run.z < surface.size.y && run.x >= 0 && run.x < surface.size.x && run.count > 0 &&
                            run.count <= surface.size.x - run.x && (run.z > z || (run.z == z && run.x > end)),
                        "Water runs must be sorted, merged and inside the mask");
                z   = run.z;
                end = run.x + run.count;
            }
        }
        void connect(WaterMesh& mesh, int stride)
        {
            const auto i     = uint32_t(mesh.vertices.size() - 1);
            const auto above = i - stride;
            mesh.indices.insert(mesh.indices.end(), {above - 1, above, i, above - 1, i, i - 1});
        }
    } // namespace
    void PaintedWater::fill()
    {
        runs.clear();
        checkMask(*this);
        for (int z = 0; z < size.y; ++z)
            runs.push_back({z, 0, size.x});
    }
    bool PaintedWater::paint(glm::ivec2 cell, int radius, bool erase)
    {
        checkMask(*this);
        require(radius >= 0 && radius <= 1024, "Invalid water brush radius");
        if (cell.x < -radius || cell.y < -radius || cell.x >= size.x + radius || cell.y >= size.y + radius)
            return false;
        const auto before = runs;
        for (int z = std::max(0, cell.y - radius); z <= std::min(size.y - 1, cell.y + radius); ++z)
        {
            const int half = int(std::sqrt(radius * radius - (z - cell.y) * (z - cell.y)));
            const int left = std::max(0, cell.x - half), right = std::min(size.x, cell.x + half + 1);
            if (left >= right)
                continue;
            auto              start = std::ranges::lower_bound(runs, z, {}, &WaterRun::z);
            auto              end   = start;
            std::vector<bool> row(size.x);
            while (end != runs.end() && end->z == z)
            {
                std::fill_n(row.begin() + end->x, end->count, true);
                ++end;
            }
            std::fill(row.begin() + left, row.begin() + right, !erase);
            auto pos = runs.erase(start, end);
            for (int x = 0; x < size.x;)
            {
                if (!row[x])
                {
                    ++x;
                    continue;
                }
                const int first = x++;
                while (x < size.x && row[x])
                    ++x;
                pos = runs.insert(pos, {z, first, x - first}) + 1;
            }
        }
        return before != runs;
    }

    void Water::validate(const assets::AssetCatalog& catalog) const
    {
        const auto& location = catalog.resolve({assets::AssetKind::Texture, appearance.textureId});
        require(location.textureRole == "normal", "Water requires a normal texture with height in alpha");
        if (const auto* fall = std::get_if<Waterfall>(&shape); fall && !fall->sprayId.empty())
            catalog.resolve({assets::AssetKind::Particle, fall->sprayId});
        validateAppearance();
    }

    void Water::validateAppearance() const
    {
        const auto& a = appearance.shading;
        require(glm::all(glm::greaterThanEqual(appearance.tint, glm::vec4(0))) &&
                    glm::all(glm::lessThanEqual(appearance.tint, glm::vec4(1))) &&
                    glm::all(glm::greaterThanEqual(a.deepColor, glm::vec3(0))) &&
                    glm::all(glm::lessThanEqual(a.deepColor, glm::vec3(1))) &&
                    std::isfinite(glm::length(a.flowVelocity)) && a.displacement >= 0 && a.displacement <= 10 &&
                    a.turbulence >= 0 && a.turbulence <= 1 && a.foam >= 0 && a.foam <= 1 && a.refraction >= 0 &&
                    a.refraction <= .1f && a.absorption >= 0 && std::isfinite(a.absorption),
                "Invalid water appearance");
    }

    glm::vec3 Water::displacementBounds(glm::vec3 scale) const
    {
        float margin = appearance.shading.displacement;
        // A painted surface has unit vertex coverage and its waves move only along the local normal.
        if (std::holds_alternative<PaintedWater>(shape))
            return {0, margin / scale.y, 0};
        if (const auto* fall = std::get_if<Waterfall>(&shape))
            margin =
                std::max(margin, .085f * fall->fan * std::min((fall->lip.y - fall->landing.y) * scale.y / 6.f, 1.f));
        return margin / scale;
    }
    WaterGeometry Water::geometry(glm::vec3 scale) const
    {
        require(glm::all(glm::greaterThan(scale, glm::vec3(.00001f))) &&
                    glm::all(glm::lessThanEqual(scale, glm::vec3(10000))),
                "Invalid water scale");
        validateAppearance();
        WaterGeometry   result;
        auto&           mesh = result.surface;
        const glm::vec2 planar{scale.x, scale.z};
        if (const auto* mask = std::get_if<PaintedWater>(&shape))
        {
            checkMask(*mask);
            require(!mask->runs.empty(), "Paint at least one water cell");
            const auto spacing = mask->spacing * planar;
            require(glm::all(glm::greaterThanEqual(spacing, glm::vec2(.001f))) &&
                        glm::all(glm::lessThanEqual(spacing, glm::vec2(512))) && mask->uvScale > 0 &&
                        mask->uvScale <= 100 && std::isfinite(glm::length(mask->origin)),
                    "Invalid water spacing, origin or UV scale");
            const auto splits  = glm::ivec2(glm::ceil(spacing * 1.6f));
            size_t     samples = 0;
            for (const auto& run : mask->runs)
                samples += size_t(run.count) * splits.x * splits.y;
            require(samples <= 262144, "Water surface exceeds the subdivision limit");
            std::map<std::pair<int, int>, uint32_t> corners;
            const auto                              vertex = [&](int x, int z)
            {
                const auto [it, added] = corners.try_emplace(std::pair{x, z}, uint32_t(mesh.vertices.size()));
                if (added)
                {
                    const auto p  = mask->origin + mask->spacing * glm::vec2(x, z) / glm::vec2(splits);
                    auto       uv = p * planar * mask->uvScale;
                    if (mask->swapUV)
                        std::swap(uv.x, uv.y);
                    mesh.vertices.push_back({.pos = {p.x, 0, p.y}, .texCoord = uv});
                }
                return it->second;
            };
            for (const auto& run : mask->runs)
                for (int z = run.z * splits.y; z < (run.z + 1) * splits.y; ++z)
                    for (int x = run.x * splits.x; x < (run.x + run.count) * splits.x; ++x)
                    {
                        const auto a = vertex(x, z), b = vertex(x, z + 1), c = vertex(x + 1, z + 1),
                                   d = vertex(x + 1, z);
                        mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
                    }
        }
        else if (const auto* stream = std::get_if<Watercourse>(&shape))
        {
            const auto& points = stream->points;
            require(points.size() >= 2 && points.size() <= 1024, "A watercourse needs 2 to 1024 points");
            std::vector<glm::vec3> directions;
            float                  width = 0;
            for (size_t i = 0; i < points.size(); ++i)
            {
                const auto& p = points[i];
                require(p.width >= .001f && p.width <= 256 && std::isfinite(glm::length(p.position)),
                        "Invalid bank at point " + std::to_string(i + 1));
                width = std::max(width, p.width);
                if (!i)
                    continue;
                auto delta = p.position - points[i - 1].position;
                delta.y    = 0;
                require(glm::length(delta) > .001f, "Coincident watercourse points at " + std::to_string(i + 1));
                directions.push_back(glm::normalize(delta));
            }
            const int columns  = int(std::clamp(std::ceil(width * std::max(scale.x, scale.z) * 1.6f), 1.f, 256.f));
            float     distance = 0;
            glm::vec3 lastBank{};
            for (size_t i = 0; i < points.size(); ++i)
            {
                const auto before = directions[i ? i - 1 : 0], after = directions[std::min(i, directions.size() - 1)];
                require(glm::dot(before, after) > -.98f, "Reverse bend at point " + std::to_string(i + 1));
                const auto tangent = glm::normalize(before + after);
                const auto bank    = glm::cross(tangent, glm::vec3(0, 1, 0)) *
                                     (.5f * points[i].width / std::max(.5f, glm::dot(tangent, before)));
                if (i)
                {
                    const auto delta = points[i].position - points[i - 1].position;
                    const auto turn  = bank - lastBank;
                    require(glm::dot(delta + turn, before) > 0 && glm::dot(delta - turn, before) > 0,
                            "Folded watercourse segment at point " + std::to_string(i + 1) +
                                ". Narrow the banks or move the bend");
                    const float length = glm::length(delta * scale);
                    require(length <= 4096, "Watercourse segment too long");
                    const int rows = std::max(1, int(std::ceil(length * 2)));
                    require(mesh.vertices.size() + size_t(rows + 1) * (columns + 1) <= 262144,
                            "Watercourse exceeds the subdivision limit");
                    for (int r = i == 1 ? 0 : 1; r <= rows; ++r)
                    {
                        const float t      = float(r) / rows;
                        const auto  centre = points[i - 1].position + t * delta;
                        const auto  side   = glm::mix(lastBank, bank, t);
                        for (int j = 0; j <= columns; ++j)
                        {
                            const float u = float(j) / columns;
                            mesh.vertices.push_back(
                                {.pos      = centre + (2 * u - 1) * side,
                                 .texCoord = {u * glm::length(side * scale) * .28f, (distance + t * length) * .14f}});
                            if (j && (r || i > 1))
                                connect(mesh, columns + 1);
                        }
                    }
                    distance += length;
                }
                lastBank = bank;
            }
        }
        else
        {
            const auto& fall = std::get<Waterfall>(shape);
            const auto  lip = fall.lip * scale, foot = fall.landing * scale;
            const float drop = lip.y - foot.y;
            const float span = glm::length(fall.direction * planar);
            require(std::isfinite(glm::length(lip)) && std::isfinite(glm::length(foot)) && drop > .001f &&
                        drop <= 1024 && glm::distance(lip, foot) <= 2048,
                    "Waterfall landing must be below its lip within 1024 m");
            require(std::abs(glm::length(fall.direction) - 1) < .001f && fall.width > 0 && fall.landingWidth > 0 &&
                        fall.width * span <= 512 && fall.landingWidth * span <= 512 && fall.arc >= 0 && fall.arc <= 1 &&
                        fall.breakup >= 0 && fall.breakup <= 2 && fall.fan >= 0 && fall.fan <= 4 && fall.spray >= 0 &&
                        fall.spray <= 100,
                    "Invalid waterfall width, direction, arc, breakup, fan or spray");
            const auto  side  = glm::normalize(glm::vec3(fall.direction.x, 0, fall.direction.y) * scale);
            const auto  back  = glm::cross(glm::vec3(0, 1, 0), side);
            const float width = fall.width * span, endWidth = fall.landingWidth * span;
            // Equal time intervals along a ballistic arc stretch the falling texture as it accelerates.
            const float duration = std::sqrt(2 * drop / 9.81f);
            const float strength = std::min(drop / 6.f, 1.f);
            const int   steps    = std::clamp(int(glm::distance(lip, foot) * 4), 12, 1024);
            const int   columns  = std::clamp(int(width * 11), 10, 128);
            const float phase = lip.z, speed = 1.08f + .09f * std::cos(phase);
            for (int row = 0; row <= steps; ++row)
            {
                const float t      = float(row) / steps;
                auto        center = glm::mix(lip, foot, t);
                center.y += fall.arc * drop * t * (1 - t);
                const float spray = glm::smoothstep(.65f, 1.f, t);
                for (int col = 0; col <= columns; ++col)
                {
                    const float u           = float(col) / columns;
                    const float tongue      = std::sin(u * 18 + phase + 2 * t) + .4f * std::cos(u * 53 - 3 * t);
                    const float ripple      = std::sin(u * 125 + t * 9 + phase);
                    const float edge        = std::abs(u - .5f) * 2;
                    const float corrugation = std::min(strength, width) * (.17f * tongue + .07f * ripple);
                    const float light       = .93f - .14f * tongue + .08f * ripple + .38f * spray;
                    const auto  point =
                        center +
                        back * fall.breakup *
                            (corrugation * (1 + 2 * t) + edge * edge * .41f * std::min(strength, width)) +
                        side *
                            ((u - .5f) * glm::mix(width, endWidth, spray) +
                             fall.breakup * std::min(strength, .8f * width) * .31f * std::sin(8 * t + phase + u * 3));
                    mesh.vertices.push_back(
                        {.pos      = point / scale,
                         .color    = {light, light, light, 1 - glm::smoothstep(.69f, 1.f, edge)},
                         .texCoord = {phase + u * width * .28f + .015f * tongue, t * duration * speed}});
                    if (row && col)
                        connect(mesh, columns + 1);
                }
            }
            // A shallow fan rolls out from the foot of each cascade.
            if (fall.fan > 0)
            {
                const float   size = strength * fall.fan;
                constexpr int rows = 8;
                for (int col = 0; col <= columns; ++col)
                {
                    const float u     = float(col) / columns;
                    const float crest = .18f + .05f * std::sin(col * 1.4f);
                    for (int row = 0; row <= rows; ++row)
                    {
                        const float t      = float(row) / rows;
                        const float length = 1.91f + .13f * std::cos(col * 1.7f);
                        const auto point = foot + back * (size * (.58f - t * length)) +
                                           glm::vec3(0, size * (crest * std::sin(t * glm::pi<float>()) - .14f * t), 0) +
                                           side * ((u - .5f) * (endWidth + t * 1.7f * size));
                        result.fan.vertices.push_back({.pos      = point / scale,
                                                       .color    = {1, 1, 1, 1 - t},
                                                       .texCoord = {t * .72f, u * width * .42f}});
                        if (row && col)
                            connect(result.fan, rows + 1);
                    }
                }
            }
        }
        auto& bounds = result.bounds;
        bounds.min = bounds.max = mesh.vertices.front().pos;
        for (const auto* part : {&mesh, &result.fan})
            for (const auto& vertex : part->vertices)
            {
                require(std::isfinite(glm::length(vertex.pos)) && std::isfinite(glm::length(vertex.texCoord)),
                        "Non-finite water vertex");
                bounds.min = glm::min(bounds.min, vertex.pos);
                bounds.max = glm::max(bounds.max, vertex.pos);
            }
        bounds.min -= displacementBounds(scale);
        bounds.max += displacementBounds(scale);
        return result;
    }
} // namespace gts::scene
