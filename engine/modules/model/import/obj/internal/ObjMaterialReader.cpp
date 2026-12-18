#include "ObjMaterialReader.h"

#include <fstream>
#include <sstream>
#include <utility>

namespace gts::obj
{
    ObjMaterialReader::ObjMaterialReader(std::filesystem::path directory, std::vector<MaterialSource>& sources)
        : baseDirectory(std::move(directory)), materialSources(sources)
    {
    }

    bool ObjMaterialReader::operator()(const std::string&                name,
                                       std::vector<tinyobj::material_t>* materials,
                                       std::map<std::string, int>*       materialMap,
                                       std::string*                      warning,
                                       std::string*                      error)

    {
        const std::filesystem::path path = (baseDirectory / name).lexically_normal();
        std::ifstream               input(path);
        if (!input)
        {
            *warning += "Cannot read material library: " + path.string() + "\n";
            return false;
        }
        std::string                 text;
        std::string                 line;
        std::string                 materialName;
        MaterialSource              metadata{path.parent_path(), {}};
        std::vector<MaterialSource> nextSources;
        while (std::getline(input, line))
        {
            text += line + '\n';
            std::istringstream words(line);
            std::string        keyword;
            words >> keyword;
            if (keyword.empty() || keyword.starts_with('#'))
                continue;
            std::string value;
            std::getline(words >> std::ws, value);
            if (keyword == "newmtl")
            {
                if (!materialName.empty())
                    nextSources.push_back(std::move(metadata));
                metadata     = {path.parent_path(), {}};
                materialName = value;
            }
            else
            {
                metadata.properties[keyword] = value;
            }
        }
        if (input.bad())
        {
            *error += "Could not read material library: " + path.string() + "\n";
            return false;
        }
        nextSources.push_back(std::move(metadata));
        const size_t       firstMaterial = materials->size();
        std::istringstream materialInput(text);
        tinyobj::LoadMtl(materialMap, materials, &materialInput, warning, error);
        if (materials->size() - firstMaterial != nextSources.size())
        {
            *error += "Material source metadata does not match parsed materials: " + path.string() + "\n";
            return false;
        }
        for (auto& next : nextSources)
            materialSources.push_back(std::move(next));
        return true;
    }
} // namespace gts::obj
