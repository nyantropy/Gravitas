#include "WaterIO.h"
#include "Uuid.h"
#include <stdexcept>
#include <utility>
namespace gts::scene
{
    Water readWater(const GtsJsonValue& node)
    {
        Water       water;
        const auto& a              = node.requireObject("appearance");
        water.appearance.textureId = a.requireNonBlankString("textureId");
        water.appearance.tint      = {a.requireVec3("tint"), a.requireFloat("opacity")};
        water.appearance.shading   = {.flowVelocity = {a.requireFloat("flowU"), a.requireFloat("flowV")},
                                      .displacement = a.requireFloat("displacement"),
                                      .turbulence   = a.requireFloat("turbulence"),
                                      .deepColor    = a.requireVec3("deepColor"),
                                      .absorption   = a.requireFloat("absorption"),
                                      .refraction   = a.requireFloat("refraction"),
                                      .foam         = a.requireFloat("foam")};
        const auto& type           = node.requireString("type");
        if (type == "waterSurface")
        {
            auto& surface   = std::get<PaintedWater>(water.shape);
            surface.origin  = {node.requireFloat("originX"), node.requireFloat("originZ")};
            surface.spacing = {node.requireFloat("spacingX"), node.requireFloat("spacingZ")};
            surface.size    = {node.requireInt32("cellsX"), node.requireInt32("cellsZ")};
            surface.uvScale = node.requireFloat("uvScale");
            surface.swapUV  = node.requireBool("swapUV");
            for (const auto& run : node.requireArray("runs", 1))
            {
                if (!run.isArray() || run.asArray().size() != 3 || !run.at(0)->tryInt32() || !run.at(1)->tryInt32() ||
                    !run.at(2)->tryInt32())
                    throw std::invalid_argument("Water run needs integer row, column and length");
                surface.runs.push_back({*run.at(0)->tryInt32(), *run.at(1)->tryInt32(), *run.at(2)->tryInt32()});
            }
        }
        else if (type == "watercourse")
        {
            auto& points = water.shape.emplace<Watercourse>().points;
            points.clear();
            for (const auto& point : node.requireArray("points", 2))
                points.push_back({point.requireVec3("position"), point.requireFloat("width")});
        }
        else
        {
            auto& fall        = water.shape.emplace<Waterfall>();
            fall.lip          = node.requireVec3("lip");
            fall.landing      = node.requireVec3("landing");
            fall.direction    = {node.requireFloat("directionX"), node.requireFloat("directionZ")};
            fall.width        = node.requireFloat("width");
            fall.landingWidth = node.requireFloat("landingWidth");
            fall.arc          = node.requireFloat("arc");
            fall.breakup      = node.requireFloat("breakup");
            fall.fan          = node.requireFloat("fan");
            fall.spray        = node.requireFloat("spray");
            if (node.find("sprayId"))
                fall.sprayId = node.requireNonBlankString("sprayId");
        }
        const auto* fall = std::get_if<Waterfall>(&water.shape);
        if (!Uuid::valid(water.appearance.textureId) || (fall && !fall->sprayId.empty() && !Uuid::valid(fall->sprayId)))
            throw std::invalid_argument("Invalid water texture or spray UUID");
        return water;
    }
    void writeWater(GtsJsonValue::Object& node, const Water& water)
    {
        const auto& a = water.appearance;
        const auto& s = a.shading;
        node.emplace_back("appearance",
                          GtsJsonValue::Object{{"textureId", a.textureId},
                                               {"tint", glm::vec3(a.tint)},
                                               {"opacity", a.tint.a},
                                               {"flowU", s.flowVelocity.x},
                                               {"flowV", s.flowVelocity.y},
                                               {"displacement", s.displacement},
                                               {"turbulence", s.turbulence},
                                               {"deepColor", s.deepColor},
                                               {"absorption", s.absorption},
                                               {"refraction", s.refraction},
                                               {"foam", s.foam}});
        if (const auto* mask = std::get_if<PaintedWater>(&water.shape))
        {
            node.emplace_back("type", "waterSurface");
            node.emplace_back("originX", mask->origin.x);
            node.emplace_back("originZ", mask->origin.y);
            node.emplace_back("spacingX", mask->spacing.x);
            node.emplace_back("spacingZ", mask->spacing.y);
            node.emplace_back("cellsX", mask->size.x);
            node.emplace_back("cellsZ", mask->size.y);
            node.emplace_back("uvScale", mask->uvScale);
            node.emplace_back("swapUV", mask->swapUV);
            GtsJsonValue::Array runs;
            for (const auto& run : mask->runs)
                runs.emplace_back(GtsJsonValue::Array{run.z, run.x, run.count});
            node.emplace_back("runs", std::move(runs));
        }
        else if (const auto* course = std::get_if<Watercourse>(&water.shape))
        {
            node.emplace_back("type", "watercourse");
            GtsJsonValue::Array points;
            for (const auto& p : course->points)
                points.emplace_back(GtsJsonValue::Object{{"position", p.position}, {"width", p.width}});
            node.emplace_back("points", std::move(points));
        }
        else
        {
            const auto& f = std::get<Waterfall>(water.shape);
            node.emplace_back("type", "waterfall");
            node.emplace_back("lip", f.lip);
            node.emplace_back("landing", f.landing);
            node.emplace_back("directionX", f.direction.x);
            node.emplace_back("directionZ", f.direction.y);
            node.emplace_back("width", f.width);
            node.emplace_back("landingWidth", f.landingWidth);
            node.emplace_back("arc", f.arc);
            node.emplace_back("breakup", f.breakup);
            node.emplace_back("fan", f.fan);
            node.emplace_back("spray", f.spray);
            if (!f.sprayId.empty())
                node.emplace_back("sprayId", f.sprayId);
        }
    }
} // namespace gts::scene
