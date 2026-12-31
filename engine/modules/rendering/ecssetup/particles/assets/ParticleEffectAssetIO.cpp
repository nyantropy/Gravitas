#include "ParticleEffectAssetIO.h"
#include "Uuid.h"
#include "GtsJsonParser.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

#include "ParticleGraphAuthoring.h"
#include "ParticleModuleAuthoring.h"
#include "ParticleProgramCompiler.h"

namespace
{
    bool readVec2(const GtsJsonValue* source, glm::vec2& value)
    {
        const auto* array = source == nullptr ? nullptr : source->tryArray();
        if (array == nullptr || array->size() != 2u)
            return false;
        const auto x = (*array)[0].tryFloat();
        const auto y = (*array)[1].tryFloat();
        if (!x || !y)
            return false;
        value = {*x, *y};
        return true;
    }

    bool readVec4(const GtsJsonValue* source, glm::vec4& value)
    {
        const auto* array = source == nullptr ? nullptr : source->tryArray();
        if (array == nullptr || array->size() != 4u)
            return false;
        const auto x = (*array)[0].tryFloat();
        const auto y = (*array)[1].tryFloat();
        const auto z = (*array)[2].tryFloat();
        const auto w = (*array)[3].tryFloat();
        if (!x || !y || !z || !w)
            return false;
        value = {*x, *y, *z, *w};
        return true;
    }

    bool readColorCurve(const GtsJsonValue* source, ParticleColorCurve& curve)
    {
        const auto* array = source == nullptr ? nullptr : source->tryArray();
        if (array == nullptr)
            return false;

        ParticleColorCurve parsed;
        for (const auto& point : *array)
        {
            const auto* fields = point.tryArray();
            if (fields == nullptr || fields->size() != 2u)
                return false;
            const auto time = (*fields)[0].tryFloat();
            glm::vec4  color;
            if (!time || !readVec4(&(*fields)[1], color))
                return false;
            parsed.push_back({*time, color});
        }
        curve = std::move(parsed);
        return true;
    }

    bool readFloatCurve(const GtsJsonValue* source, ParticleFloatCurve& curve)
    {
        const auto* array = source == nullptr ? nullptr : source->tryArray();
        if (array == nullptr)
            return false;

        ParticleFloatCurve parsed;
        for (const auto& point : *array)
        {
            const auto* fields = point.tryArray();
            if (fields == nullptr || fields->size() != 2u)
                return false;
            const auto time  = (*fields)[0].tryFloat();
            const auto value = (*fields)[1].tryFloat();
            if (!time || !value)
                return false;
            parsed.push_back({*time, *value});
        }
        curve = std::move(parsed);
        return true;
    }

    bool readBursts(const GtsJsonValue* source, std::vector<ParticleBurst>& bursts)
    {
        const auto* array = source == nullptr ? nullptr : source->tryArray();
        if (array == nullptr)
            return false;

        std::vector<ParticleBurst> parsed;
        for (const auto& point : *array)
        {
            const auto* fields = point.tryArray();
            if (fields == nullptr || fields->size() != 5u)
                return false;
            const auto time     = (*fields)[0].tryFloat();
            const auto countMin = (*fields)[1].tryUInt32();
            const auto countMax = (*fields)[2].tryUInt32();
            const auto interval = (*fields)[3].tryFloat();
            const auto repeat   = (*fields)[4].tryUInt32();
            if (!time || !countMin || !countMax || !interval || !repeat)
                return false;
            parsed.push_back({*time, *countMin, *countMax, *interval, *repeat});
        }
        bursts = std::move(parsed);
        return true;
    }

    GtsJsonValue colorCurveJson(const ParticleColorCurve& curve)
    {
        GtsJsonValue::Array array;
        for (const auto& point : curve)
            array.emplace_back(GtsJsonValue::Array{
                point.t, GtsJsonValue::Array{point.color.x, point.color.y, point.color.z, point.color.w}});
        return array;
    }

    GtsJsonValue floatCurveJson(const ParticleFloatCurve& curve)
    {
        GtsJsonValue::Array array;
        for (const auto& point : curve)
            array.emplace_back(GtsJsonValue::Array{point.t, point.value});
        return array;
    }

    GtsJsonValue burstsJson(const std::vector<ParticleBurst>& bursts)
    {
        GtsJsonValue::Array array;
        for (const auto& burst : bursts)
            array.emplace_back(GtsJsonValue::Array{
                burst.time, burst.countMin, burst.countMax, burst.repeatInterval, burst.repeatCount});
        return array;
    }

    GtsJsonValue moduleParameterJson(const gts::particles::ParticleModuleParameter& parameter)
    {
        GtsJsonValue value;
        switch (parameter.type)
        {
        case gts::particles::ParticleModuleParameterType::Float:
            value = parameter.floatValue;
            break;
        case gts::particles::ParticleModuleParameterType::UInt:
        case gts::particles::ParticleModuleParameterType::Enum:
            value = parameter.uintValue;
            break;
        case gts::particles::ParticleModuleParameterType::Bool:
            value = parameter.boolValue;
            break;
        case gts::particles::ParticleModuleParameterType::String:
            value = parameter.stringValue;
            break;
        case gts::particles::ParticleModuleParameterType::FloatCurve:
            value = floatCurveJson(parameter.floatCurveValue);
            break;
        case gts::particles::ParticleModuleParameterType::ColorGradient:
            value = colorCurveJson(parameter.colorGradientValue);
            break;
        case gts::particles::ParticleModuleParameterType::BurstTimeline:
            value = burstsJson(parameter.burstTimelineValue);
            break;
        }
        return value;
    }

    GtsJsonValue moduleJson(const gts::particles::ParticleModuleInstance& module)
    {
        GtsJsonValue::Object parameters;
        for (const auto& parameter : module.parameters)
            parameters.emplace_back(parameter.id, moduleParameterJson(parameter));
        return GtsJsonValue::Object{{"id", module.stableId},
                                    {"type", module.typeId},
                                    {"displayName", module.displayName},
                                    {"enabled", module.enabled},
                                    {"parameters", std::move(parameters)}};
    }

    GtsJsonValue graphJson(const ParticleEffectGraph& graph)
    {
        GtsJsonValue::Array nodes, links, frames, comments;
        for (const auto& node : graph.nodes)
            nodes.emplace_back(
                GtsJsonValue::Object{{"id", node.id},
                                     {"moduleStableId", node.moduleStableId},
                                     {"frameId", node.frameId},
                                     {"position", GtsJsonValue::Array{node.position.x, node.position.y}}});
        for (const auto& link : graph.links)
            links.emplace_back(GtsJsonValue::Object{{"id", link.id},
                                                    {"from", link.fromNodeId},
                                                    {"fromPort", link.fromPortId},
                                                    {"to", link.toNodeId},
                                                    {"toPort", link.toPortId}});
        for (const auto& frame : graph.frames)
            frames.emplace_back(
                GtsJsonValue::Object{{"id", frame.id},
                                     {"title", frame.title},
                                     {"position", GtsJsonValue::Array{frame.position.x, frame.position.y}},
                                     {"size", GtsJsonValue::Array{frame.size.x, frame.size.y}}});
        for (const auto& comment : graph.comments)
            comments.emplace_back(
                GtsJsonValue::Object{{"id", comment.id},
                                     {"text", comment.text},
                                     {"position", GtsJsonValue::Array{comment.position.x, comment.position.y}}});
        return GtsJsonValue::Object{{"nodes", std::move(nodes)},
                                    {"links", std::move(links)},
                                    {"frames", std::move(frames)},
                                    {"comments", std::move(comments)}};
    }

    bool readModuleParameter(const GtsJsonValue* value, gts::particles::ParticleModuleParameter& parameter)
    {
        if (!value)
            return false;
        switch (parameter.type)
        {
        case gts::particles::ParticleModuleParameterType::Float:
            if (const auto number = value->tryFloat())
            {
                parameter.floatValue = *number;
                return true;
            }
            return false;
        case gts::particles::ParticleModuleParameterType::UInt:
        case gts::particles::ParticleModuleParameterType::Enum:
            if (const auto number = value->tryUInt32())
            {
                parameter.uintValue = *number;
                return true;
            }
            return false;
        case gts::particles::ParticleModuleParameterType::Bool:
            if (value->type() != GtsJsonValue::Type::Bool)
                return false;
            parameter.boolValue = value->asBool();
            return true;
        case gts::particles::ParticleModuleParameterType::String:
            if (value->type() != GtsJsonValue::Type::String)
                return false;
            parameter.stringValue = value->asString();
            return true;
        case gts::particles::ParticleModuleParameterType::FloatCurve:
            return readFloatCurve(value, parameter.floatCurveValue);
        case gts::particles::ParticleModuleParameterType::ColorGradient:
            return readColorCurve(value, parameter.colorGradientValue);
        case gts::particles::ParticleModuleParameterType::BurstTimeline:
            return readBursts(value, parameter.burstTimelineValue);
        }
        return false;
    }

    ParticleEffectEmitter readEmitter(const GtsJsonValue& source)
    {
        source.requireOnlyKeys({"id", "name", "localSpace", "flipbook", "modules", "graph"});
        ParticleEffectEmitter emitter;
        emitter.stableId   = source.requireNonBlankString("id");
        emitter.name       = source.requireString("name");
        emitter.localSpace = source.requireBool("localSpace");
        const auto& atlas  = source.requireObject("flipbook");
        atlas.requireOnlyKeys({"columns", "rows", "frameCount", "frameRate", "lifetimeDriven", "randomStart"});
        emitter.flipbook.columns        = atlas.requireInt32("columns", {.minimum = 1});
        emitter.flipbook.rows           = atlas.requireInt32("rows", {.minimum = 1});
        emitter.flipbook.frameCount     = atlas.requireInt32("frameCount", {.minimum = 1});
        emitter.flipbook.frameRate      = atlas.requireFloat("frameRate", {.minimum = 0.0f});
        emitter.flipbook.lifetimeDriven = atlas.requireBool("lifetimeDriven");
        emitter.flipbook.randomStart    = atlas.requireBool("randomStart");

        for (const auto& entry : source.requireArray("modules", 1))
        {
            entry.requireOnlyKeys({"id", "type", "displayName", "enabled", "parameters"});
            const auto& type       = entry.requireNonBlankString("type");
            const auto* definition = gts::particles::findParticleModuleDefinition(type);
            if (!definition)
                throw std::invalid_argument("Unknown particle module " + type);
            auto& module       = emitter.modules.emplace_back(gts::particles::makeDefaultModuleInstance(*definition));
            module.stableId    = entry.requireNonBlankString("id");
            module.displayName = entry.requireString("displayName");
            module.enabled     = entry.requireBool("enabled");
            const auto& fields = entry.requireObject("parameters");
            if (fields.asObject().size() != module.parameters.size())
                throw std::invalid_argument("Unexpected parameter count for " + type);
            for (auto& field : module.parameters)
                if (!readModuleParameter(fields.find(field.id), field))
                    throw std::invalid_argument("Invalid parameter " + type + "." + field.id);
        }
        const auto& graph = source.requireObject("graph");
        graph.requireOnlyKeys({"nodes", "links", "frames", "comments"});
        for (const auto& nodeObject : graph.requireArray("nodes", 1))
        {
            ParticleGraphNode node;
            node.id             = nodeObject.requireString("id");
            node.moduleStableId = nodeObject.requireString("moduleStableId");
            nodeObject.requireOnlyKeys({"id", "moduleStableId", "position", "frameId"});
            const auto* module = gts::particles::findParticleGraphModule(emitter, node.moduleStableId);
            if (!module)
                throw std::invalid_argument("Unknown particle module " + node.moduleStableId);
            node.typeId      = module->typeId;
            node.displayName = module->displayName;
            node.frameId     = nodeObject.requireString("frameId");
            if (!readVec2(nodeObject.find("position"), node.position))
                throw std::invalid_argument("Invalid particle graph coordinates");
            emitter.graph.nodes.push_back(std::move(node));
        }

        for (const auto& linkObject : graph.requireArray("links"))
        {
            ParticleGraphLink link;
            link.id         = linkObject.requireString("id");
            link.fromNodeId = linkObject.requireString("from");
            link.fromPortId = linkObject.requireString("fromPort");
            link.toNodeId   = linkObject.requireString("to");
            link.toPortId   = linkObject.requireString("toPort");
            emitter.graph.links.push_back(std::move(link));
        }

        for (const auto& frameObject : graph.requireArray("frames"))
        {
            ParticleGraphFrame frame;
            frame.id    = frameObject.requireString("id");
            frame.title = frameObject.requireString("title");
            if (!readVec2(frameObject.find("position"), frame.position))
                throw std::invalid_argument("Invalid particle graph coordinates");
            if (!readVec2(frameObject.find("size"), frame.size))
                throw std::invalid_argument("Invalid particle graph coordinates");
            emitter.graph.frames.push_back(std::move(frame));
        }

        for (const auto& commentObject : graph.requireArray("comments"))
        {
            ParticleGraphComment comment;
            comment.id   = commentObject.requireString("id");
            comment.text = commentObject.requireString("text");
            if (!readVec2(commentObject.find("position"), comment.position))
                throw std::invalid_argument("Invalid particle graph coordinates");
            emitter.graph.comments.push_back(std::move(comment));
        }

        return emitter;
    }

    GtsJsonValue emitterJson(const ParticleEffectEmitter& emitter)
    {
        GtsJsonValue::Array modules;
        for (const auto& module : emitter.modules)
            modules.push_back(moduleJson(module));
        return GtsJsonValue::Object{{"id", emitter.stableId},
                                    {"name", emitter.name},
                                    {"localSpace", emitter.localSpace},
                                    {"flipbook",
                                     GtsJsonValue::Object{{"columns", emitter.flipbook.columns},
                                                          {"rows", emitter.flipbook.rows},
                                                          {"frameCount", emitter.flipbook.frameCount},
                                                          {"frameRate", emitter.flipbook.frameRate},
                                                          {"lifetimeDriven", emitter.flipbook.lifetimeDriven},
                                                          {"randomStart", emitter.flipbook.randomStart}}},
                                    {"modules", std::move(modules)},
                                    {"graph", graphJson(emitter.graph)}};
    }

    void validateEmitterSettings(const ParticleEffectAsset& asset)
    {
        if (asset.emitters.empty())
            throw std::invalid_argument("Particle effect requires an emitter");
        std::vector<std::string_view> ids;
        for (const auto& emitter : asset.emitters)
        {
            if (emitter.stableId.find_first_not_of(" \t\r\n") == std::string::npos ||
                std::ranges::find(ids, emitter.stableId) != ids.end())
                throw std::invalid_argument("Missing or duplicate emitter ID " + emitter.stableId);
            ids.push_back(emitter.stableId);
            if (emitter.modules.empty())
                throw std::invalid_argument("Missing modules for emitter " + emitter.stableId);
            for (const auto& module : emitter.modules)
                for (const auto& parameter : module.parameters)
                    if ((parameter.id == "textureId" || parameter.id == "modelId") && !parameter.stringValue.empty() &&
                        !gts::Uuid::valid(parameter.stringValue))
                        throw std::invalid_argument("Expected a UUID for " + parameter.id);
            const auto&        atlas = emitter.flipbook;
            constexpr uint32_t limit = std::numeric_limits<int32_t>::max();
            const uint64_t     cells = uint64_t{atlas.columns} * atlas.rows;
            if (!atlas.columns || !atlas.rows || !atlas.frameCount || atlas.frameRate < 0 || atlas.columns > limit ||
                atlas.rows > limit || atlas.frameCount > limit || cells > std::numeric_limits<uint32_t>::max() ||
                atlas.frameCount > cells)
                throw std::invalid_argument("Invalid flipbook dimensions or frame rate for " + emitter.stableId);
        }
    }
} // namespace

namespace gts::particles
{
    const ParticleEffectEmitter* selectParticleEffectEmitter(const ParticleEffectAsset& asset,
                                                             const std::string&         emitterId)
    {
        if (!emitterId.empty())
        {
            for (const ParticleEffectEmitter& emitter : asset.emitters)
            {
                if (emitter.stableId == emitterId)
                    return &emitter;
            }
        }

        return asset.emitters.empty() ? nullptr : &asset.emitters.front();
    }

    bool loadParticleEffectAsset(const std::string& path, ParticleEffectAsset& asset, std::string* error)
    {
        try
        {
            const auto root = GtsJsonParser::loadFile(path);
            if (root.findUInt32("schemaVersion") != CurrentParticleEffectSchemaVersion)
                throw std::invalid_argument("Expected particle effect schema " +
                                            std::to_string(CurrentParticleEffectSchemaVersion));
            root.requireOnlyKeys({"schemaVersion", "id", "metadata", "preview", "emitters"});
            ParticleEffectAsset loaded;
            loaded.id = root.requireNonBlankString("id");
            if (!Uuid::valid(loaded.id))
                throw std::invalid_argument("Invalid effect UUID: " + loaded.id);
            const auto& metadata        = root.requireObject("metadata");
            loaded.metadata.name        = metadata.requireNonBlankString("name");
            loaded.metadata.description = metadata.requireString("description");
            loaded.metadata.author      = metadata.requireString("author");
            const auto& preview         = root.requireObject("preview");
            if (!readVec4(preview.find("backgroundColor"), loaded.preview.backgroundColor))
                throw std::invalid_argument("Invalid particle preview color");
            loaded.preview.cameraPosition = preview.requireVec3("cameraPosition");
            loaded.preview.cameraTarget   = preview.requireVec3("cameraTarget");
            loaded.preview.orbitDistance  = preview.requireFloat("orbitDistance");
            for (const auto& source : root.requireArray("emitters", 1))
                loaded.emitters.push_back(readEmitter(source));
            validateEmitterSettings(loaded);
            compileParticleEffectAsset(loaded);
            for (const auto& emitter : loaded.emitters)
                if (!emitter.compiledProgram.valid)
                {
                    const auto& diagnostics = emitter.compiledProgram.diagnostics;
                    const auto  issue       = std::ranges::find(diagnostics,
                                                                ParticleModuleGraphDiagnosticSeverity::Error,
                                                                &ParticleModuleGraphDiagnostic::severity);
                    throw std::invalid_argument("Invalid particle graph " + emitter.stableId + " - " + issue->message);
                }
            if (error)
                error->clear();
            asset = std::move(loaded);
            return true;
        }
        catch (const GtsJsonFileError& failure)
        {
            if (error)
                *error = failure.what();
        }
        catch (const std::invalid_argument& failure)
        {
            if (error)
                *error = failure.what();
        }
        return false;
    }

    bool saveParticleEffectAsset(const std::string& path, const ParticleEffectAsset& asset)
    {
        try
        {
            if (!Uuid::valid(asset.id) || asset.metadata.name.find_first_not_of(" \t\r\n") == std::string::npos)
                return false;
            validateEmitterSettings(asset);
            for (const auto& emitter : asset.emitters)
                if (!validateParticleEffectGraph(emitter))
                    return false;
        }
        catch (const std::invalid_argument&)
        {
            return false;
        }
        GtsJsonValue::Array emitters;
        for (const auto& emitter : asset.emitters)
            emitters.push_back(emitterJson(emitter));
        const GtsJsonValue root = GtsJsonValue::Object{
            {"schemaVersion", CurrentParticleEffectSchemaVersion},
            {"id", asset.id},
            {"metadata",
             GtsJsonValue::Object{{"name", asset.metadata.name},
                                  {"description", asset.metadata.description},
                                  {"author", asset.metadata.author}}},
            {"preview",
             GtsJsonValue::Object{
                 {"backgroundColor",
                  GtsJsonValue::Array{asset.preview.backgroundColor.x,
                                      asset.preview.backgroundColor.y,
                                      asset.preview.backgroundColor.z,
                                      asset.preview.backgroundColor.w}},
                 {"cameraPosition",
                  GtsJsonValue::Array{
                      asset.preview.cameraPosition.x, asset.preview.cameraPosition.y, asset.preview.cameraPosition.z}},
                 {"cameraTarget",
                  GtsJsonValue::Array{
                      asset.preview.cameraTarget.x, asset.preview.cameraTarget.y, asset.preview.cameraTarget.z}},
                 {"orbitDistance", asset.preview.orbitDistance}}},
            {"emitters", std::move(emitters)}};
        const std::filesystem::path parent = std::filesystem::path(path).parent_path();
        if (!parent.empty())
        {
            std::error_code error;
            std::filesystem::create_directories(parent, error);
            if (error)
                return false;
        }
        try
        {
            GtsJsonParser::replaceFile(path, root);
        }
        catch (const std::runtime_error&)
        {
            return false;
        }
        catch (const std::invalid_argument&)
        {
            return false;
        }
        return true;
    }

    bool loadParticleEffect(const std::string& path, ParticleEmitterComponent& emitter)
    {
        ParticleEffectAsset asset;
        return loadParticleEffectAsset(path, asset) && bindParticleEffectEmitter(asset, path, emitter);
    }

    bool bindParticleEffectEmitter(const ParticleEffectAsset& asset,
                                   const std::string&         path,
                                   ParticleEmitterComponent&  emitter)
    {
        const ParticleEffectEmitter* selected = selectParticleEffectEmitter(asset, emitter.effectEmitterId);
        if (selected == nullptr)
            return false;

        ParticleEmitterComponent loaded = selected->compiledProgram.runtimeDescriptor;
        loaded.effectPath               = path;
        loaded.effectEmitterId  = emitter.effectEmitterId.empty() ? selected->stableId : emitter.effectEmitterId;
        loaded.randomSeed       = emitter.randomSeed;
        loaded.emissionStrength = emitter.emissionStrength;
        loaded.reloadFromEffect = true;
        emitter                 = std::move(loaded);
        return true;
    }

    bool saveParticleEffect(const std::string& path, const ParticleEmitterComponent& emitter)
    {
        ParticleEffectAsset asset;
        std::error_code     error;
        if (std::filesystem::exists(path, error))
        {
            if (!loadParticleEffectAsset(path, asset))
                return false;
            asset.emitters.clear();
        }
        else if (error)
            return false;
        else
            asset.id = Uuid::generate();
        asset.metadata.name = std::filesystem::path(path).stem().string();

        ParticleEffectEmitter effectEmitter;
        effectEmitter.stableId   = emitter.effectEmitterId.empty() ? "emitter" : emitter.effectEmitterId;
        effectEmitter.name       = "Emitter";
        effectEmitter.localSpace = emitter.localSpace;
        effectEmitter.flipbook   = emitter.flipbook;
        effectEmitter.modules    = buildModulesFromEmitterDescriptor(emitter);
        syncParticleGraphWithModules(effectEmitter);
        asset.emitters.push_back(std::move(effectEmitter));

        return saveParticleEffectAsset(path, asset);
    }
} // namespace gts::particles
