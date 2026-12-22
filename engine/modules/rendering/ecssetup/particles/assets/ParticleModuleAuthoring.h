#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "types/EnumName.h"
#include "GlmConfig.h"
#include "ParticleEmitterComponent.h"
#include "ParticleTypes.h"

namespace gts::particles
{
    inline constexpr uint32_t V1ParticleModuleSchemaVersion       = 1u;
    inline constexpr uint32_t CurrentParticleModuleSchemaVersion  = 3u;
    inline constexpr uint32_t CurrentParticleProgramSchemaVersion = 1u;

    enum class ParticleModuleParameterType
    {
        Float,
        UInt,
        Bool,
        Enum,
        String,
        FloatCurve,
        ColorGradient,
        BurstTimeline
    };

    inline constexpr std::array particleModuleParameterTypeNames{
        gts::EnumName{ParticleModuleParameterType::Float, "float"},
        gts::EnumName{ParticleModuleParameterType::UInt, "uint"},
        gts::EnumName{ParticleModuleParameterType::Bool, "bool"},
        gts::EnumName{ParticleModuleParameterType::Enum, "enum"},
        gts::EnumName{ParticleModuleParameterType::String, "string"},
        gts::EnumName{ParticleModuleParameterType::FloatCurve, "floatCurve"},
        gts::EnumName{ParticleModuleParameterType::ColorGradient, "colorGradient"},
        gts::EnumName{ParticleModuleParameterType::BurstTimeline, "burstTimeline"}};

    enum class ParticleModuleAssetPicker
    {
        None,
        Texture,
        Mesh
    };

    enum class ParticleModuleExecutionStage
    {
        Spawn,
        Initialize,
        Update,
        Render
    };

    enum class ParticleModuleExecutionCategory
    {
        Emitter,
        ParticleInitializer,
        ParticleUpdater,
        Renderer
    };

    enum class ParticleModulePortType
    {
        Flow,
        ParticleStream,
        Float,
        UInt,
        Bool,
        Enum,
        String,
        FloatCurve,
        ColorGradient,
        BurstTimeline,
        Vec3,
        Vec4
    };

    struct ParticleModulePort
    {
        std::string            id;
        std::string            label;
        ParticleModulePortType type = ParticleModulePortType::Flow;
    };

    struct ParticleModuleDependency
    {
        std::string typeId;
        std::string outputId;
        bool        required = true;
    };

    enum class ParticleModuleGraphDiagnosticSeverity
    {
        Warning,
        Error
    };

    struct ParticleModuleGraphDiagnostic
    {
        ParticleModuleGraphDiagnosticSeverity severity = ParticleModuleGraphDiagnosticSeverity::Error;
        std::string                           moduleStableId;
        std::string                           moduleTypeId;
        std::string                           message;
    };

    struct ParticleModuleEnumOption
    {
        uint32_t    value = 0;
        std::string label;
    };

    struct ParticleModuleParameterDefinition
    {
        std::string                           id;
        std::string                           label;
        ParticleModuleParameterType           type         = ParticleModuleParameterType::Float;
        float                                 minValue     = 0.0f;
        float                                 maxValue     = 1.0f;
        float                                 defaultFloat = 0.0f;
        uint32_t                              defaultUInt  = 0;
        bool                                  defaultBool  = false;
        std::string                           defaultString{};
        ParticleFloatCurve                    defaultFloatCurve{};
        ParticleColorCurve                    defaultColorGradient{};
        std::vector<ParticleBurst>            defaultBursts{};
        bool                                  wholeNumber = false;
        ParticleModuleAssetPicker             assetPicker = ParticleModuleAssetPicker::None;
        std::vector<ParticleModuleEnumOption> enumOptions{};
        std::optional<ParticleEmitterShape>   applicableShape{};
    };

    struct ParticleModuleDefinition
    {
        std::string                                    typeId;
        std::string                                    category;
        std::string                                    displayName;
        std::string                                    description;
        uint32_t                                       version = CurrentParticleModuleSchemaVersion;
        std::vector<ParticleModuleParameterDefinition> parameters;
        ParticleModuleExecutionStage                   executionStage = ParticleModuleExecutionStage::Update;
        ParticleModuleExecutionCategory       executionCategory = ParticleModuleExecutionCategory::ParticleUpdater;
        std::vector<ParticleModulePort>       inputs;
        std::vector<ParticleModulePort>       outputs;
        std::vector<ParticleModuleDependency> dependencies;
    };

    struct ParticleModuleParameter
    {
        std::string                 id;
        ParticleModuleParameterType type       = ParticleModuleParameterType::Float;
        float                       floatValue = 0.0f;
        uint32_t                    uintValue  = 0;
        bool                        boolValue  = false;
        std::string                 stringValue;
        ParticleFloatCurve          floatCurveValue;
        ParticleColorCurve          colorGradientValue;
        std::vector<ParticleBurst>  burstTimelineValue;
    };

    struct ParticleModuleInstance
    {
        std::string                          stableId;
        std::string                          typeId;
        std::string                          displayName;
        uint32_t                             version = CurrentParticleModuleSchemaVersion;
        bool                                 enabled = true;
        std::vector<ParticleModuleParameter> parameters;
    };

    enum class ParticleProgramBackend
    {
        CpuDescriptor
    };

    struct ParticleCompiledModule
    {
        std::string                     stableId;
        std::string                     typeId;
        std::string                     displayName;
        ParticleModuleExecutionStage    executionStage    = ParticleModuleExecutionStage::Update;
        ParticleModuleExecutionCategory executionCategory = ParticleModuleExecutionCategory::ParticleUpdater;
        bool                            enabled           = true;
        uint32_t                        parameterCount    = 0;
        uint32_t                        inputCount        = 0;
        uint32_t                        outputCount       = 0;
        uint32_t                        dependencyCount   = 0;
    };

    struct ParticleCompiledParticleProgram
    {
        uint32_t                                   schemaVersion = CurrentParticleProgramSchemaVersion;
        ParticleProgramBackend                     backend       = ParticleProgramBackend::CpuDescriptor;
        bool                                       valid         = false;
        ParticleEmitterComponent                   runtimeDescriptor;
        std::vector<ParticleCompiledModule>        modules;
        std::vector<ParticleModuleGraphDiagnostic> diagnostics;
        uint32_t                                   deadNodesEliminated       = 0;
        uint32_t                                   staticParametersEvaluated = 0;
        uint32_t                                   curvesBaked               = 0;
        uint32_t                                   modulesFused              = 0;
    };

    const char* executionStageLabel(ParticleModuleExecutionStage stage);

    const char* executionStageShortLabel(ParticleModuleExecutionStage stage);

    const char* executionCategoryLabel(ParticleModuleExecutionCategory category);

    uint32_t executionStageOrder(ParticleModuleExecutionStage stage);

    const std::vector<ParticleModuleDefinition>& particleModuleDefinitions();

    const ParticleModuleDefinition* findParticleModuleDefinition(const std::string& typeId);

    const ParticleModuleParameterDefinition* findParameterDefinition(const ParticleModuleDefinition* definition,
                                                                     const std::string&              parameterId);

    ParticleModuleExecutionStage moduleExecutionStage(const std::string& typeId);

    const ParticleModulePort* findOutputPort(const ParticleModuleDefinition& definition, const std::string& id);

    const ParticleModulePort* findInputPort(const ParticleModuleDefinition& definition, const std::string& id);

    bool validateParticleModuleDefinitions(std::vector<ParticleModuleGraphDiagnostic>* diagnostics = nullptr);

    bool validateParticleModuleStack(const std::vector<ParticleModuleInstance>&  modules,
                                     std::vector<ParticleModuleGraphDiagnostic>* diagnostics = nullptr);

    std::vector<const ParticleModuleInstance*>
    buildParticleModuleExecutionPlan(const std::vector<ParticleModuleInstance>& modules);

    ParticleModuleParameter makeDefaultParameter(const ParticleModuleParameterDefinition& definition);

    ParticleModuleInstance makeDefaultModuleInstance(const ParticleModuleDefinition& definition);

    ParticleModuleParameter* findParameter(ParticleModuleInstance& module, const std::string& id);

    const ParticleModuleParameter* findParameter(const ParticleModuleInstance& module, const std::string& id);

    void setFloatParameter(ParticleModuleInstance& module, const std::string& id, float value);

    void setUIntParameter(ParticleModuleInstance& module, const std::string& id, uint32_t value);

    void setBoolParameter(ParticleModuleInstance& module, const std::string& id, bool value);

    void setStringParameter(ParticleModuleInstance& module, const std::string& id, const std::string& value);

    void setFloatCurveParameter(ParticleModuleInstance& module, const std::string& id, const ParticleFloatCurve& value);

    void
    setColorGradientParameter(ParticleModuleInstance& module, const std::string& id, const ParticleColorCurve& value);

    void setBurstTimelineParameter(ParticleModuleInstance&           module,
                                   const std::string&                id,
                                   const std::vector<ParticleBurst>& value);

    float floatParameter(const ParticleModuleInstance& module, const std::string& id, float fallback = 0.0f);

    uint32_t uintParameter(const ParticleModuleInstance& module, const std::string& id, uint32_t fallback = 0u);

    bool boolParameter(const ParticleModuleInstance& module, const std::string& id, bool fallback = false);

    std::string
    stringParameter(const ParticleModuleInstance& module, const std::string& id, const std::string& fallback = {});

    ParticleFloatCurve floatCurveParameter(const ParticleModuleInstance& module,
                                           const std::string&            id,
                                           const ParticleFloatCurve&     fallback = {});

    ParticleColorCurve colorGradientParameter(const ParticleModuleInstance& module,
                                              const std::string&            id,
                                              const ParticleColorCurve&     fallback = {});

    std::vector<ParticleBurst> burstTimelineParameter(const ParticleModuleInstance&     module,
                                                      const std::string&                id,
                                                      const std::vector<ParticleBurst>& fallback = {});

    ParticleModuleInstance moduleFromDescriptor(const ParticleModuleDefinition& definition,
                                                const ParticleEmitterComponent& emitter);

    std::vector<ParticleModuleInstance> buildModulesFromEmitterDescriptor(const ParticleEmitterComponent& emitter);

    void completeModuleParameters(ParticleModuleInstance& module);

    void applyParticleModulesToEmitterDescriptor(const std::vector<ParticleModuleInstance>& modules,
                                                 ParticleEmitterComponent&                  emitter);

    void migrateParticleEmitterModules(std::vector<ParticleModuleInstance>& modules,
                                       ParticleEmitterComponent&            descriptor);
} // namespace gts::particles
