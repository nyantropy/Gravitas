#include "AssetCompilerUsage.h"

#include <iostream>

namespace gts::assetc
{
    void printUsage()
    {
        std::cerr << "usage: assetc import <source> [--output <directory>] "
                  << "[--importer <name>] [--base-color-texture <path>] [--vertex-color-only] "
                  << "[--texture-role <role>] [--single-mip]\n"
                  << "       assetc cook-assets <copied assets directory>\n";
    }
} // namespace gts::assetc
