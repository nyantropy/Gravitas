#include "RenderingRuntime.h"
#include "GtsCommand.h"
#include "ScreenshotCommand.h"
#include "RenderCommandPayloads.h"
#include "RenderEngineCommands.h"
#include "GraphicsSettingsRequestCompletion.h"
#include "IGtsGraphicsModule.h"
#include <any>

namespace gts::rendering
{
    bool RenderingRuntime::applyExtensionCommand(const GtsExtensionCommand& command)
    {
        if (command.name == REQUEST_SCREENSHOT_COMMAND)
        {
            if (const auto* payload = std::any_cast<ScreenshotCommand>(&command.payload))
                graphics.requestScreenshot(payload->directory);
            return true;
        }

        if (command.name == SET_FRUSTUM_CULLING_ENABLED_COMMAND)
        {
            const auto* payload = std::any_cast<SetFrustumCullingEnabledCommand>(&command.payload);
            if (payload == nullptr)
                return true;
            if (!graphicsSettingsCallback)
            {
                setVisibilityEnabled(payload->enabled);
                return true;
            }

            auto settings                            = graphics.getRequestedGraphicsSettings();
            settings.rendering.frustumCullingEnabled = payload->enabled;
            const auto result                        = graphicsSettingsCallback(settings);
            if (result.accepted() && pendingGraphicsRequest)
            {
                pendingGraphicsRequest->publish(GraphicsSettingsRequestStatus::Superseded,
                                                "Superseded by a later graphics settings change.",
                                                graphics.getGraphicsRuntimeState());
                pendingGraphicsRequest.reset();
            }
            return true;
        }

        if (command.name == SET_FRUSTUM_FREEZE_COMMAND)
        {
            if (const auto* payload = std::any_cast<SetFrustumFreezeCommand>(&command.payload))
                setVisibilityFrozen(payload->frozen);
            return true;
        }

        if (command.name == APPLY_GRAPHICS_SETTINGS_COMMAND)
        {
            const auto* payload = std::any_cast<ApplyGraphicsSettingsCommand>(&command.payload);
            if (payload == nullptr)
                return true;

            const auto result =
                graphicsSettingsCallback
                    ? graphicsSettingsCallback(payload->settings)
                    : GraphicsSettingsApplyResult{GraphicsSettingsApplyStatus::Rejected,
                                                  "Graphics settings application service is unavailable."};
            const auto observed = graphics.getGraphicsRuntimeState();
            if (result.accepted() && pendingGraphicsRequest)
            {
                pendingGraphicsRequest->publish(GraphicsSettingsRequestStatus::Superseded,
                                                "Superseded by a later accepted graphics settings request.",
                                                observed);
                pendingGraphicsRequest.reset();
            }
            if (!payload->completion)
                return true;

            GraphicsSettingsRequestStatus status = GraphicsSettingsRequestStatus::Applied;
            if (result.status == GraphicsSettingsApplyStatus::Rejected)
                status = GraphicsSettingsRequestStatus::Rejected;
            else if (result.status == GraphicsSettingsApplyStatus::Pending)
                status = GraphicsSettingsRequestStatus::Pending;
            payload->completion->publish(status, result.message, observed);
            if (status == GraphicsSettingsRequestStatus::Pending)
                pendingGraphicsRequest = payload->completion;
            return true;
        }

        return false;
    }
} // namespace gts::rendering
