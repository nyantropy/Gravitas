#pragma once

#include <functional>
#include <string>
#include <unordered_map>

#include "VNTypes.h"

struct EcsControllerContext;

namespace gts::vn
{
    class VNRuntime;
    class VNStage;

    struct VNCommandResult
    {
        bool        complete = true;
        std::string jumpLabel;
        bool        stopScript = false;
    };

    struct VNCommandExecutionContext
    {
        VNRuntime& runtime;
        VNStage&   stage;
        // Borrowed for this handler call; never retain frame services.
        const EcsControllerContext& frame;
    };

    using VNCommandHandler = std::function<VNCommandResult(const VNCommandExecutionContext&, const VNCommand&)>;

    class VNCommandRegistry
    {
        public:
        void registerCommand(const std::string& name, VNCommandHandler handler);

        void unregisterCommand(const std::string& name);

        bool hasCommand(const std::string& name) const;

        VNCommandResult
        execute(const std::string& name, const VNCommandExecutionContext& context, const VNCommand& command) const;

        private:
        std::unordered_map<std::string, VNCommandHandler> handlers;
    };
} // namespace gts::vn
