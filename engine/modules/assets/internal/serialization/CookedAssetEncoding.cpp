#include "CookedAssetEncoding.h"

#include <bit>
#include <fstream>
#include <limits>
#include <system_error>
#include <utility>

namespace gts::rendering::detail
{
    ByteWriter::ByteWriter(std::vector<uint8_t>& bytes) : bytes(bytes) {}

    size_t ByteWriter::position() const
    {
        return bytes.size();
    }

    void ByteWriter::writeU8(uint8_t value)
    {
        bytes.push_back(value);
    }

    void ByteWriter::writeU16(uint16_t value)
    {
        bytes.push_back(static_cast<uint8_t>(value & 0xFFu));
        bytes.push_back(static_cast<uint8_t>((value >> 8u) & 0xFFu));
    }

    void ByteWriter::writeU32(uint32_t value)
    {
        for (uint32_t shift = 0; shift < 32u; shift += 8u)
            bytes.push_back(static_cast<uint8_t>((value >> shift) & 0xFFu));
    }

    void ByteWriter::writeU64(uint64_t value)
    {
        for (uint32_t shift = 0; shift < 64u; shift += 8u)
            bytes.push_back(static_cast<uint8_t>((value >> shift) & 0xFFull));
    }

    void ByteWriter::writeFloat(float value)
    {
        writeU32(std::bit_cast<uint32_t>(value));
    }

    void ByteWriter::writeString(const std::string& value)
    {
        writeU32(static_cast<uint32_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
    }

    void ByteWriter::writeReference(const AssetReference& reference)
    {
        writeU64(reference.id);
        writeString(reference.logicalPath);
    }

    void ByteWriter::patchU64(size_t offset, uint64_t value)
    {
        for (uint32_t i = 0; i < 8u; ++i)
            bytes[offset + i] = static_cast<uint8_t>((value >> (i * 8u)) & 0xFFull);
    }

    ByteReader::ByteReader(const std::vector<uint8_t>& bytes, size_t begin, size_t size)
        : bytes(bytes), cursor(begin), end(begin + size)
    {
    }

    bool ByteReader::readU8(uint8_t& value)
    {
        if (!canRead(1u))
            return false;
        value = bytes[cursor++];
        return true;
    }

    bool ByteReader::readU16(uint16_t& value)
    {
        if (!canRead(2u))
            return false;
        value = static_cast<uint16_t>(bytes[cursor + 0u]) | static_cast<uint16_t>(bytes[cursor + 1u] << 8u);
        cursor += 2u;
        return true;
    }

    bool ByteReader::readU32(uint32_t& value)
    {
        if (!canRead(4u))
            return false;
        value = 0;
        for (uint32_t i = 0; i < 4u; ++i)
            value |= static_cast<uint32_t>(bytes[cursor + i]) << (i * 8u);
        cursor += 4u;
        return true;
    }

    bool ByteReader::readU64(uint64_t& value)
    {
        if (!canRead(8u))
            return false;
        value = 0;
        for (uint32_t i = 0; i < 8u; ++i)
            value |= static_cast<uint64_t>(bytes[cursor + i]) << (i * 8u);
        cursor += 8u;
        return true;
    }

    bool ByteReader::readFloat(float& value)
    {
        uint32_t bits = 0;
        if (!readU32(bits))
            return false;
        value = std::bit_cast<float>(bits);
        return true;
    }

    bool ByteReader::readString(std::string& value)
    {
        uint32_t size = 0;
        if (!readU32(size) || size > MaxCookedAssetStringBytes || !canRead(size))
            return false;
        value.assign(reinterpret_cast<const char*>(bytes.data() + cursor), static_cast<size_t>(size));
        cursor += size;
        return true;
    }

    bool ByteReader::readReference(AssetReference& reference)
    {
        return readU64(reference.id) && readString(reference.logicalPath);
    }

    bool ByteReader::consumed() const
    {
        return cursor == end;
    }

    size_t ByteReader::position() const
    {
        return cursor;
    }

    bool ByteReader::canRead(size_t size) const
    {
        return cursor <= end && size <= end - cursor;
    }

    void setError(std::string* error, const std::string& message)
    {
        if (error != nullptr)
            *error = message;
    }

    bool readHeader(const std::vector<uint8_t>& bytes,
                    CookedAssetType             expectedType,
                    uint16_t                    expectedVersion,
                    Header&                     header,
                    std::string*                error)
    {
        if (bytes.size() < CookedAssetHeaderSize)
        {
            setError(error, "Cooked asset file is smaller than the header");
            return false;
        }

        ByteReader reader(bytes, 0, CookedAssetHeaderSize);
        if (!reader.readU32(header.magic) || !reader.readU16(header.version) || !reader.readU16(header.assetType) ||
            !reader.readU32(header.flags) || !reader.readU32(header.headerSize) || !reader.readU64(header.assetId) ||
            !reader.readU64(header.payloadOffset) || !reader.readU64(header.payloadSize) ||
            !reader.readU64(header.dependencyTableOffset) || !reader.readU64(header.dependencyTableSize) ||
            !reader.readU64(header.checksum))
        {
            setError(error, "Cooked asset header is truncated");
            return false;
        }

        if (header.magic != CookedAssetMagic)
        {
            setError(error, "Cooked asset magic number is invalid");
            return false;
        }
        if (header.version != expectedVersion)
        {
            setError(error, "Cooked asset format version is unsupported");
            return false;
        }
        if (header.assetType != static_cast<uint16_t>(expectedType))
        {
            setError(error, "Cooked asset type does not match serializer");
            return false;
        }
        if (header.headerSize != CookedAssetHeaderSize || header.payloadOffset < header.headerSize)
        {
            setError(error, "Cooked asset header size or payload offset is invalid");
            return false;
        }
        if (header.payloadOffset > bytes.size() ||
            header.payloadSize > bytes.size() - static_cast<size_t>(header.payloadOffset))
        {
            setError(error, "Cooked asset payload range is invalid");
            return false;
        }
        if (header.dependencyTableSize == 0)
        {
            if (header.dependencyTableOffset != 0)
            {
                setError(error, "Cooked asset dependency table offset is invalid");
                return false;
            }
        }
        else if (header.dependencyTableOffset > bytes.size() ||
                 header.dependencyTableSize > bytes.size() - static_cast<size_t>(header.dependencyTableOffset))
        {
            setError(error, "Cooked asset dependency table range is invalid");
            return false;
        }

        if (header.dependencyTableSize != 0)
        {
            const uint64_t payloadEnd = header.payloadOffset + header.payloadSize;
            if (header.dependencyTableOffset < payloadEnd)
            {
                setError(error, "Cooked asset dependency table overlaps the payload");
                return false;
            }
        }

        return true;
    }

    bool readFileBytes(const std::filesystem::path& path, std::vector<uint8_t>& bytes, std::string* error)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file)
        {
            setError(error, "Could not open cooked asset file for reading: " + path.string());
            return false;
        }

        const std::streamsize size = file.tellg();
        if (size < 0)
        {
            setError(error, "Could not determine cooked asset file size: " + path.string());
            return false;
        }

        if (!file.seekg(0, std::ios::beg))
        {
            setError(error, "Could not seek cooked asset file: " + path.string());
            return false;
        }
        bytes.resize(static_cast<size_t>(size));
        if (!bytes.empty() && !file.read(reinterpret_cast<char*>(bytes.data()), size))
        {
            setError(error, "Could not read cooked asset file: " + path.string());
            return false;
        }
        return true;
    }

    bool writeFileBytes(const std::filesystem::path& path, const std::vector<uint8_t>& bytes, std::string* error)
    {
        if (!path.parent_path().empty())
        {
            std::error_code directoryError;
            std::filesystem::create_directories(path.parent_path(), directoryError);
            if (directoryError)
            {
                setError(error, "Could not create cooked asset directory: " + directoryError.message());
                return false;
            }
        }

        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        if (!file)
        {
            setError(error, "Could not open cooked asset file for writing: " + path.string());
            return false;
        }

        if (!bytes.empty())
            file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        file.close();
        if (!file.good())
        {
            setError(error, "Could not write cooked asset file: " + path.string());
            return false;
        }
        return true;
    }

    void writeHeader(ByteWriter& writer, uint16_t version, CookedAssetType assetType, AssetId assetId, uint32_t flags)
    {
        writer.writeU32(CookedAssetMagic);
        writer.writeU16(version);
        writer.writeU16(static_cast<uint16_t>(assetType));
        writer.writeU32(flags);
        writer.writeU32(CookedAssetHeaderSize);
        writer.writeU64(assetId);
        writer.writeU64(CookedAssetHeaderSize);
        writer.writeU64(0);
        writer.writeU64(0);
        writer.writeU64(0);
        writer.writeU64(0);
    }

    void
    finalizeHeader(ByteWriter& writer, size_t payloadSize, size_t dependencyTableOffset, size_t dependencyTableSize)
    {
        writer.patchU64(CookedAssetPayloadSizeOffset, static_cast<uint64_t>(payloadSize));
        writer.patchU64(CookedAssetDependencyTableOffsetOffset,
                        dependencyTableSize == 0 ? 0 : static_cast<uint64_t>(dependencyTableOffset));
        writer.patchU64(CookedAssetDependencyTableSizeOffset, static_cast<uint64_t>(dependencyTableSize));
        writer.patchU64(56, 0);
    }

    void writeVec3(ByteWriter& writer, const glm::vec3& value)
    {
        writer.writeFloat(value.x);
        writer.writeFloat(value.y);
        writer.writeFloat(value.z);
    }

    void writeVec4(ByteWriter& writer, const glm::vec4& value)
    {
        writer.writeFloat(value.x);
        writer.writeFloat(value.y);
        writer.writeFloat(value.z);
        writer.writeFloat(value.w);
    }

    bool readVec3(ByteReader& reader, glm::vec3& value)
    {
        return reader.readFloat(value.x) && reader.readFloat(value.y) && reader.readFloat(value.z);
    }

    bool readVec4(ByteReader& reader, glm::vec4& value)
    {
        return reader.readFloat(value.x) && reader.readFloat(value.y) && reader.readFloat(value.z) &&
               reader.readFloat(value.w);
    }

    void writeDependencies(ByteWriter& writer, const std::vector<AssetReference>& dependencies)
    {
        writer.writeU32(static_cast<uint32_t>(dependencies.size()));
        for (const AssetReference& dependency : dependencies)
            writer.writeReference(dependency);
    }

    bool readDependencies(const std::vector<uint8_t>&  bytes,
                          const Header&                header,
                          std::vector<AssetReference>& dependencies,
                          std::string*                 error)
    {
        if (header.dependencyTableSize == 0)
        {
            dependencies.clear();
            return true;
        }
        ByteReader reader(
            bytes, static_cast<size_t>(header.dependencyTableOffset), static_cast<size_t>(header.dependencyTableSize));
        uint32_t count = 0;
        if (!reader.readU32(count) || count > MaxCookedAssetDependencies)
        {
            setError(error, "Cooked asset dependency table count is invalid");
            return false;
        }

        dependencies.clear();
        dependencies.reserve(count);
        for (uint32_t i = 0; i < count; ++i)
        {
            AssetReference reference;
            if (!reader.readReference(reference))
            {
                setError(error, "Cooked asset dependency table is corrupted");
                return false;
            }
            dependencies.push_back(std::move(reference));
        }

        if (!reader.consumed())
        {
            setError(error, "Cooked asset dependency table has trailing bytes");
            return false;
        }
        return true;
    }
} // namespace gts::rendering::detail
