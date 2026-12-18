#pragma once

#include "ObjSourceReader.h"

namespace gts::obj
{
    class ObjMaterialReader final : public tinyobj::MaterialReader
    {
        public:
        ObjMaterialReader(std::filesystem::path directory, std::vector<MaterialSource>& sources);
        bool operator()(const std::string&                name,
                        std::vector<tinyobj::material_t>* materials,
                        std::map<std::string, int>*       materialMap,
                        std::string*                      warning,
                        std::string*                      error) override;

        private:
        std::filesystem::path        baseDirectory;
        std::vector<MaterialSource>& materialSources;
    };
} // namespace gts::obj
