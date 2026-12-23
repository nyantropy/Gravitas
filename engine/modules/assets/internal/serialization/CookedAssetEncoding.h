#pragma once

#include "AssetSerializers.h"

namespace gts::rendering::detail
{
    void setError(std::string* error, const std::string& message);

    class ByteWriter
    {
        public:
        explicit ByteWriter(std::vector<uint8_t>& bytes);

        size_t position() const;

        void writeU8(uint8_t value);

        void writeU16(uint16_t value);

        void writeU32(uint32_t value);

        void writeU64(uint64_t value);

        void writeFloat(float value);

        void writeString(const std::string& value);

        void writeReference(const AssetReference& reference);

        void patchU64(size_t offset, uint64_t value);

        private:
        std::vector<uint8_t>& bytes;
    };

    class ByteReader
    {
        public:
        ByteReader(const std::vector<uint8_t>& bytes, size_t begin, size_t size);

        bool readU8(uint8_t& value);

        bool readU16(uint16_t& value);

        bool readU32(uint32_t& value);

        bool readU64(uint64_t& value);

        bool readFloat(float& value);

        bool readString(std::string& value);

        bool readReference(AssetReference& reference);

        bool consumed() const;

        size_t position() const;

        private:
        bool canRead(size_t size) const;

        const std::vector<uint8_t>& bytes;
        size_t                      cursor = 0;
        size_t                      end    = 0;
    };

    struct Header
    {
        uint32_t magic                 = 0;
        uint16_t version               = 0;
        uint16_t assetType             = 0;
        uint32_t flags                 = 0;
        uint32_t headerSize            = 0;
        uint64_t assetId               = 0;
        uint64_t payloadOffset         = 0;
        uint64_t payloadSize           = 0;
        uint64_t dependencyTableOffset = 0;
        uint64_t dependencyTableSize   = 0;
        uint64_t checksum              = 0;
    };

    bool readHeader(const std::vector<uint8_t>& bytes,
                    CookedAssetType             expectedType,
                    uint16_t                    expectedVersion,
                    Header&                     header,
                    std::string*                error);

    bool readFileBytes(const std::filesystem::path& path, std::vector<uint8_t>& bytes, std::string* error);

    bool writeFileBytes(const std::filesystem::path& path, const std::vector<uint8_t>& bytes, std::string* error);

    void
    writeHeader(ByteWriter& writer, uint16_t version, CookedAssetType assetType, AssetId assetId, uint32_t flags = 0);

    void
    finalizeHeader(ByteWriter& writer, size_t payloadSize, size_t dependencyTableOffset, size_t dependencyTableSize);

    void writeVec3(ByteWriter& writer, const glm::vec3& value);

    void writeVec4(ByteWriter& writer, const glm::vec4& value);

    bool readVec3(ByteReader& reader, glm::vec3& value);

    bool readVec4(ByteReader& reader, glm::vec4& value);

    void writeDependencies(ByteWriter& writer, const std::vector<AssetReference>& dependencies);

    bool readDependencies(const std::vector<uint8_t>&  bytes,
                          const Header&                header,
                          std::vector<AssetReference>& dependencies,
                          std::string*                 error);

} // namespace gts::rendering::detail
