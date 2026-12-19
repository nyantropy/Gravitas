#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "ParticleEffectAsset.h"

namespace gts::particles
{
    std::string particleGraphUniqueId(const std::vector<std::string>& used, const std::string& base);

    ParticleModuleInstance* findParticleGraphModule(ParticleEffectEmitter& emitter, const std::string& stableId);

    const ParticleModuleInstance* findParticleGraphModule(const ParticleEffectEmitter& emitter,
                                                          const std::string&           stableId);

    ParticleGraphNode* findParticleGraphNode(ParticleEffectGraph& graph, const std::string& nodeId);

    const ParticleGraphNode* findParticleGraphNode(const ParticleEffectGraph& graph, const std::string& nodeId);

    ParticleGraphNode* findParticleGraphNodeForModule(ParticleEffectGraph& graph, const std::string& moduleStableId);

    const ParticleGraphNode* findParticleGraphNodeForModule(const ParticleEffectGraph& graph,
                                                            const std::string&         moduleStableId);

    const ParticleGraphNode* findParticleGraphNodeForType(const ParticleEffectGraph& graph, const std::string& typeId);

    ParticleGraphLink* findParticleGraphLink(ParticleEffectGraph& graph,
                                             const std::string&   fromNodeId,
                                             const std::string&   fromPortId,
                                             const std::string&   toNodeId,
                                             const std::string&   toPortId);

    const ParticleGraphLink* findParticleGraphLink(const ParticleEffectGraph& graph,
                                                   const std::string&         fromNodeId,
                                                   const std::string&         fromPortId,
                                                   const std::string&         toNodeId,
                                                   const std::string&         toPortId);

    std::vector<std::string> particleGraphNodeIds(const ParticleEffectGraph& graph);

    std::vector<std::string> particleGraphLinkIds(const ParticleEffectGraph& graph);

    std::vector<std::string> particleGraphFrameIds(const ParticleEffectGraph& graph);

    ParticleGraphNode makeParticleGraphNode(const ParticleModuleInstance& module, size_t index);

    void pruneParticleGraphLinks(ParticleEffectGraph& graph);

    bool connectParticleGraphLink(ParticleEffectGraph& graph,
                                  const std::string&   fromNodeId,
                                  const std::string&   fromPortId,
                                  const std::string&   toNodeId,
                                  const std::string&   toPortId);

    void connectParticleGraphDependencies(ParticleEffectGraph& graph);

    void syncParticleGraphWithModules(ParticleEffectEmitter& emitter);

    bool addParticleGraphNode(ParticleEffectEmitter& emitter, const ParticleModuleDefinition& definition);

    bool removeParticleGraphNode(ParticleEffectEmitter& emitter, const std::string& nodeId);

    bool toggleParticleGraphDependencyLink(ParticleEffectEmitter& emitter, const std::string& nodeId);

    bool addParticleGraphFrameForNode(ParticleEffectEmitter& emitter, const std::string& nodeId);

    bool addParticleGraphCommentForNode(ParticleEffectEmitter& emitter, const std::string& nodeId);

    bool validateParticleEffectGraph(const ParticleEffectEmitter&                emitter,
                                     std::vector<ParticleModuleGraphDiagnostic>* diagnostics = nullptr);
} // namespace gts::particles
