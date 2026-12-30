#pragma once

#include <filesystem>
#include <string>
#include "GtsImageDecode.h"

bool decodeGtsSvg(const std::filesystem::path& path, GtsDecodedImage& image, std::string* error = nullptr);
