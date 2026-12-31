#include "GltfSourceReader.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cctype>
#include <limits>
#include <fstream>
#include <string_view>
#include <utility>

#include "GtsJsonParser.h"

namespace gts::gltf
{
    namespace
    {
        bool readFileBytes(const std::filesystem::path& path, std::vector<uint8_t>& bytes)
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (!file)
                return false;
            const std::streamsize size = file.tellg();
            if (size < 0)
                return false;
            if (!file.seekg(0, std::ios::beg))
                return false;
            bytes.resize(static_cast<size_t>(size));
            return bytes.empty() || static_cast<bool>(file.read(reinterpret_cast<char*>(bytes.data()), size));
        }

        uint32_t readU32LE(const std::vector<uint8_t>& bytes, size_t offset)
        {
            if (offset > bytes.size() || bytes.size() - offset < 4u)
                return 0;
            return static_cast<uint32_t>(bytes[offset + 0u]) | (static_cast<uint32_t>(bytes[offset + 1u]) << 8u) |
                   (static_cast<uint32_t>(bytes[offset + 2u]) << 16u) |
                   (static_cast<uint32_t>(bytes[offset + 3u]) << 24u);
        }

        int base64Value(char ch)
        {
            if (ch >= 'A' && ch <= 'Z')
                return ch - 'A';
            if (ch >= 'a' && ch <= 'z')
                return ch - 'a' + 26;
            if (ch >= '0' && ch <= '9')
                return ch - '0' + 52;
            if (ch == '+')
                return 62;
            if (ch == '/')
                return 63;
            return -1;
        }

        size_t componentSize(int32_t componentType)
        {
            switch (componentType)
            {
            case 5120:
            case 5121:
                return 1;
            case 5122:
            case 5123:
                return 2;
            case 5125:
            case 5126:
                return 4;
            }
            return 0;
        }
    } // namespace

    [[noreturn]] void throwDecodeError(std::string code, std::string message, std::string location)
    {
        throw DecodeError{
            {GtsModelDiagnosticSeverity::Error, std::move(code), std::move(message), std::move(location)}};
    }
    void requireObject(const GtsJsonValue& value, const std::string& location)
    {
        if (!value.isObject())
            throwDecodeError("GLTF_SCHEMA", "Expected an object", location);
    }
    const GtsJsonValue::Array& readArray(const GtsJsonValue* value, const std::string& location)
    {
        static const GtsJsonValue::Array empty;
        if (!value)
            return empty;
        if (!value->isArray())
            throwDecodeError("GLTF_SCHEMA", "Expected an array", location);
        return value->asArray();
    }
    uint32_t readUnsignedInteger(const GtsJsonValue& value, const std::string& location)
    {
        auto number = value.tryUInt32();
        if (!number)
            throwDecodeError("GLTF_SCHEMA", "Expected a uint32 integer", location);
        return *number;
    }
    uint32_t readUnsignedField(const GtsJsonValue&     value,
                               const char*             key,
                               const std::string&      location,
                               std::optional<uint32_t> fallback)
    {
        if (const auto* field = value.find(key))
            return readUnsignedInteger(*field, location + "." + key);
        if (fallback)
            return *fallback;
        throwDecodeError("GLTF_SCHEMA", "Missing required integer", location + "." + key);
    }
    std::string readStringField(const GtsJsonValue& value,
                                const char*         key,
                                const std::string&  location,
                                const std::string&  fallback)
    {
        const auto* field = value.find(key);
        if (!field)
            return fallback;
        if (!field->isString())
            throwDecodeError("GLTF_SCHEMA", "Expected a string", location + "." + key);
        return field->asString();
    }

    bool readBooleanField(const GtsJsonValue& value, const char* key, const std::string& location, bool fallback)
    {
        const auto* field = value.find(key);
        if (!field)
            return fallback;
        if (!field->isBool())
            throwDecodeError("GLTF_SCHEMA", "Expected a boolean", location + "." + key);
        return field->asBool();
    }

    float readFloatField(const GtsJsonValue& value, const char* key, const std::string& location, float fallback)
    {
        const auto* field = value.find(key);
        if (!field)
            return fallback;
        const auto result = field->tryFloat();
        if (!result || !std::isfinite(*result))
            throwDecodeError("GLTF_SCHEMA", "Expected a finite float", location + "." + key);
        return *result;
    }
    std::vector<float> readFloatVector(const GtsJsonValue& value, size_t count, const std::string& location)
    {
        const auto& values = readArray(&value, location);
        if (values.size() != count)
            throwDecodeError("GLTF_VECTOR_SIZE", "Incorrect vector component count", location);
        std::vector<float> result;
        for (const auto& item : values)
        {
            const auto number = item.tryFloat();
            if (!number || !std::isfinite(*number))
                throwDecodeError("GLTF_SCHEMA", "Expected finite vector components", location);
            result.push_back(*number);
        }
        return result;
    }
    std::filesystem::path resolveExternalPath(const std::filesystem::path& directory, const std::string& uri)
    {
        std::string decoded;
        const auto  hex = [](char ch) -> int
        {
            if (ch >= '0' && ch <= '9')
                return ch - '0';
            if (ch >= 'a' && ch <= 'f')
                return ch - 'a' + 10;
            if (ch >= 'A' && ch <= 'F')
                return ch - 'A' + 10;
            return -1;
        };
        for (size_t i = 0; i < uri.size(); ++i)
        {
            char ch = uri[i];
            if (ch == '%')
            {
                if (i + 2 >= uri.size() || hex(uri[i + 1]) < 0 || hex(uri[i + 2]) < 0)
                    throwDecodeError("GLTF_URI", "Malformed URI escape", uri);
                ch = static_cast<char>((hex(uri[i + 1]) << 4) | hex(uri[i + 2]));
                i += 2;
            }
            if (ch == '\0')
                throwDecodeError("GLTF_URI", "NUL in image/buffer URI", uri);
            decoded += ch;
        }
        if (decoded.empty() || uri.find(':') != std::string::npos || uri.starts_with("//") ||
            uri.find_first_of("?#\\") != std::string::npos)
            throwDecodeError("GLTF_URI_UNSUPPORTED", "Only local relative file URIs are supported", uri);
        return std::filesystem::absolute(directory / std::filesystem::path(decoded)).lexically_normal();
    }
    std::vector<uint8_t> decodeDataUri(const std::string& uri, std::string& mime, const std::string& location)
    {
        const auto comma = uri.find(',');
        if (!uri.starts_with("data:") || comma == std::string::npos || !uri.substr(0, comma).ends_with(";base64"))
            throwDecodeError("GLTF_DATA_URI", "Expected a base64 data URI", location);
        const auto payload = std::string_view(uri).substr(comma + 1);
        const auto padding = payload.find('=');
        const auto count   = padding == std::string_view::npos ? payload.size() : padding;
        if (payload.empty() || payload.size() % 4 != 0 || payload.size() - count > 2)
            throwDecodeError("GLTF_DATA_URI", "Invalid base64 length/padding", location);
        for (size_t i = 0; i < payload.size(); ++i)
            if (i < count ? base64Value(payload[i]) < 0 : payload[i] != '=')
                throwDecodeError("GLTF_DATA_URI", "Invalid base64 encoding", location);
        if (count && ((payload.size() - count == 2 && (base64Value(payload[count - 1]) & 15)) ||
                      (payload.size() - count == 1 && (base64Value(payload[count - 1]) & 3))))
            throwDecodeError("GLTF_DATA_URI", "Nonzero unused base64 bits", location);
        std::vector<uint8_t> result;
        const auto           metadata = uri.substr(5u, comma - 5u);
        mime                          = metadata.substr(0u, metadata.find(';'));
        uint32_t accumulator          = 0;
        int      bits                 = 0;
        for (char ch : payload)
        {
            if (ch == '=')
                break;
            accumulator = (accumulator << 6u) | static_cast<uint32_t>(base64Value(ch));
            bits += 6;
            if (bits >= 8)
            {
                bits -= 8;
                result.push_back(static_cast<uint8_t>((accumulator >> bits) & 0xFFu));
            }
        }
        return result;
    }

    const Accessor& SourceDocument::requireAccessor(uint32_t index) const
    {
        if (index >= accessors.size())
            throwDecodeError(
                "GLTF_ACCESSOR_REFERENCE", "Invalid accessor index", "accessors[" + std::to_string(index) + "]");
        return accessors[index];
    }
    uint32_t SourceDocument::readUnsignedComponent(const Accessor& a, size_t element, size_t component) const
    {
        const auto&  view   = views[a.view];
        const auto&  buffer = buffers[view.buffer];
        const size_t width  = componentSize(a.componentType);
        const size_t offset = view.offset + a.offset + element * a.stride + component * width;
        uint32_t     value  = 0;
        for (size_t byte = 0; byte < width; ++byte)
            value |= static_cast<uint32_t>(buffer[offset + byte]) << (byte * 8);
        return value;
    }
    float SourceDocument::readFloatComponent(const Accessor& a, size_t element, size_t component) const
    {
        const uint32_t raw = readUnsignedComponent(a, element, component);
        if (a.componentType == 5126)
            return std::bit_cast<float>(raw);
        const int64_t value = a.componentType == 5120   ? (raw >= 128 ? static_cast<int64_t>(raw) - 256 : raw)
                              : a.componentType == 5122 ? (raw >= 32768 ? static_cast<int64_t>(raw) - 65536 : raw)
                                                        : raw;
        if (a.normalized)
        {
            switch (a.componentType)
            {
            case 5120:
                return std::max(static_cast<float>(value) / 127.0f, -1.0f);
            case 5121:
                return static_cast<float>(value) / 255.0f;
            case 5122:
                return std::max(static_cast<float>(value) / 32767.0f, -1.0f);
            case 5123:
                return static_cast<float>(value) / 65535.0f;
            }
        }
        return static_cast<float>(value);
    }

    SourceDocument readGltfSource(const std::filesystem::path&     path,
                                  std::vector<GtsModelDiagnostic>& diagnostics,
                                  bool                             requireEmbeddedResources)
    {
        SourceDocument data;
        data.directory = std::filesystem::absolute(path).parent_path();
        std::vector<uint8_t> bytes, bin;
        std::string          extension = path.extension().string();
        std::transform(extension.begin(),
                       extension.end(),
                       extension.begin(),
                       [](unsigned char ch)
                       {
                           return std::tolower(ch);
                       });
        std::string json;
        bool        hasBin = false;
        if (extension == ".glb")
        {
            const auto rejectGlb = [&](const char* message)
            {
                throwDecodeError("GLTF_GLB_INVALID", message, path.string());
            };
            if (!readFileBytes(path, bytes))
                rejectGlb("Cannot read GLB source");
            if (bytes.size() < 20 || readU32LE(bytes, 0) != 0x46546c67 || readU32LE(bytes, 4) != 2 ||
                readU32LE(bytes, 8) != bytes.size())
                rejectGlb("GLB magic, version, or declared total length is invalid");
            size_t cursor = 12, chunk = 0;
            size_t ignoredChunks = 0;

            while (cursor < bytes.size())
            {
                if (bytes.size() - cursor < 8)
                    rejectGlb("Truncated GLB chunk header");
                const auto length = readU32LE(bytes, cursor), type = readU32LE(bytes, cursor + 4);
                cursor += 8;
                if (length % 4 || length > bytes.size() - cursor)
                    rejectGlb("GLB chunk alignment/range is invalid");
                if (chunk == 0)
                {
                    if (type != 0x4e4f534a || length == 0)
                        rejectGlb("First GLB chunk must be JSON");
                    json.assign(reinterpret_cast<const char*>(bytes.data() + cursor), length);
                }
                else if (type == 0x4e4f534a)
                    rejectGlb("Duplicate GLB JSON chunk");
                else if (type == 0x004e4942)
                {
                    if (chunk != 1 || hasBin)
                        rejectGlb("GLB BIN must be the second chunk and occur once");
                    hasBin = true;
                    bin.assign(bytes.begin() + cursor, bytes.begin() + cursor + length);
                }
                else
                    ++ignoredChunks;
                cursor += length;
                ++chunk;
            }
            for (size_t i = 0; i < ignoredChunks; ++i)
                diagnostics.push_back({GtsModelDiagnosticSeverity::Warning,
                                       "GLTF_GLB_UNKNOWN_CHUNK",
                                       "Unknown GLB chunk ignored",
                                       path.string()});
        }
        else if (extension == ".gltf")
        {
            if (!readFileBytes(path, bytes))
                throwDecodeError("GLTF_READ_FAILED", "Cannot read source", path.string());
            json.assign(bytes.begin(), bytes.end());
        }
        else
            throwDecodeError("GLTF_SOURCE_EXTENSION", "Expected .gltf or .glb", path.string());
        std::string error;
        if (!GtsJsonParser::parse(json, data.root, &error))
            throwDecodeError("GLTF_JSON_INVALID", error, path.string());
        requireObject(data.root, "root");
        if (requireEmbeddedResources)
        {
            for (const auto key : {"buffers", "images"})
                for (auto& part : readArray(data.root.find(key), key))
                    if (part.find("uri") && !part.requireString("uri").starts_with("data:"))
                        throwDecodeError(
                            "GLTF_EXTERNAL", "Export a self-contained GLB with embedded buffers and images", key);
        }
        const auto* asset = data.root.find("asset");
        if (!asset)
            throwDecodeError("GLTF_VERSION", "Missing asset metadata", "asset");
        requireObject(*asset, "asset");
        if (readStringField(*asset, "version", "asset") != "2.0" ||
            readStringField(*asset, "minVersion", "asset", "2.0") != "2.0")
            throwDecodeError("GLTF_VERSION", "Only glTF 2.0 is supported", "asset");

        const auto& buffers = readArray(data.root.find("buffers"), "buffers");
        bool        usedBin = false;
        for (size_t i = 0; i < buffers.size(); ++i)
        {
            const auto  loc    = "buffers[" + std::to_string(i) + "]";
            const auto& source = buffers[i];
            requireObject(source, loc);
            const auto length = readUnsignedField(source, "byteLength", loc);
            if (!length)
                throwDecodeError("GLTF_BUFFER_RANGE", "Buffer byteLength must be positive", loc);
            const auto           uri = readStringField(source, "uri", loc);
            std::vector<uint8_t> buffer;
            if (!source.find("uri") && i == 0 && hasBin)
            {
                usedBin = true;
                buffer  = std::move(bin);
                if (buffer.size() < length || buffer.size() - length > 3)
                    throwDecodeError("GLTF_BUFFER_RANGE",
                                     "BIN size must match declared buffer plus at most three padding bytes",
                                     loc);
                for (size_t pad = length; pad < buffer.size(); ++pad)
                    if (buffer[pad] != 0)
                        throwDecodeError("GLTF_GLB_PADDING", "BIN padding must be zero", loc);
            }
            else if (uri.starts_with("data:"))
            {
                std::string mime;
                buffer = decodeDataUri(uri, mime, loc);
            }
            else if (uri.empty() || !readFileBytes(resolveExternalPath(data.directory, uri), buffer))
                throwDecodeError("GLTF_BUFFER_MISSING", "Cannot read external buffer", loc);
            if (length > buffer.size())
                throwDecodeError("GLTF_BUFFER_RANGE", "Buffer is shorter than byteLength", loc);
            buffer.resize(length);
            data.buffers.push_back(std::move(buffer));
        }
        if (hasBin && !usedBin)
            throwDecodeError("GLTF_GLB_BIN_UNUSED", "BIN chunk has no corresponding buffer[0]", "buffers");
        for (const auto& source : readArray(data.root.find("bufferViews"), "bufferViews"))
        {
            const auto loc = "bufferViews[" + std::to_string(data.views.size()) + "]";
            requireObject(source, loc);
            BufferView view;
            view.buffer = readUnsignedField(source, "buffer", loc);
            view.offset = readUnsignedField(source, "byteOffset", loc, 0);
            view.length = readUnsignedField(source, "byteLength", loc);
            view.stride = readUnsignedField(source, "byteStride", loc, 0);
            if (view.buffer >= data.buffers.size() || !view.length || view.offset > data.buffers[view.buffer].size() ||
                view.length > data.buffers[view.buffer].size() - view.offset)
                throwDecodeError("GLTF_VIEW_RANGE", "bufferView exceeds declared buffer range", loc);
            if (source.find("byteStride") && (view.stride < 4 || view.stride > 252 || view.stride % 4))
                throwDecodeError("GLTF_VIEW_STRIDE", "byteStride must be a multiple of four in [4,252]", loc);
            data.views.push_back(view);
        }
        for (const auto& source : readArray(data.root.find("accessors"), "accessors"))
        {
            const auto loc = "accessors[" + std::to_string(data.accessors.size()) + "]";
            requireObject(source, loc);
            if (source.find("sparse"))
                throwDecodeError("GLTF_SPARSE_UNSUPPORTED",
                                 "Expand sparse accessors before import; overrides are not yet supported",
                                 loc);
            if (!source.find("bufferView"))
                throwDecodeError("GLTF_ACCESSOR_SOURCE_UNSUPPORTED",
                                 "Materialize implicit zero accessors into a bufferView before import",
                                 loc);
            Accessor a;
            a.view          = readUnsignedField(source, "bufferView", loc);
            a.offset        = readUnsignedField(source, "byteOffset", loc, 0);
            a.count         = readUnsignedField(source, "count", loc);
            a.componentType = readUnsignedField(source, "componentType", loc);
            a.type          = readStringField(source, "type", loc);
            if (a.type == "SCALAR")
                a.components = 1;
            else if (a.type == "VEC2")
                a.components = 2;
            else if (a.type == "VEC3")
                a.components = 3;
            else if (a.type == "VEC4")
                a.components = 4;
            else if (a.type == "MAT4")
                a.components = 16;
            a.normalized     = readBooleanField(source, "normalized", loc);
            const auto width = componentSize(a.componentType);
            if (a.view >= data.views.size() || !a.count || !width || !a.components)
                throwDecodeError("GLTF_ACCESSOR_LAYOUT", "Unsupported or invalid accessor layout", loc);
            const auto&  view         = data.views[a.view];
            const size_t elementBytes = width * a.components;
            a.stride                  = view.stride ? view.stride : elementBytes;
            if (a.normalized && (a.componentType == 5125 || a.componentType == 5126))
                throwDecodeError("GLTF_ACCESSOR_LAYOUT", "FLOAT/UNSIGNED_INT cannot be normalized", loc);
            if (a.stride < elementBytes || a.offset % width || view.offset % width || a.stride % width ||
                a.offset > view.length || elementBytes > view.length - a.offset ||
                a.count - 1 > (view.length - a.offset - elementBytes) / a.stride)
                throwDecodeError("GLTF_ACCESSOR_RANGE", "Accessor alignment, stride, or range exceeds bufferView", loc);
            data.accessors.push_back(a);
        }
        return data;
    }
} // namespace gts::gltf
