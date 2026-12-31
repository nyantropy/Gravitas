#include "AssetCompilerUsage.h"

#include <iostream>

namespace gts::assetc
{
    void printUsage()
    {
        std::cerr << "usage: assetc import <source> [--output <directory>] "
                  << "[--importer <name>] [--base-color-texture <path>] [--vertex-color-only] "
                  << "[--texture-role <role>] [--single-mip]\n"
                  << "       assetc cook-material <resources> <source> <output resources>\n"
                  << "       assetc validate-project <resources directory>\n"
                  << "       assetc cook-assets <assets directory> [--validate-only]\n";
    }
} // namespace gts::assetc
