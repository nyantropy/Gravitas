#include "InputBindingSerializer.h"

#include <charconv>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

#include "GtsJsonParser.h"
#include "InputKeyNames.h"

namespace
{
    constexpr char versionField[]  = "version";
    constexpr char bindingsField[] = "bindings";

    std::optional<InputBindingDocument> readBindings(const GtsJsonValue& root)
    {
        InputBindingDocument document;
        document.version = root.requireInt32(versionField);
        for (const auto& json : root.requireArray(bindingsField))
        {
            InputBinding binding;
            binding.action      = json.requireString("action");
            binding.passthrough = json.boolOr("passthrough", binding.passthrough);
            if (json.find("context"))
                binding.context = json.requireString("context");
            if (json.find("mode"))
            {
                const auto mode = gts::enumValue(activationModeNames, json.requireString("mode"));
                if (!mode)
                    return std::nullopt;
                binding.mode = *mode;
            }
            if (json.find("pausePolicy"))
            {
                const auto policy = gts::enumValue(pausePolicyNames, json.requireString("pausePolicy"));
                if (!policy)
                    return std::nullopt;
                binding.pausePolicy = *policy;
            }
            if (json.find("modifiers"))
            {
                for (const auto& modifier : json.requireArray("modifiers"))
                {
                    if (!modifier.isString())
                        return std::nullopt;
                    const auto flag = gts::enumValue(modifierFlagNames, modifier.asString());
                    if (!flag)
                        return std::nullopt;
                    binding.trigger.modifiers |= *flag;
                }
            }

            const auto&            codeName = json.requireString("code");
            const std::string_view type     = json.find("type") ? std::string_view(json.requireString("type")) : "key";
            const auto             triggerType = gts::enumValue(inputTriggerTypeNames, type);
            if (!triggerType)
                return std::nullopt;
            binding.trigger.type = *triggerType;
            if (binding.trigger.type == InputTrigger::Type::Key)
            {
                const auto keyCode = stringToKeyCode(codeName);
                if (!keyCode)
                    return std::nullopt;
                binding.trigger.code = *keyCode;
            }
            else
            {
                const auto result =
                    std::from_chars(codeName.data(), codeName.data() + codeName.size(), binding.trigger.code);
                if (result.ec != std::errc{} || result.ptr != codeName.data() + codeName.size())
                    return std::nullopt;
                if (binding.trigger.type == InputTrigger::Type::GamepadAxis)
                    binding.trigger.axisIndex = binding.trigger.code;
            }
            document.bindings.push_back(std::move(binding));
        }
        return document;
    }

    GtsJsonValue bindingDocument(const std::vector<InputBinding>& bindings, int version)
    {
        GtsJsonValue::Array array;
        for (const auto& binding : bindings)
        {
            GtsJsonValue::Array modifiers;
            for (const auto& entry : modifierFlagNames)
                if (hasModifier(binding.trigger.modifiers, entry.value))
                    modifiers.emplace_back(std::string(entry.name));
            GtsJsonValue::Object object{
                {"action", binding.action},
                {"type", std::string(gts::enumName(inputTriggerTypeNames, binding.trigger.type).value_or("key"))},
                {"code",
                 binding.trigger.type == InputTrigger::Type::Key ? keyCodeToString(binding.trigger.code)
                                                                 : std::to_string(binding.trigger.code)},
                {"modifiers", std::move(modifiers)},
                {"mode", std::string(gts::enumName(activationModeNames, binding.mode).value_or("pressed"))},
                {"context", binding.context},
                {"pausePolicy",
                 std::string(gts::enumName(pausePolicyNames, binding.pausePolicy).value_or("gameplay"))}};
            if (binding.passthrough)
                object.emplace_back("passthrough", true);
            array.emplace_back(std::move(object));
        }
        return GtsJsonValue::Object{{versionField, version}, {bindingsField, std::move(array)}};
    }
} // namespace

std::optional<InputBindingDocument> parseInputBindingDocument(const std::string& source)
{
    GtsJsonValue root;
    if (!GtsJsonParser::parse(source, root))
        return std::nullopt;
    try
    {
        return readBindings(root);
    }
    catch (const std::invalid_argument&)
    {
        return std::nullopt;
    }
}

std::string serializeInputBindingDocument(const std::vector<InputBinding>& bindings, int version)
{
    return GtsJsonParser::serialize(bindingDocument(bindings, version)) + "\n";
}

bool loadInputBindingDocumentFromFile(const std::string& path, InputBindingDocument& document)
{
    try
    {
        auto parsed = readBindings(GtsJsonParser::loadFile(path));
        if (!parsed)
            return false;
        document = std::move(*parsed);
        return true;
    }
    catch (const GtsJsonFileError&)
    {
        return false;
    }
    catch (const std::invalid_argument&)
    {
        return false;
    }
}

bool saveInputBindingDocumentToFile(const std::string& path, const std::vector<InputBinding>& bindings, int version)
{
    try
    {
        GtsJsonParser::saveFile(path, bindingDocument(bindings, version));
        return true;
    }
    catch (const GtsJsonFileError&)
    {
        return false;
    }
    catch (const std::invalid_argument&)
    {
        return false;
    }
}
