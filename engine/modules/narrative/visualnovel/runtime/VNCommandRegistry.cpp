#include "VNCommandRegistry.h"

#include <utility>

namespace gts::vn
{
    void VNCommandRegistry::registerCommand(const std::string& name, VNCommandHandler handler)
    {
        if (name.empty())
            return;

        handlers[name] = std::move(handler);
    }

    void VNCommandRegistry::unregisterCommand(const std::string& name)
    {
        handlers.erase(name);
    }

    bool VNCommandRegistry::hasCommand(const std::string& name) const
    {
        return handlers.contains(name);
    }

    VNCommandResult VNCommandRegistry::execute(const std::string&               name,
                                               const VNCommandExecutionContext& context,
                                               const VNCommand&                 command) const
    {
        const auto it = handlers.find(name);
        if (it == handlers.end())
            return {};

        return it->second(context, command);
    }
} // namespace gts::vn
