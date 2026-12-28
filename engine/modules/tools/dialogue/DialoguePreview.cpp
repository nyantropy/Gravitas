#include "DialoguePreview.h"

#include <stdexcept>
#include <utility>

#include "DialogueOperations.h"
#include "ECSWorld.h"

namespace gts::tools
{
    DialoguePreview::DialoguePreview(const DialogueToolCatalog& inCatalog, DialoguePreviewConfig inConfig)
        : catalog(inCatalog), config(inConfig)
    {
    }

    DialoguePreview::~DialoguePreview() = default;

    bool DialoguePreview::active() const
    {
        return world != nullptr;
    }

    void DialoguePreview::stop()
    {
        runtime = {};
        world.reset();
        setup.clear();
        visited.clear();
        route.clear();
        options.clear();
        current.clear();
        handoff.clear();
        returnGraph.clear();
    }

    dialogue::DialogueContext DialoguePreview::context()
    {
        dialogue::DialogueContext result;
        result.world           = world.get();
        result.actionRequested = [this](const auto& action, const auto&)
        {
            const auto* spec = findOperation(catalog.actions, action.id);
            if (!actions.empty())
                actions += "\n";
            actions += spec ? spec->label : action.id;
            if (!runtime.actions().hasAction(action.id))
                actions += "   (simulated)";
            if (spec && !spec->returnGraphId.empty())
            {
                handoff     = spec->label;
                returnGraph = spec->returnGraphId;
            }
        };
        return result;
    }

    void DialoguePreview::restart(const dialogue::DialogueGraph& graph, const std::string& start)
    {
        validateDialogueOperations(catalog, graph, setup);
        auto                      isolated = std::make_unique<ECSWorld>();
        dialogue::DialogueRuntime fresh;
        if (config.prepare)
            config.prepare(*isolated, fresh);
        for (const auto& [id, node] : graph.nodes)
            for (const auto& choice : node.choices)
                for (const auto& condition : choice.conditions)
                    if (!fresh.conditions().hasCondition(condition.id))
                        throw std::runtime_error(id + " / No preview condition for " + condition.id);

        runtime = std::move(fresh);
        world   = std::move(isolated);
        setupCatalog.actions.clear();
        for (const auto& spec : catalog.actions)
            if (runtime.actions().hasAction(spec.id) && spec.returnGraphId.empty())
                setupCatalog.actions.push_back(spec);
        auto ctx = context();
        for (const auto& action : setup)
            runtime.actions().execute(action, ctx);

        visited.clear();
        route.clear();
        actions.clear();
        handoff.clear();
        returnGraph.clear();
        current        = start;
        auto copy      = graph;
        copy.startNode = start;
        runtime.start(std::move(copy), ctx);
        showStep(graph);
    }

    void DialoguePreview::advance(const dialogue::DialogueGraph& graph, std::size_t choice)
    {
        actions.clear();
        if (!handoff.empty())
        {
            handoff.clear();
            returnGraph.clear();
            current = graph.startNode;
            runtime.start(graph, context());
        }
        else
        {
            const auto& node    = graph.nodes.at(current);
            const auto& visible = runtime.getVisibleChoices();
            const auto  output  = visible.empty() ? node.choices.size() : visible.at(choice).sourceIndex;
            route.emplace(current, output);
            const auto& next = visible.empty() ? node.nextNode : node.choices[output].targetNode;
            // Immediate ends clear the runtime cursor during entry.
            if (!next.empty())
                current = next;
            if (visible.empty())
                runtime.advance(context());
            else
                runtime.selectChoice(choice, context());
        }
        showStep(graph);
    }

    void DialoguePreview::showStep(const dialogue::DialogueGraph& graph)
    {
        visited.insert(current);
        story = config.describe ? config.describe(*world) : "";
        options.clear();
        if (!handoff.empty())
        {
            if (returnGraph == graph.id)
                options.push_back("Return to " + graph.startNode);
            return;
        }
        if (!runtime.isActive())
            return;
        for (const auto& choice : runtime.getVisibleChoices())
            options.push_back(choice.text);
        if (options.empty())
            options.push_back(runtime.getCurrentNode()->nextNode.empty() ? "Finish" : "Continue");
    }
} // namespace gts::tools
