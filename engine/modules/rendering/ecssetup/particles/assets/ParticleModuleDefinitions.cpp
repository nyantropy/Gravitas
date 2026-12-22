#include "ParticleModuleAuthoring.h"
#include "ParticleGraphDiagnostics.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <sstream>
#include <utility>

namespace gts::particles
{
    namespace
    {
        ParticleModuleParameterDefinition
        floatParam(const std::string& id, const std::string& label, float minValue, float maxValue, float defaultValue)
        {
            ParticleModuleParameterDefinition param;
            param.id           = id;
            param.label        = label;
            param.type         = ParticleModuleParameterType::Float;
            param.minValue     = minValue;
            param.maxValue     = maxValue;
            param.defaultFloat = defaultValue;
            return param;
        }

        ParticleModuleParameterDefinition shapeDimension(ParticleEmitterShape shape,
                                                         const std::string&   id,
                                                         const std::string&   label,
                                                         float                defaultValue,
                                                         float                minimum = 0.01f)
        {
            auto param            = floatParam(id, label, minimum, 5.0f, defaultValue);
            param.applicableShape = shape;
            return param;
        }

        ParticleModuleParameterDefinition uintParam(const std::string& id,
                                                    const std::string& label,
                                                    uint32_t           minValue,
                                                    uint32_t           maxValue,
                                                    uint32_t           defaultValue)
        {
            ParticleModuleParameterDefinition param;
            param.id          = id;
            param.label       = label;
            param.type        = ParticleModuleParameterType::UInt;
            param.minValue    = static_cast<float>(minValue);
            param.maxValue    = static_cast<float>(maxValue);
            param.defaultUInt = defaultValue;
            param.wholeNumber = true;
            return param;
        }

        ParticleModuleParameterDefinition boolParam(const std::string& id, const std::string& label, bool defaultValue)
        {
            ParticleModuleParameterDefinition param;
            param.id          = id;
            param.label       = label;
            param.type        = ParticleModuleParameterType::Bool;
            param.defaultBool = defaultValue;
            return param;
        }

        ParticleModuleParameterDefinition enumParam(const std::string&                           id,
                                                    const std::string&                           label,
                                                    uint32_t                                     defaultValue,
                                                    const std::vector<ParticleModuleEnumOption>& options)
        {
            ParticleModuleParameterDefinition param;
            param.id          = id;
            param.label       = label;
            param.type        = ParticleModuleParameterType::Enum;
            param.defaultUInt = defaultValue;
            param.enumOptions = options;
            param.wholeNumber = true;
            return param;
        }

        ParticleModuleParameterDefinition stringParam(const std::string&        id,
                                                      const std::string&        label,
                                                      const std::string&        defaultValue,
                                                      ParticleModuleAssetPicker assetPicker)
        {
            ParticleModuleParameterDefinition param;
            param.id            = id;
            param.label         = label;
            param.type          = ParticleModuleParameterType::String;
            param.defaultString = defaultValue;
            param.assetPicker   = assetPicker;
            return param;
        }

        ParticleModuleParameterDefinition floatCurveParam(const std::string&        id,
                                                          const std::string&        label,
                                                          float                     minValue,
                                                          float                     maxValue,
                                                          const ParticleFloatCurve& defaultValue)
        {
            ParticleModuleParameterDefinition param;
            param.id                = id;
            param.label             = label;
            param.type              = ParticleModuleParameterType::FloatCurve;
            param.minValue          = minValue;
            param.maxValue          = maxValue;
            param.defaultFloatCurve = defaultValue;
            return param;
        }

        ParticleModulePort port(const std::string& id, const std::string& label, ParticleModulePortType type)
        {
            ParticleModulePort result;
            result.id    = id;
            result.label = label;
            result.type  = type;
            return result;
        }

        ParticleModuleDependency
        dependency(const std::string& typeId, const std::string& outputId, bool required = true)
        {
            ParticleModuleDependency result;
            result.typeId   = typeId;
            result.outputId = outputId;
            result.required = required;
            return result;
        }

    } // namespace
    const char* executionStageLabel(ParticleModuleExecutionStage stage)
    {
        switch (stage)
        {
        case ParticleModuleExecutionStage::Spawn:
            return "Spawn";
        case ParticleModuleExecutionStage::Initialize:
            return "Initialize";
        case ParticleModuleExecutionStage::Update:
            return "Update";
        case ParticleModuleExecutionStage::Render:
            return "Render";
        }
        return "Update";
    }

    const char* executionStageShortLabel(ParticleModuleExecutionStage stage)
    {
        switch (stage)
        {
        case ParticleModuleExecutionStage::Spawn:
            return "SP";
        case ParticleModuleExecutionStage::Initialize:
            return "IN";
        case ParticleModuleExecutionStage::Update:
            return "UP";
        case ParticleModuleExecutionStage::Render:
            return "RD";
        }
        return "UP";
    }

    const char* executionCategoryLabel(ParticleModuleExecutionCategory category)
    {
        switch (category)
        {
        case ParticleModuleExecutionCategory::Emitter:
            return "Emitter";
        case ParticleModuleExecutionCategory::ParticleInitializer:
            return "Particle Init";
        case ParticleModuleExecutionCategory::ParticleUpdater:
            return "Particle Update";
        case ParticleModuleExecutionCategory::Renderer:
            return "Renderer";
        }
        return "Particle Update";
    }

    uint32_t executionStageOrder(ParticleModuleExecutionStage stage)
    {
        return static_cast<uint32_t>(stage);
    }

    const std::vector<ParticleModuleDefinition>& particleModuleDefinitions()
    {
        static const std::vector<ParticleModuleEnumOption> shapeOptions = {
            {static_cast<uint32_t>(ParticleEmitterShape::Sphere), "Sphere"},
            {static_cast<uint32_t>(ParticleEmitterShape::Box), "Box"},
            {static_cast<uint32_t>(ParticleEmitterShape::Disc), "Disc"},
            {static_cast<uint32_t>(ParticleEmitterShape::Cylinder), "Cylinder"},
            {static_cast<uint32_t>(ParticleEmitterShape::Ring), "Ring"},
        };

        static const std::vector<ParticleModuleEnumOption> primitiveOptions = {
            {static_cast<uint32_t>(ParticlePrimitive::Billboard), "BILLBOARD"},
            {static_cast<uint32_t>(ParticlePrimitive::Mesh), "MESH"},
        };

        static const std::vector<ParticleModuleEnumOption> blendOptions = {
            {static_cast<uint32_t>(ParticleBlendMode::Alpha), "ALPHA"},
            {static_cast<uint32_t>(ParticleBlendMode::Additive), "ADD"},
        };

        static const std::vector<ParticleModuleEnumOption> spriteShapeOptions = {
            {static_cast<uint32_t>(ParticleSpriteShape::SoftCircle), "SOFT"},
            {static_cast<uint32_t>(ParticleSpriteShape::Square), "SQUARE"},
            {static_cast<uint32_t>(ParticleSpriteShape::Diamond), "DIAMOND"},
            {static_cast<uint32_t>(ParticleSpriteShape::Petal), "PETAL"},
            {static_cast<uint32_t>(ParticleSpriteShape::Streak), "STREAK"},
        };

        static const std::vector<ParticleModuleEnumOption> collisionModeOptions = {
            {static_cast<uint32_t>(ParticleCollisionMode::None), "NONE"},
            {static_cast<uint32_t>(ParticleCollisionMode::GroundPlane), "GROUND"},
        };

        static const std::vector<ParticleModuleDefinition> definitions = {
            {"spawn.basic",
             "Spawn",
             "Spawn",
             "Emitter enablement and continuous particle emission.",
             CurrentParticleModuleSchemaVersion,
             {boolParam("emitterEnabled", "ENABLED", true),
              floatParam("emissionRate", "RATE", 0.0f, 180.0f, 32.0f),
              uintParam("maxParticles", "MAX", 1u, 512u, 128u),
              floatParam("intensity", "INTENSITY", 0.0f, 2.5f, 1.0f),
              floatParam("effectScale", "EFFECT SCALE", 0.0f, 4.0f, 1.0f),
              floatParam("importance", "IMPORTANCE", 0.0f, 8.0f, 1.0f),
              uintParam("budgetWeight", "BUDGET WEIGHT", 1u, 32u, 1u),
              uintParam("maxSpawnPerFrame", "SPAWN CAP", 0u, 2048u, 0u)},
             ParticleModuleExecutionStage::Spawn,
             ParticleModuleExecutionCategory::Emitter,
             {},
             {port("spawnRequests", "Spawn Requests", ParticleModulePortType::Flow)},
             {}},
            {"lifetime.basic",
             "Lifetime",
             "Lifetime",
             "Particle lifetime and emitter timing.",
             CurrentParticleModuleSchemaVersion,
             {boolParam("looping", "LOOP", true),
              floatParam("lifetimeMin", "LIFE MIN", 0.01f, 6.0f, 1.0f),
              floatParam("lifetimeMax", "LIFE MAX", 0.01f, 8.0f, 2.0f),
              floatParam("duration", "DURATION", 0.0f, 12.0f, 0.0f),
              floatParam("startDelay", "DELAY", 0.0f, 5.0f, 0.0f)},
             ParticleModuleExecutionStage::Initialize,
             ParticleModuleExecutionCategory::ParticleInitializer,
             {port("spawnRequests", "Spawn Requests", ParticleModulePortType::Flow)},
             {port("particleLifetime", "Lifetime", ParticleModulePortType::Float)},
             {dependency("spawn.basic", "spawnRequests")}},
            {"shape.basic",
             "Shape",
             "Shape",
             "Emitter spawn shape and dimensions.",
             CurrentParticleModuleSchemaVersion,
             {enumParam("shape", "SHAPE", static_cast<uint32_t>(ParticleEmitterShape::Sphere), shapeOptions),
              shapeDimension(ParticleEmitterShape::Sphere, "sphereRadius", "RADIUS", 0.5f),
              shapeDimension(ParticleEmitterShape::Box, "boxX", "Half extent X", 0.5f),
              shapeDimension(ParticleEmitterShape::Box, "boxY", "Half extent Y", 0.5f),
              shapeDimension(ParticleEmitterShape::Box, "boxZ", "Half extent Z", 0.5f),
              shapeDimension(ParticleEmitterShape::Disc, "discRadius", "RADIUS", 0.5f),
              shapeDimension(ParticleEmitterShape::Ring, "ringInnerRadius", "INNER RADIUS", 0.25f, 0.0f),
              shapeDimension(ParticleEmitterShape::Ring, "ringOuterRadius", "OUTER RADIUS", 0.65f),
              shapeDimension(ParticleEmitterShape::Cylinder, "cylinderRadius", "RADIUS", 0.5f),
              shapeDimension(ParticleEmitterShape::Cylinder, "cylinderHeight", "HEIGHT", 1.0f)},
             ParticleModuleExecutionStage::Initialize,
             ParticleModuleExecutionCategory::ParticleInitializer,
             {port("spawnRequests", "Spawn Requests", ParticleModulePortType::Flow)},
             {port("spawnPosition", "Spawn Position", ParticleModulePortType::Vec3)},
             {dependency("spawn.basic", "spawnRequests")}},
            {"velocity.basic",
             "Velocity",
             "Velocity",
             "Initial particle velocity and drag.",
             CurrentParticleModuleSchemaVersion,
             {floatParam("initialVelocityX", "VEL X", -5.0f, 5.0f, 0.0f),
              floatParam("initialVelocityY", "VEL Y", -5.0f, 5.0f, 0.25f),
              floatParam("initialVelocityZ", "VEL Z", -5.0f, 5.0f, 0.0f),
              floatParam("velocitySpread", "SPREAD", 0.0f, 2.0f, 0.2f),
              floatParam("radialVelocityMin", "RAD MIN", -5.0f, 5.0f, 0.0f),
              floatParam("radialVelocityMax", "RAD MAX", -5.0f, 5.0f, 0.0f),
              floatParam("tangentVelocity", "TANGENT", -5.0f, 5.0f, 0.0f),
              floatParam("drag", "DRAG", 0.0f, 3.0f, 0.15f)},
             ParticleModuleExecutionStage::Initialize,
             ParticleModuleExecutionCategory::ParticleInitializer,
             {port("spawnPosition", "Spawn Position", ParticleModulePortType::Vec3)},
             {port("initialVelocity", "Initial Velocity", ParticleModulePortType::Vec3)},
             {dependency("shape.basic", "spawnPosition")}},
            {"forces.basic",
             "Forces",
             "Forces",
             "Per-frame acceleration, wind, vortex, radial, and noise forces.",
             CurrentParticleModuleSchemaVersion,
             {floatParam("accelerationX", "ACCEL X", -5.0f, 5.0f, 0.0f),
              floatParam("accelerationY", "ACCEL Y", -5.0f, 5.0f, 0.0f),
              floatParam("accelerationZ", "ACCEL Z", -5.0f, 5.0f, 0.0f),
              floatParam("windX", "WIND X", -5.0f, 5.0f, 0.0f),
              floatParam("windY", "WIND Y", -5.0f, 5.0f, 0.0f),
              floatParam("windZ", "WIND Z", -5.0f, 5.0f, 0.0f),
              floatParam("vortex", "VORTEX", -2.0f, 2.0f, 0.0f),
              floatParam("radial", "RADIAL", -5.0f, 5.0f, 0.0f),
              floatParam("noiseStrength", "NOISE", 0.0f, 1.0f, 0.0f),
              floatParam("noiseScale", "NOISE SC", 0.01f, 8.0f, 1.0f),
              enumParam("collisionMode",
                        "COLLISION",
                        static_cast<uint32_t>(ParticleCollisionMode::None),
                        collisionModeOptions),
              floatParam("collisionGroundY", "GROUND Y", -50.0f, 50.0f, 0.0f),
              floatParam("collisionBounce", "BOUNCE", 0.0f, 2.0f, 0.35f),
              floatParam("collisionDamping", "DAMPING", 0.0f, 1.0f, 0.70f),
              boolParam("killOnCollision", "KILL HIT", false),
              uintParam("spawnOnDeathCount", "DEATH SPAWN", 0u, 128u, 0u),
              uintParam("spawnOnCollisionCount", "HIT SPAWN", 0u, 128u, 0u),
              uintParam("maxEventSpawnsPerFrame", "EVENT CAP", 0u, 512u, 32u)},
             ParticleModuleExecutionStage::Update,
             ParticleModuleExecutionCategory::ParticleUpdater,
             {port("initialVelocity", "Initial Velocity", ParticleModulePortType::Vec3)},
             {port("particleVelocity", "Particle Velocity", ParticleModulePortType::Vec3)},
             {dependency("velocity.basic", "initialVelocity")}},
            {"color.basic",
             "Color",
             "Color",
             "Tint, value variation, and alpha peak.",
             CurrentParticleModuleSchemaVersion,
             {floatParam("baseTintR", "TINT R", 0.0f, 1.0f, 1.0f),
              floatParam("baseTintG", "TINT G", 0.0f, 1.0f, 1.0f),
              floatParam("baseTintB", "TINT B", 0.0f, 1.0f, 1.0f),
              floatParam("baseTintA", "TINT A", 0.0f, 1.0f, 1.0f),
              ParticleModuleParameterDefinition{
                  .id                   = "colorOverLifetime",
                  .label                = "GRADIENT",
                  .type                 = ParticleModuleParameterType::ColorGradient,
                  .minValue             = 0.0f,
                  .maxValue             = 1.0f,
                  .defaultColorGradient = {{0.0f, {1.0f, 1.0f, 1.0f, 1.0f}}, {1.0f, {1.0f, 1.0f, 1.0f, 1.0f}}}},
              floatCurveParam("alphaOverLifetime",
                              "ALPHA CURVE",
                              0.0f,
                              1.0f,
                              {{0.0f, 0.0f}, {0.2f, 1.0f}, {0.8f, 1.0f}, {1.0f, 0.0f}}),
              floatParam("hueVariation", "HUE VAR", 0.0f, 1.0f, 0.0f),
              floatParam("valueVariation", "VAL VAR", 0.0f, 1.0f, 0.0f)},
             ParticleModuleExecutionStage::Initialize,
             ParticleModuleExecutionCategory::ParticleInitializer,
             {port("particleLifetime", "Lifetime", ParticleModulePortType::Float)},
             {port("particleColor", "Particle Color", ParticleModulePortType::Vec4)},
             {dependency("lifetime.basic", "particleLifetime")}},
            {"size.basic",
             "Size",
             "Size",
             "Size curve endpoints and billboard aspect ratio.",
             CurrentParticleModuleSchemaVersion,
             {floatCurveParam("sizeOverLifetime", "SIZE CURVE", 0.001f, 2.0f, {{0.0f, 0.35f}, {1.0f, 0.75f}}),
              floatParam("sizeRandomness", "SIZE RNG", 0.0f, 1.0f, 0.15f),
              floatParam("aspectRatioMin", "ASPECT MIN", 0.1f, 6.0f, 1.0f),
              floatParam("aspectRatioMax", "ASPECT MAX", 0.1f, 6.0f, 1.0f)},
             ParticleModuleExecutionStage::Initialize,
             ParticleModuleExecutionCategory::ParticleInitializer,
             {port("particleLifetime", "Lifetime", ParticleModulePortType::Float)},
             {port("particleSize", "Particle Size", ParticleModulePortType::Float)},
             {dependency("lifetime.basic", "particleLifetime")}},
            {"rotation.basic",
             "Rotation",
             "Rotation",
             "Billboard spin and mesh angular velocity.",
             CurrentParticleModuleSchemaVersion,
             {floatParam("spinMin", "SPIN MIN", -8.0f, 8.0f, -0.8f),
              floatParam("spinMax", "SPIN MAX", -8.0f, 8.0f, 0.8f),
              floatParam("meshSpinXMin", "MESH X-", -8.0f, 8.0f, -0.8f),
              floatParam("meshSpinYMin", "MESH Y-", -8.0f, 8.0f, -0.8f),
              floatParam("meshSpinZMin", "MESH Z-", -8.0f, 8.0f, -0.8f),
              floatParam("meshSpinXMax", "MESH X+", -8.0f, 8.0f, 0.8f),
              floatParam("meshSpinYMax", "MESH Y+", -8.0f, 8.0f, 0.8f),
              floatParam("meshSpinZMax", "MESH Z+", -8.0f, 8.0f, 0.8f),
              boolParam("randomMeshRotation", "RANDOM MESH", true)},
             ParticleModuleExecutionStage::Initialize,
             ParticleModuleExecutionCategory::ParticleInitializer,
             {port("particleLifetime", "Lifetime", ParticleModulePortType::Float)},
             {port("particleRotation", "Particle Rotation", ParticleModulePortType::Vec3)},
             {dependency("lifetime.basic", "particleLifetime")}},
            {"renderer.basic",
             "Renderer",
             "Renderer",
             "Particle primitive, blend, sprite mask, and render material paths.",
             CurrentParticleModuleSchemaVersion,
             {enumParam(
                  "primitive", "PRIMITIVE", static_cast<uint32_t>(ParticlePrimitive::Billboard), primitiveOptions),
              enumParam("blend", "BLEND", static_cast<uint32_t>(ParticleBlendMode::Alpha), blendOptions),
              enumParam(
                  "spriteShape", "SPRITE", static_cast<uint32_t>(ParticleSpriteShape::SoftCircle), spriteShapeOptions),
              stringParam("texturePath", "TEXTURE", {}, ParticleModuleAssetPicker::Texture),
              stringParam("meshPath", "MESH", {}, ParticleModuleAssetPicker::Mesh),
              stringParam("materialPath", "MATERIAL", {}, ParticleModuleAssetPicker::None),
              floatParam("spriteEdgeSoftness", "EDGE", 0.0f, 1.0f, 1.0f),
              floatParam("softness", "SOFT", 0.0f, 240.0f, 80.0f),
              floatParam("meshSoftness", "MESH SOFT", 0.0f, 240.0f, 0.0f),
              floatParam("lightingInfluence", "LIGHT", 0.0f, 1.0f, 0.0f),
              boolParam("frustumCulling", "FRUSTUM", true),
              boolParam("distanceCulling", "DIST CULL", false),
              boolParam("simulateWhenCulled", "SIM CULLED", true),
              floatParam("cullPadding", "CULL PAD", 0.0f, 8.0f, 0.5f),
              floatParam("maxDrawDistance", "MAX DIST", 0.0f, 200.0f, 0.0f),
              floatParam("lodNearDistance", "LOD NEAR", 0.0f, 200.0f, 12.0f),
              floatParam("lodFarDistance", "LOD FAR", 0.0f, 400.0f, 42.0f),
              floatParam("lodMinSpawnScale", "LOD SPAWN", 0.0f, 1.0f, 0.35f),
              floatParam("lodMinRenderScale", "LOD SIZE", 0.0f, 1.0f, 0.50f),
              floatParam("velocityStretch", "STRETCH", 0.0f, 0.25f, 0.0f),
              floatParam("velocityStretchMax", "STR MAX", 0.0f, 8.0f, 3.0f),
              floatParam("meshScaleX", "MESH X", 0.01f, 6.0f, 1.0f),
              floatParam("meshScaleY", "MESH Y", 0.01f, 6.0f, 1.0f),
              floatParam("meshScaleZ", "MESH Z", 0.01f, 6.0f, 1.0f)},
             ParticleModuleExecutionStage::Render,
             ParticleModuleExecutionCategory::Renderer,
             {port("particleColor", "Particle Color", ParticleModulePortType::Vec4),
              port("particleSize", "Particle Size", ParticleModulePortType::Float),
              port("particleRotation", "Particle Rotation", ParticleModulePortType::Vec3)},
             {port("renderParticles", "Render Particles", ParticleModulePortType::ParticleStream)},
             {dependency("color.basic", "particleColor"),
              dependency("size.basic", "particleSize"),
              dependency("rotation.basic", "particleRotation", false)}},
            {"bursts.basic",
             "Bursts",
             "Bursts",
             "First burst authoring bridge for the current runtime burst list.",
             CurrentParticleModuleSchemaVersion,
             {ParticleModuleParameterDefinition{.id            = "bursts",
                                                .label         = "TIMELINE",
                                                .type          = ParticleModuleParameterType::BurstTimeline,
                                                .minValue      = 0.0f,
                                                .maxValue      = 12.0f,
                                                .defaultBursts = {}}},
             ParticleModuleExecutionStage::Spawn,
             ParticleModuleExecutionCategory::Emitter,
             {port("spawnRequests", "Spawn Requests", ParticleModulePortType::Flow)},
             {port("burstRequests", "Burst Requests", ParticleModulePortType::Flow)},
             {dependency("spawn.basic", "spawnRequests")}},
        };
        return definitions;
    }

    const ParticleModuleDefinition* findParticleModuleDefinition(const std::string& typeId)
    {
        const auto& definitions = particleModuleDefinitions();
        const auto  it          = std::find_if(definitions.begin(),
                                               definitions.end(),
                                               [&](const ParticleModuleDefinition& definition)
                                               {
                                         return definition.typeId == typeId;
                                               });
        return it == definitions.end() ? nullptr : &*it;
    }

    const ParticleModuleParameterDefinition* findParameterDefinition(const ParticleModuleDefinition* definition,
                                                                     const std::string&              parameterId)
    {
        if (!definition)
            return nullptr;

        const auto it = std::ranges::find(definition->parameters, parameterId, &ParticleModuleParameterDefinition::id);
        return it == definition->parameters.end() ? nullptr : &*it;
    }

    ParticleModuleExecutionStage moduleExecutionStage(const std::string& typeId)
    {
        const ParticleModuleDefinition* definition = findParticleModuleDefinition(typeId);
        return definition == nullptr ? ParticleModuleExecutionStage::Update : definition->executionStage;
    }

    const ParticleModulePort* findOutputPort(const ParticleModuleDefinition& definition, const std::string& id)
    {
        const auto it = std::find_if(definition.outputs.begin(),
                                     definition.outputs.end(),
                                     [&](const ParticleModulePort& output)
                                     {
                                         return output.id == id;
                                     });
        return it == definition.outputs.end() ? nullptr : &*it;
    }

    const ParticleModulePort* findInputPort(const ParticleModuleDefinition& definition, const std::string& id)
    {
        const auto it = std::find_if(definition.inputs.begin(),
                                     definition.inputs.end(),
                                     [&](const ParticleModulePort& input)
                                     {
                                         return input.id == id;
                                     });
        return it == definition.inputs.end() ? nullptr : &*it;
    }
} // namespace gts::particles
