#include "ToolLaunchPreset.h"
#include "GtsJsonParser.h"

#include <algorithm>
#include <array>
#include <system_error>
#include "types/EnumName.h"
#include <limits>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

#include "GtsPaths.h"

namespace gts::tools
{
    bool ToolStartupOptions::hasAnyToolState() const
    {
        return hasVisible || hasWorkspace || !particleEffect.empty() || !assetManifest.empty() || hasVisualEvaluation ||
               hasDebugDraw || hasGizmos || hasSelectedEmitter || hasSelectedModule;
    }

    namespace
    {
        constexpr std::array toolWorkspaceNames{gts::EnumName{ToolWorkspace::World, "world"},
                                                gts::EnumName{ToolWorkspace::Particles, "particles"},
                                                gts::EnumName{ToolWorkspace::Assets, "assets"},
                                                gts::EnumName{ToolWorkspace::World, "world_viewer"},
                                                gts::EnumName{ToolWorkspace::World, "viewer"},
                                                gts::EnumName{ToolWorkspace::Particles, "particle"},
                                                gts::EnumName{ToolWorkspace::Particles, "particle_editor"},
                                                gts::EnumName{ToolWorkspace::Assets, "asset"},
                                                gts::EnumName{ToolWorkspace::Assets, "asset_browser"}};

    } // namespace

    bool loadToolLaunchPreset(const std::string& path, ToolLaunchPreset& outPreset, std::string* outError)
    {
        namespace fs = std::filesystem;

        fs::path        resolvedPath(path);
        std::error_code pathError;
        const bool      directExists = fs::exists(resolvedPath, pathError);
        if (pathError)
        {
            if (outError)
                *outError = "Could not inspect tooling preset: " + pathError.message();
            return false;
        }
        if (!directExists && resolvedPath.is_relative())
        {
            const fs::path rooted       = GtsPaths::getProjectRoot() / resolvedPath;
            const bool     rootedExists = fs::exists(rooted, pathError);
            if (pathError)
            {
                if (outError)
                    *outError = "Could not inspect tooling preset: " + pathError.message();
                return false;
            }
            if (rootedExists)
                resolvedPath = rooted;
        }
        std::ifstream file(resolvedPath);
        if (!file)
        {
            if (outError != nullptr)
                *outError = "Could not open tooling preset: " + resolvedPath.string();
            return false;
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        if (file.bad() || buffer.bad())
        {
            if (outError)
                *outError = "Could not read tooling preset: " + resolvedPath.string();
            return false;
        }
        file.close();
        if (file.fail())
        {
            if (outError)
                *outError = "Could not close tooling preset: " + resolvedPath.string();
            return false;
        }

        GtsJsonValue root;
        std::string  parseError;
        if (!GtsJsonParser::parse(buffer.str(), root, &parseError) || !root.isObject())
        {
            if (outError != nullptr)
                *outError = parseError.empty() ? "Invalid tooling preset JSON" : parseError;
            return false;
        }

        ToolLaunchPreset preset;

        if (const GtsJsonValue* tools = root.find("tools"))
        {
            if (const auto visible = tools->findBool("visible"))
            {
                preset.tools.hasVisible = true;
                preset.tools.visible    = *visible;
            }
            if (const auto workspace = tools->findString("workspace"))
            {
                preset.tools.hasWorkspace       = true;
                std::string normalizedWorkspace = *workspace;
                std::transform(normalizedWorkspace.begin(),
                               normalizedWorkspace.end(),
                               normalizedWorkspace.begin(),
                               [](unsigned char ch)
                               {
                                   return static_cast<char>(std::tolower(ch));
                               });
                const auto parsedWorkspace = gts::enumValue(toolWorkspaceNames, normalizedWorkspace);
                if (!parsedWorkspace)
                {
                    if (outError != nullptr)
                        *outError = "Unknown tooling workspace: " + *workspace;
                    return false;
                }
                preset.tools.workspace = *parsedWorkspace;
            }
            if (const auto visualEvaluation = tools->findBool("visualEvaluation"))
            {
                preset.tools.hasVisualEvaluation = true;
                preset.tools.visualEvaluation    = *visualEvaluation;
            }
            if (const auto debugDraw = tools->findBool("debugDraw"))
            {
                preset.tools.hasDebugDraw     = true;
                preset.tools.debugDrawEnabled = *debugDraw;
            }
            if (const auto gizmos = tools->findBool("gizmos"))
            {
                preset.tools.hasGizmos     = true;
                preset.tools.gizmosEnabled = *gizmos;
            }
            if (const auto scene = tools->findString("scene"))
                preset.tools.scene = *scene;
            if (const auto particleEffect = tools->findString("particleEffect"))
                preset.tools.particleEffect = *particleEffect;
            if (const auto assetManifest = tools->findString("assetManifest"))
                preset.tools.assetManifest = *assetManifest;
            if (const auto selectedEmitter = tools->findUInt64("selectedEmitter");
                selectedEmitter && *selectedEmitter <= std::numeric_limits<size_t>::max())
            {
                preset.tools.hasSelectedEmitter = true;
                preset.tools.selectedEmitter    = static_cast<size_t>(*selectedEmitter);
            }
            else if (const auto number = tools->findNumber("selectedEmitter"); number && *number < 0)
            {
                preset.tools.hasSelectedEmitter = true;
                preset.tools.selectedEmitter    = 0;
            }
            if (const auto selectedModule = tools->findUInt64("selectedModule");
                selectedModule && *selectedModule <= std::numeric_limits<size_t>::max())
            {
                preset.tools.hasSelectedModule = true;
                preset.tools.selectedModule    = static_cast<size_t>(*selectedModule);
            }
            else if (const auto number = tools->findNumber("selectedModule"); number && *number < 0)
            {
                preset.tools.hasSelectedModule = true;
                preset.tools.selectedModule    = 0;
            }
        }

        if (const GtsJsonValue* screenshots = root.find("screenshots"))
        {
            if (const auto enabled = screenshots->findBool("enabled"))
                preset.screenshots.enabled = *enabled;
            if (const auto afterSeconds = screenshots->findFloat("afterSeconds"))
                preset.screenshots.afterSeconds = std::max(0.0f, *afterSeconds);
            if (const auto intervalSeconds = screenshots->findFloat("intervalSeconds"))
                preset.screenshots.intervalSeconds = std::max(0.0f, *intervalSeconds);
            if (const auto count = screenshots->findUInt32("count"))
                preset.screenshots.count = *count;
            else if (const auto number = screenshots->findNumber("count"); number && *number < 0)
                preset.screenshots.count = 0;
            if (const auto directory = screenshots->findString("directory"))
                preset.screenshots.directory = *directory;
            if (const auto exitAfterCapture = screenshots->findBool("exitAfterCapture"))
                preset.screenshots.exitAfterCapture = *exitAfterCapture;
        }

        outPreset = std::move(preset);
        return true;
    }
} // namespace gts::tools
