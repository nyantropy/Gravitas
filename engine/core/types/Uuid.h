#pragma once

#include <string>
#include <string_view>

namespace gts
{
    class Uuid
    {
        public:
        static std::string generate();
        static bool        valid(std::string_view value);
    };
} // namespace gts
