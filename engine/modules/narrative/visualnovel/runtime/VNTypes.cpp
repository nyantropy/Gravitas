#include "VNTypes.h"

namespace gts::vn
{
    void VNDialogueState::clear()
    {
        *this = VNDialogueState{};
    }

    void VNScript::addLabel(const std::string& label)
    {
        labels[label] = commands.size();
    }

    void VNScript::add(const VNCommand& command)
    {
        commands.push_back(command);
    }

    bool VNScript::findLabel(const std::string& label, std::size_t& outCursor) const
    {
        const auto it = labels.find(label);
        if (it == labels.end())
            return false;

        outCursor = it->second;
        return true;
    }

    const VNSpriteMotionPreset* VNSpriteMotionProfile::findPreset(const std::string& name) const
    {
        const auto it = presets.find(name);
        return it == presets.end() ? nullptr : &it->second;
    }
} // namespace gts::vn
