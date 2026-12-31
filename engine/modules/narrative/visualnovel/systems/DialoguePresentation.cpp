#include "Uuid.h"
#include "DialoguePresentation.h"

#include <array>
#include <stdexcept>
#include <utility>

#include "EnumName.h"
#include "GtsJsonParser.h"
#include "GtsJsonValue.h"

namespace gts::vn
{
    namespace
    {
        constexpr std::array modes{EnumName{DialogueMode::World, "world"},
                                   EnumName{DialogueMode::VisualNovel, "vn"},
                                   EnumName{DialogueMode::Ambient, "ambient"}};

        DialogueMode readMode(const GtsJsonValue& value)
        {
            const auto& name = value.requireString("mode");
            const auto  mode = enumValue(modes, name);
            if (!mode)
                throw std::invalid_argument("Unknown presentation mode " + name);
            return *mode;
        }

        DialoguePresentation
        readPresentation(const GtsJsonValue&            json,
                         const dialogue::DialogueGraph& graph,
                         dialogue::DialogueReadMode     validationMode = dialogue::DialogueReadMode::Playback)
        {
            DialoguePresentation result;
            json.requireOnlyKeys({"version", "assetId", "graph", "mode", "stages", "nodes"});
            if (json.requireInt32("version") != 2)
                throw std::invalid_argument("Unsupported dialogue presentation version");
            result.assetId = json.requireNonBlankString("assetId");
            if (!Uuid::valid(result.assetId) || !Uuid::valid(graph.assetId) ||
                json.requireString("graph") != graph.assetId)
                throw std::invalid_argument("Expected presentation for " + graph.id);
            result.mode = readMode(json);
            result.stages.clear();
            for (const auto& source : json.requireArray("stages", 1))
            {
                source.requireOnlyKeys({"background", "portraits"});
                auto& stage      = result.stages.emplace_back();
                stage.background = source.requireString("background");
                if (!stage.background.empty() && !Uuid::valid(stage.background))
                    throw std::invalid_argument("Expected texture UUID");
                for (const auto& item : source.requireArray("portraits"))
                {
                    item.requireOnlyKeys({"image", "x", "y", "width", "height"});
                    auto& portrait = stage.portraits.emplace_back();
                    portrait.image = item.requireNonBlankString("image");
                    if (!portrait.image.empty() && !Uuid::valid(portrait.image))
                        throw std::invalid_argument("Expected texture UUID");
                    portrait.position = {item.requireFloat("x", {0, 1}), item.requireFloat("y", {0, 1})};
                    portrait.size     = {item.requireFloat("width", {.01f, 2}), item.requireFloat("height", {.01f, 2})};
                }
            }
            for (const auto& [id, source] : json.objectOrEmpty("nodes"))
            {
                source.requireOnlyKeys(
                    {"mode", "stage", "fade", "portrait", "appear", "shake", "amplitude", "frequency"});
                auto& entry = result.nodes[id];
                if (source.find("mode"))
                    entry.mode = readMode(source);
                entry.stage         = source.int32Or("stage", 0, {0});
                entry.fadeSeconds   = source.floatOr("fade", 0, {0, 10});
                entry.portrait      = source.int32Or("portrait", 0, {0});
                entry.appearSeconds = source.floatOr("appear", 0, {0, 10});
                entry.shakeSeconds  = source.floatOr("shake", 0, {0, 10});
                entry.amplitude     = source.floatOr("amplitude", entry.amplitude, {0, .2f});
                entry.frequency     = source.floatOr("frequency", entry.frequency, {1, 60});
            }
            result.validate(graph, validationMode);
            return result;
        }
    } // namespace

    const DialogueCue& DialoguePresentation::cue(const std::string& id) const
    {
        static const DialogueCue inherited;
        const auto               found = nodes.find(id);
        return found == nodes.end() ? inherited : found->second;
    }

    std::string DialoguePresentation::ambientConflict(const dialogue::DialogueGraph& graph) const
    {
        for (const auto& [id, node] : graph.nodes)
            if (!node.choices.empty())
                return id + " has choices. Ambient speech must be linear.";
        for (const auto& [id, entry] : nodes)
            if (entry.mode || entry.fadeSeconds > 0)
                return id + " has a mode override or fade. Ambient speech cannot switch modes.";
        return {};
    }

    void DialoguePresentation::validate(const dialogue::DialogueGraph& graph,
                                        dialogue::DialogueReadMode     validationMode) const
    {
        if (stages.empty())
            throw std::invalid_argument("Missing default stage");
        if (mode == DialogueMode::Ambient)
        {
            const auto conflict = ambientConflict(graph);
            if (!conflict.empty())
                throw std::invalid_argument(conflict);
            if (validationMode == dialogue::DialogueReadMode::Playback)
            {
                const auto topology = graph.topology();
                if (!topology.loops.empty())
                    throw std::invalid_argument(topology.loops.begin()->first + " closes an automatic Ambient loop");
            }
        }
        for (const auto& [id, entry] : nodes)
        {
            if (!graph.nodes.contains(id))
                throw std::invalid_argument("Unknown presentation node " + id);
            if (entry.mode == DialogueMode::Ambient)
                throw std::invalid_argument(id + " cannot transition into or out of ambient speech.");
            if (entry.stage < 0 || std::cmp_greater_equal(entry.stage, stages.size()))
                throw std::invalid_argument(id + " references a missing stage");
            if ((entry.portrait != 0 || entry.appearSeconds > 0 || entry.shakeSeconds > 0) &&
                (entry.portrait < 0 || std::cmp_greater_equal(entry.portrait, stages[entry.stage].portraits.size())))
                throw std::invalid_argument(id + " needs a portrait for its animation");
        }
    }

    DialoguePresentation DialoguePresentation::load(const std::filesystem::path&   path,
                                                    const dialogue::DialogueGraph& graph,
                                                    dialogue::DialogueReadMode     validationMode)
    {
        try
        {
            return readPresentation(GtsJsonParser::loadFile(path), graph, validationMode);
        }
        catch (const std::invalid_argument& error)
        {
            throw std::invalid_argument(path.string() + " " + error.what());
        }
    }

    void DialoguePresentation::save(const std::filesystem::path& path, const dialogue::DialogueGraph& graph) const
    {
        GtsJsonValue::Array layouts;
        for (const auto& stage : stages)
        {
            GtsJsonValue::Array portraits;
            for (const auto& p : stage.portraits)
                portraits.emplace_back(GtsJsonValue::Object{{"image", p.image},
                                                            {"x", p.position.x},
                                                            {"y", p.position.y},
                                                            {"width", p.size.x},
                                                            {"height", p.size.y}});
            layouts.emplace_back(
                GtsJsonValue::Object{{"background", stage.background}, {"portraits", std::move(portraits)}});
        }
        GtsJsonValue::Object overrides;
        for (const auto& [id, entry] : nodes)
        {
            GtsJsonValue item = GtsJsonValue::Object{};
            if (entry.mode)
                item.set("mode", std::string(enumName(modes, *entry.mode).value()));
            if (entry.stage)
                item.set("stage", entry.stage);
            if (entry.fadeSeconds)
                item.set("fade", entry.fadeSeconds);
            if (entry.portrait)
                item.set("portrait", entry.portrait);
            if (entry.appearSeconds)
                item.set("appear", entry.appearSeconds);
            if (entry.shakeSeconds)
                item.set("shake", entry.shakeSeconds);
            if (entry.amplitude != DialogueCue{}.amplitude)
                item.set("amplitude", entry.amplitude);
            if (entry.frequency != DialogueCue{}.frequency)
                item.set("frequency", entry.frequency);
            if (!item.asObject().empty())
                overrides.emplace_back(id, std::move(item));
        }
        const GtsJsonValue json = GtsJsonValue::Object{{"version", 2},
                                                       {"assetId", assetId},
                                                       {"graph", graph.assetId},
                                                       {"mode", std::string(enumName(modes, mode).value())},
                                                       {"stages", std::move(layouts)},
                                                       {"nodes", std::move(overrides)}};
        readPresentation(json, graph);
        GtsJsonParser::replaceFile(path, json);
    }
} // namespace gts::vn
