#include "ObjSourceReader.h"
#include "ObjMaterialReader.h"

#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string_view>
#include <utility>

namespace gts::obj
{
    namespace
    {
        bool sourceError(std::vector<GtsModelDiagnostic>& diagnostics,
                         const std::string&               location,
                         const std::string&               code,
                         const std::string&               message)
        {
            diagnostics.push_back({GtsModelDiagnosticSeverity::Error, code, message, location});
            return false;
        }

    } // namespace

    bool
    readObjSource(const std::filesystem::path& path, SourceData& source, std::vector<GtsModelDiagnostic>& diagnostics)
    {
        std::ifstream input(path);
        if (!input)
            return sourceError(diagnostics, path.string(), "OBJ_READ_FAILED", "Cannot open OBJ source.");
        std::string text;
        size_t      expectedTriangles = 0;
        // TinyOBJ inserts white colors and may drop malformed polygons during
        // triangulation - so we record color presence and reject invalid indices first

        {

            std::array<size_t, 3> counts{}; // position, texcoord, normal
            std::string           line;
            size_t                lineNumber = 0;
            while (std::getline(input, line))
            {
                ++lineNumber;
                if (const size_t comment = line.find('#'); comment != std::string::npos)
                {
                    line.erase(comment);
                }
                text += line + '\n';
                std::istringstream words(line);
                std::string        keyword;
                words >> keyword;
                const std::string location = path.string() + ":" + std::to_string(lineNumber);
                if (keyword == "v" || keyword == "vn" || keyword == "vt")
                {
                    size_t      components = 0;
                    std::string token;
                    while (words >> token)
                    {
                        std::string_view valueToken(token);
                        if (valueToken.starts_with('+'))
                            valueToken.remove_prefix(1);
                        float      value = 0;
                        const auto parsed =
                            std::from_chars(valueToken.data(), valueToken.data() + valueToken.size(), value);
                        if (parsed.ec != std::errc{} || parsed.ptr != valueToken.data() + valueToken.size() ||
                            !std::isfinite(value))
                        {
                            return sourceError(diagnostics,
                                               location,
                                               "OBJ_ATTRIBUTE_INVALID",
                                               "OBJ attribute contains an invalid numeric value.");
                        }
                        ++components;
                    }
                    if (components < (keyword == "vt" ? 1u : 3u))
                    {
                        return sourceError(
                            diagnostics, location, "OBJ_ATTRIBUTE_INVALID", "OBJ attribute has too few components.");
                    }
                    const size_t kind = keyword == "v" ? 0 : keyword == "vt" ? 1 : 2;
                    if (++counts[kind] > static_cast<size_t>(std::numeric_limits<int>::max()))
                    {
                        return sourceError(
                            diagnostics, location, "OBJ_TOO_LARGE", "OBJ exceeds TinyOBJ index capacity.");
                    }
                    if (keyword == "v")
                        source.authoredColors.push_back(components >= 6);
                }
                else if (keyword == "f")
                {
                    size_t      corners = 0;
                    std::string token;
                    while (words >> token)
                    {
                        {

                            const std::array<const char*, 3> codes    = {"OBJ_POSITION_INDEX_OUT_OF_RANGE",
                                                                         "OBJ_TEXCOORD_INDEX_OUT_OF_RANGE",
                                                                         "OBJ_NORMAL_INDEX_OUT_OF_RANGE"};
                            size_t                           start    = 0;
                            bool                             complete = false;
                            for (size_t component = 0; component < 3; ++component)
                            {
                                const size_t           end = token.find('/', start);
                                const std::string_view part(token.data() + start,
                                                            (end == std::string::npos ? token.size() : end) - start);
                                if (part.empty())
                                {
                                    if (component != 1 || end == std::string::npos)
                                    {
                                        return sourceError(diagnostics,
                                                           location,
                                                           codes[component],
                                                           "Missing required OBJ index in " + token);
                                    }
                                }
                                else
                                {
                                    auto number = part;
                                    if (number.starts_with('+'))
                                        number.remove_prefix(1);
                                    int64_t    index = 0;
                                    const auto parsed =
                                        std::from_chars(number.data(), number.data() + number.size(), index);
                                    const int64_t limit = static_cast<int64_t>(counts[component]);
                                    if (parsed.ec != std::errc{} || parsed.ptr != number.data() + number.size() ||
                                        index == 0 || index < -limit || index > limit)
                                        return sourceError(
                                            diagnostics, location, codes[component], "Invalid OBJ index in " + token);
                                }
                                if (end == std::string::npos)
                                {
                                    complete = true;
                                    break;
                                }
                                start = end + 1;
                            }
                            if (!complete)
                                return sourceError(diagnostics,
                                                   location,
                                                   "OBJ_INDEX_INVALID",
                                                   "Too many index components in " + token);
                        }
                        ++corners;
                    }
                    if (corners < 3)
                    {
                        return sourceError(
                            diagnostics, location, "OBJ_FACE_INVALID", "A face requires at least three corners.");
                    }
                    expectedTriangles += corners - 2;
                }
                else if (keyword == "l" || keyword == "p")
                {
                    diagnostics.push_back({GtsModelDiagnosticSeverity::Warning,
                                           "OBJ_UNSUPPORTED_PRIMITIVE",
                                           "Only OBJ faces are imported; line/point records are omitted.",
                                           location});
                }
            }
            if (input.bad())
                return sourceError(diagnostics, path.string(), "OBJ_READ_FAILED", "Could not read OBJ source.");
        }

        ObjMaterialReader  materialReader(path.parent_path(), source.materialSources);
        std::istringstream objInput(text);
        std::string        warning;
        std::string        error;
        const bool         loaded = tinyobj::LoadObj(&source.attributes,
                                                     &source.shapes,
                                                     &source.materials,
                                                     &warning,
                                                     &error,
                                                     &objInput,
                                                     &materialReader,
                                                     true,
                                                     true);
        if (!warning.empty())
        {
            diagnostics.push_back({GtsModelDiagnosticSeverity::Warning, "OBJ_PARSE_WARNING", warning, path.string()});
        }
        if (!loaded || !error.empty())
        {
            return sourceError(
                diagnostics, path.string(), "OBJ_PARSE_FAILED", error.empty() ? "TinyOBJ parsing failed." : error);
        }
        size_t triangles = 0;
        for (const auto& shape : source.shapes)
            triangles += shape.mesh.num_face_vertices.size();
        if (triangles != expectedTriangles)
        {
            return sourceError(diagnostics,
                               path.string(),
                               "OBJ_TRIANGULATION_FAILED",
                               "TinyOBJ did not preserve all source faces during triangulation.");
        }
        if (source.authoredColors.size() != source.attributes.vertices.size() / 3 ||
            source.materialSources.size() != source.materials.size())
        {
            return sourceError(diagnostics,
                               path.string(),
                               "OBJ_SOURCE_METADATA_INVALID",
                               "Source metadata does not match TinyOBJ output.");
        }
        return true;
    }
} // namespace gts::obj
