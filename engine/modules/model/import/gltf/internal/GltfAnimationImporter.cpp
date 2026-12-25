#include "GltfAnimationImporter.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "GltfHierarchyImporter.h"
#include "GltfSourceReader.h"
#include "GtsAnimationClipValidation.h"
#include "GtsAnimationHierarchy.h"

namespace gts::gltf
{
    namespace
    {
        struct AnimationSampler
        {
            uint32_t                  output;
            GtsAnimationInterpolation interpolation;
            std::vector<float>        times;
            std::string               location;
        };

        struct AnimationChannel
        {
            uint32_t           node;
            uint32_t           sampler;
            GtsAnimationTarget target;
            std::string        location;
        };
    } // namespace

    std::vector<GtsAnimationClipAsset> importAnimations(const SourceDocument&            data,
                                                        const GltfHierarchyImportResult& extracted)
    {
        const auto& sources = readArray(data.root.find("animations"), "animations");
        if (sources.empty())
            return {};
        // membership comes only from skin extraction, never names or compatibility
        // Hierarchy extraction now also covers unskinned nodes in the selected scene.
        const auto                              nodeCount = readArray(data.root.find("nodes"), "nodes").size();
        std::vector<std::map<size_t, uint32_t>> memberships(nodeCount);
        for (size_t definition = 0; definition < extracted.hierarchies.size(); ++definition)
            for (uint32_t node = 0; node < extracted.sourceNodes[definition].size(); ++node)
                memberships[extracted.sourceNodes[definition][node]].emplace(definition, node);

        std::vector<GtsAnimationClipAsset> clips;
        for (size_t i = 0; i < sources.size(); ++i)
        {
            const auto  location = "animations[" + std::to_string(i) + "]";
            const auto& source   = sources[i];
            requireObject(source, location);
            GtsAnimationClipAsset clip;
            clip.name            = readStringField(source, "name", location, "animation_" + std::to_string(i));
            const auto& channels = readArray(source.find("channels"), location + ".channels");
            if (channels.empty())
                throwDecodeError("GLTF_ANIMATION_EMPTY", "Animation contains no tracks", location);
            std::vector<AnimationChannel>                     decodedChannels;
            std::set<size_t>                                  candidates;
            std::set<std::pair<uint32_t, GtsAnimationTarget>> targets;
            for (size_t c = 0; c < channels.size(); ++c)
            {
                const auto  channelLocation = location + ".channels[" + std::to_string(c) + "]";
                const auto& channel         = channels[c];
                requireObject(channel, channelLocation);
                const auto* target = channel.find("target");
                if (!target)
                    throwDecodeError("GLTF_ANIMATION_TARGET", "Channel requires a target", channelLocation);
                requireObject(*target, channelLocation + ".target");
                const auto         path = readStringField(*target, "path", channelLocation);
                GtsAnimationTarget property;
                if (path == "translation")
                    property = GtsAnimationTarget::Translation;
                else if (path == "rotation")
                    property = GtsAnimationTarget::Rotation;
                else if (path == "scale")
                    property = GtsAnimationTarget::Scale;
                else if (path == "weights")
                    property = GtsAnimationTarget::MorphWeights;
                else
                    throwDecodeError(
                        "GLTF_ANIMATION_TARGET_UNSUPPORTED", "Unsupported animation path: " + path, channelLocation);
                if (!target->find("node"))
                    throwDecodeError(
                        "GLTF_ANIMATION_TARGET_UNSUPPORTED",
                        "Channel has no source-node target; external/extension animation targeting is unsupported",
                        channelLocation);
                const auto node = readUnsignedField(*target, "node", channelLocation);
                if (node >= nodeCount)
                    throwDecodeError("GLTF_ANIMATION_NODE",
                                     "Invalid animation target node " + std::to_string(node),
                                     channelLocation);
                if (memberships[node].empty())
                    throwDecodeError("GLTF_ANIMATION_INACTIVE_NODE",
                                     "Target node " + std::to_string(node) +
                                         " belongs to no extracted hierarchy; target is outside the selected scene",
                                     channelLocation);
                if (!targets.emplace(node, property).second)
                    throwDecodeError("GLTF_ANIMATION_DUPLICATE",
                                     "Duplicate node " + std::to_string(node) + " / " + path + " channel",
                                     channelLocation);
                if (c == 0)
                    for (const auto& [definition, evaluationNode] : memberships[node])
                        candidates.insert(definition);
                else
                    std::erase_if(candidates,
                                  [&](size_t definition)
                                  {
                                      return !memberships[node].contains(definition);
                                  });
                decodedChannels.push_back(
                    {node, readUnsignedField(channel, "sampler", channelLocation), property, channelLocation});
            }
            if (candidates.empty())
                throwDecodeError(
                    "GLTF_ANIMATION_MULTIPLE_RIGS",
                    "Animation '" + clip.name +
                        "' channels span distinct source hierarchy definitions; no common rig owns every target "
                        "(automatic splitting is unsupported)",
                    location);
            if (candidates.size() != 1)
                throwDecodeError(
                    "GLTF_ANIMATION_AMBIGUOUS",
                    "Animation '" + clip.name +
                        "' targets shared nodes in multiple source rig definitions without enough channel context to "
                        "select one",
                    location);
            const auto  definition = *candidates.begin();
            const auto& hierarchy  = *extracted.hierarchies[definition];
            const auto  contract   = makeGtsHierarchyCompatibility(hierarchy);
            if (!contract.succeeded())
                throwDecodeError(
                    "GLTF_ANIMATION_HIERARCHY", "Extracted animation target hierarchy is invalid", location);
            clip.targetHierarchyCompatibility = *contract.compatibility();

            std::vector<AnimationSampler> samplers;
            const auto&                   sourceSamplers = readArray(source.find("samplers"), location + ".samplers");
            for (size_t s = 0; s < sourceSamplers.size(); ++s)
            {
                const auto& source          = sourceSamplers[s];
                const auto  samplerLocation = location + ".samplers[" + std::to_string(s) + "]";

                requireObject(source, samplerLocation);
                AnimationSampler result;
                result.location       = samplerLocation;
                const auto inputIndex = readUnsignedField(source, "input", samplerLocation);
                result.output         = readUnsignedField(source, "output", samplerLocation);
                if (inputIndex >= data.accessors.size() || result.output >= data.accessors.size())
                    throwDecodeError("GLTF_ANIMATION_ACCESSOR",
                                     "Sampler references an invalid input/output accessor",
                                     samplerLocation);
                const auto& input         = data.requireAccessor(inputIndex);
                const auto  inputLocation = samplerLocation + ".input.accessors[" + std::to_string(inputIndex) + "]";
                if (input.type != "SCALAR" || input.componentType != 5126 || input.normalized ||
                    data.views[input.view].stride)
                    throwDecodeError("GLTF_ANIMATION_INPUT_TYPE",
                                     "Animation times require tightly packed SCALAR FLOAT data",
                                     inputLocation);
                const auto interpolation = readStringField(source, "interpolation", samplerLocation, "LINEAR");
                if (interpolation == "STEP")
                    result.interpolation = GtsAnimationInterpolation::Step;
                else if (interpolation == "LINEAR")
                    result.interpolation = GtsAnimationInterpolation::Linear;
                else if (interpolation == "CUBICSPLINE")
                {
                    result.interpolation = GtsAnimationInterpolation::CubicSpline;
                    if (input.count < 2)
                        throwDecodeError(
                            "GLTF_ANIMATION_CUBIC_KEYS", "glTF CUBICSPLINE requires at least two keys", inputLocation);
                }
                else
                    throwDecodeError("GLTF_ANIMATION_INTERPOLATION",
                                     "Unsupported animation interpolation: " + interpolation,
                                     samplerLocation);

                result.times.reserve(input.count);
                for (size_t k = 0; k < input.count; ++k)
                {
                    const float time = data.readFloatComponent(input, k, 0);
                    if (!std::isfinite(time) || time < 0 || (k && time <= result.times.back()))
                        throwDecodeError("GLTF_ANIMATION_TIME",
                                         "Key times must be finite, nonnegative and strictly increasing",
                                         inputLocation + "[" + std::to_string(k) + "]");
                    result.times.push_back(time);
                }
                const auto& inputJson = readArray(data.root.find("accessors"), "accessors")[inputIndex];
                const auto* minimum   = inputJson.find("min");
                const auto* maximum   = inputJson.find("max");
                if (!minimum || !maximum)
                    throwDecodeError(
                        "GLTF_ANIMATION_TIME_BOUNDS", "Animation input accessor requires min and max", inputLocation);
                if (readFloatVector(*minimum, 1, inputLocation + ".min")[0] != result.times.front() ||
                    readFloatVector(*maximum, 1, inputLocation + ".max")[0] != result.times.back())
                    throwDecodeError("GLTF_ANIMATION_TIME_BOUNDS",
                                     "Input min/max must match the decoded first/last key time",
                                     inputLocation);
                samplers.push_back(std::move(result));
            }
            for (const auto& channel : decodedChannels)
            {
                if (channel.sampler >= samplers.size())
                    throwDecodeError("GLTF_ANIMATION_SAMPLER",
                                     "Invalid animation sampler " + std::to_string(channel.sampler),
                                     channel.location);
                const auto&       sampler = samplers[channel.sampler];
                GtsAnimationTrack track;
                track.nodeIndex = memberships[channel.node].at(definition);
                const auto& node  = hierarchy.nodes[track.nodeIndex];
                const bool  morph = channel.target == GtsAnimationTarget::MorphWeights;
                if (!morph && !std::holds_alternative<GtsNodeTrs>(node.defaultLocalTransform))
                    throwDecodeError("GLTF_ANIMATION_MATRIX_NODE",
                                     "Source node " + std::to_string(channel.node) +
                                         " has an exact matrix default; TRS animation cannot decompose it",
                                     channel.location);
                track.target        = channel.target;
                track.interpolation = sampler.interpolation;
                track.timesSeconds  = sampler.times;
                {
                    const auto& channelLocation = channel.location;

                    const auto& output   = data.requireAccessor(sampler.output);
                    const auto  location = channelLocation + " -> " + sampler.location + ".output.accessors[" +
                                           std::to_string(sampler.output) + "]";
                    const bool  rotation = track.target == GtsAnimationTarget::Rotation;
                    const bool  cubic    = sampler.interpolation == GtsAnimationInterpolation::CubicSpline;
                    const bool  normalizedRotation = rotation && output.normalized &&
                                                     (output.componentType == 5120 || output.componentType == 5121 ||
                                                      output.componentType == 5122 || output.componentType == 5123);
                    const auto expectedType = morph ? "SCALAR" : rotation ? "VEC4" : "VEC3";
                    if (output.type != expectedType ||
                        !((output.componentType == 5126 && !output.normalized) || normalizedRotation) ||
                        data.views[output.view].stride)
                        throwDecodeError("GLTF_ANIMATION_OUTPUT_TYPE",
                                         "Animation output requires tightly packed SCALAR FLOAT weights, VEC3 FLOAT "
                                         "transforms or VEC4 FLOAT/normalized 8/16-bit rotations",
                                         location);
                    const size_t blocks = cubic ? 3 : 1;
                    // Packed weight counts are checked with the target width by clip validation.
                    if (!morph && (output.count % blocks || output.count / blocks != sampler.times.size()))
                        throwDecodeError("GLTF_ANIMATION_OUTPUT_COUNT",
                                         "Output count must match the key count and interpolation",
                                         location);
                    const auto components = [&](size_t element)
                    {
                        glm::vec4 value(0);
                        for (size_t c = 0; c < output.components; ++c)
                        {
                            value[c] = data.readFloatComponent(output, element, c);
                            if (!std::isfinite(value[c]))
                                throwDecodeError("GLTF_ANIMATION_VALUE",
                                                 "Animation values and derivatives must be finite",
                                                 location + "[" + std::to_string(element) + "]");
                        }
                        return value;
                    };
                    const auto quaternion = [](const glm::vec4& xyzw)
                    {
                        return glm::quat(xyzw.w, xyzw.x, xyzw.y, xyzw.z);
                    };
                    if (morph)
                    {
                        std::vector<float> weights(output.count);
                        for (size_t k = 0; k < output.count; ++k)
                            weights[k] = components(k).x;
                        track.values = std::move(weights);
                    }
                    else if (cubic && rotation)
                    {
                        std::vector<GtsAnimationCubicRotationKey> keys;
                        for (size_t k = 0; k < sampler.times.size(); ++k)
                            keys.push_back(
                                {components(k * 3), quaternion(components(k * 3 + 1)), components(k * 3 + 2)});
                        track.values = std::move(keys);
                    }
                    else if (cubic)
                    {
                        std::vector<GtsAnimationCubicVec3Key> keys;
                        for (size_t k = 0; k < sampler.times.size(); ++k)
                            keys.push_back({glm::vec3(components(k * 3)),
                                            glm::vec3(components(k * 3 + 1)),
                                            glm::vec3(components(k * 3 + 2))});
                        track.values = std::move(keys);
                    }
                    else if (rotation)
                    {
                        std::vector<glm::quat> keys;
                        for (size_t k = 0; k < sampler.times.size(); ++k)
                            keys.push_back(quaternion(components(k)));
                        track.values = std::move(keys);
                    }
                    else
                    {
                        std::vector<glm::vec3> keys;
                        for (size_t k = 0; k < sampler.times.size(); ++k)
                            keys.push_back(glm::vec3(components(k)));
                        track.values = std::move(keys);
                    }
                }
                clip.durationSeconds = std::max(clip.durationSeconds, track.timesSeconds.back());
                clip.tracks.push_back(std::move(track));
            }
            const auto validation = validateGtsAnimationClip(clip);
            if (!validation.isValid())
            {
                const auto& error         = validation.diagnostics.front();
                auto        errorLocation = location + "." + error.location;
                for (size_t c = 0; c < decodedChannels.size(); ++c)
                {
                    const auto prefix = "tracks[" + std::to_string(c) + "]";
                    if (error.location.starts_with(prefix))
                        errorLocation = decodedChannels[c].location + error.location.substr(prefix.size());
                }
                throwDecodeError("GLTF_ANIMATION_INVALID", error.code + ": " + error.message, errorLocation);
            }
            clips.push_back(std::move(clip));
        }
        return clips;
    }
} // namespace gts::gltf
