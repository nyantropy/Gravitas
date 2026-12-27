#include "AnimatedModelSerializer.h"

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "CookedAssetEncoding.h"
#include "GtsAnimationHierarchy.h"
#include "GtsModelImportBundleValidation.h"
#include "ModelAssetSerializer.h"

namespace gts::rendering
{
    namespace
    {
        constexpr uint16_t AnimatedModelVersion = 2;
        constexpr uint32_t ImageSamplers        = 1u;
        constexpr uint32_t MorphTargets         = 2u;
        constexpr uint32_t ClothBindings        = 4u;
        constexpr uint32_t AnimatedModelLayout  = ImageSamplers | MorphTargets;

        void validateBundle(const GtsModelImportBundle& bundle)
        {
            const auto validation = validateGtsModelImportBundle(bundle);
            if (!validation.isValid())
                throw std::runtime_error(validation.diagnostics.front().message);
            if (!bundle.model)
                throw std::runtime_error("Missing primary model");
        }

        // A single field order for both directions. Counts never allocate storage ahead of the input.
        class ModelArchive
        {
            public:
            explicit ModelArchive(detail::ByteReader& input) : reader(&input) {}
            explicit ModelArchive(detail::ByteWriter& output) : writer(&output) {}

            void transfer(GtsModelImportBundle& bundle, uint32_t layout)
            {
                auto& model = *bundle.model;
                array(model.nodes,
                      [&](auto& node)
                      {
                          fields(node.name, node.localTransform, node.children, node.meshIndex, node.skinBindingIndex);
                      });
                field(model.rootNodes);
                array(model.meshes,
                      [&](auto& mesh)
                      {
                          field(mesh.name);
                          array(mesh.primitives,
                                [&](auto& primitive)
                                {
                                    if (primitive.cloth)
                                        throw std::runtime_error("Unbound cloth attributes in mesh " + mesh.name);
                                    field(primitive.topology);
                                    array(primitive.attributes,
                                          [&](auto& attribute)
                                          {
                                              fields(attribute.semantic, attribute.setIndex, attribute.values);
                                          });
                                    fields(primitive.indices, primitive.materialIndex);
                                    array(primitive.morphTargets,
                                          [&](auto& target)
                                          {
                                              fields(target.positionDeltas, target.normalDeltas);
                                          });
                                });
                      });
                if (layout & ClothBindings)
                    array(model.cloth,
                          [&](auto& cloth)
                          {
                              fields(cloth.garmentNode, cloth.skinBinding);
                              array(cloth.particles,
                                    [&](auto& particle)
                                    {
                                        fields(particle.position, particle.joints, particle.weights, particle.pin);
                                    });
                              field(cloth.triangles);
                              array(cloth.bindings,
                                    [&](auto& binding)
                                    {
                                        fields(
                                            binding.triangle, binding.barycentric, binding.offset, binding.influence);
                                    });
                          });
                array(model.materials,
                      [&](auto& material)
                      {
                          fields(material.name,
                                 material.baseColor,
                                 material.metallic,
                                 material.roughness,
                                 material.emissiveFactor,
                                 material.emissiveStrength,
                                 material.normalScale,
                                 material.ambientOcclusionStrength,
                                 material.baseColorImage,
                                 material.metallicImage,
                                 material.roughnessImage,
                                 material.normalImage,
                                 material.ambientOcclusionImage,
                                 material.emissiveImage,
                                 material.alphaMode,
                                 material.alphaCutoff,
                                 material.doubleSided);
                      });
                array(model.images,
                      [&](auto& image)
                      {
                          if (reader)
                              image.source = GtsModelEmbeddedImage{};
                          else if (const auto* path = std::get_if<std::filesystem::path>(&image.source))
                          {
                              GtsModelEmbeddedImage embedded;
                              std::string           error;
                              if (!detail::readFileBytes(*path, embedded.bytes, &error))
                                  throw std::runtime_error(error);
                              if (embedded.bytes.empty())
                                  throw std::runtime_error("Empty model image: " + path->string());
                              // An external image has no declared MIME type. Decoding uses the file bytes.
                              image.source = std::move(embedded);
                          }
                          auto& embedded = std::get<GtsModelEmbeddedImage>(image.source);
                          fields(image.name, embedded.mimeType, embedded.bytes);
                      });

                auto& definitions = bundle.hierarchies;
                array(definitions,
                      [&](auto& definition)
                      {
                          GtsAnimationHierarchy hierarchy;
                          if (writer)
                              hierarchy = *definition;
                          field(hierarchy.name);
                          array(hierarchy.nodes,
                                [&](auto& node)
                                {
                                    fields(node.id.value,
                                           node.name,
                                           node.parentIndex,
                                           node.defaultLocalTransform,
                                           node.defaultMorphWeights);
                                });
                          if (reader)
                              definition = std::make_shared<const GtsAnimationHierarchy>(std::move(hierarchy));
                      });
                array(model.hierarchyUses,
                      [&](auto& use)
                      {
                          uint32_t index = 0;
                          if (writer)
                              index = static_cast<uint32_t>(std::ranges::find(definitions, use.hierarchy) -
                                                            definitions.begin());
                          fields(index, use.modelNodeIndices);
                          use.hierarchy = definitions.at(index);
                      });

                // Rebuild structural contracts from the same validated definitions used for playback.
                const auto compatibility = [](const GtsAnimationHierarchy& hierarchy)
                {
                    const auto result = makeGtsHierarchyCompatibility(hierarchy);
                    if (!result.succeeded())
                        throw std::runtime_error(result.diagnostics().front().message);
                    return *result.compatibility();
                };
                array(model.skinBindings,
                      [&](auto& skin)
                      {
                          fields(skin.hierarchyUseIndex, skin.binding.name);
                          array(skin.binding.joints,
                                [&](auto& joint)
                                {
                                    fields(joint.nodeIndex, joint.inverseBindMatrix);
                                });
                          if (reader)
                              skin.binding.targetHierarchyCompatibility =
                                  compatibility(*model.hierarchyUses.at(skin.hierarchyUseIndex).hierarchy);
                      });
                array(bundle.animationClips,
                      [&](auto& clip)
                      {
                          uint32_t index = 0;
                          if (writer)
                          {
                              const auto match = std::ranges::find_if(
                                  definitions,
                                  [&](const auto& hierarchy)
                                  {
                                      return isGtsHierarchyCompatible(*hierarchy, clip.targetHierarchyCompatibility);
                                  });
                              index = static_cast<uint32_t>(match - definitions.begin());
                          }
                          fields(index, clip.name, clip.durationSeconds);
                          if (reader)
                              clip.targetHierarchyCompatibility = compatibility(*definitions.at(index));
                          array(clip.tracks,
                                [&](auto& track)
                                {
                                    fields(track.nodeIndex,
                                           track.target,
                                           track.interpolation,
                                           track.timesSeconds,
                                           track.values);
                                });
                      });
            }

            private:
            detail::ByteReader* reader = nullptr;
            detail::ByteWriter* writer = nullptr;

            static void require(bool valid)
            {
                if (!valid)
                    throw std::runtime_error("Invalid animated model field");
            }

            template <class... T> void fields(T&... values)
            {
                (field(values), ...);
            }

            template <class T, class Transfer> void array(std::vector<T>& values, const Transfer& transferElement)
            {
                require(values.size() <= std::numeric_limits<uint32_t>::max());
                auto count = static_cast<uint32_t>(values.size());
                field(count);
                for (uint32_t i = 0; i < count; ++i)
                    transferElement(reader ? values.emplace_back() : values[i]);
            }

            void field(uint32_t& value)
            {
                if (reader)
                    require(reader->readU32(value));
                else
                    writer->writeU32(value);
            }

            void field(uint8_t& value)
            {
                if (reader)
                    require(reader->readU8(value));
                else
                    writer->writeU8(value);
            }

            void field(float& value)
            {
                if (reader)
                    require(reader->readFloat(value));
                else
                    writer->writeFloat(value);
            }

            void field(std::string& value)
            {
                if (reader)
                    require(reader->readString(value));
                else
                    writer->writeString(value);
            }

            void field(bool& value)
            {
                uint8_t flag = value;
                field(flag);
                require(flag <= 1);
                value = flag != 0;
            }

            template <class T>
                requires std::is_enum_v<T>
            void field(T& value)
            {
                auto tag = static_cast<uint8_t>(value);
                field(tag);
                value = static_cast<T>(tag);
            }

            template <class T> void field(std::optional<T>& value)
            {
                bool present = value.has_value();
                field(present);
                if (present)
                    field(reader ? value.emplace() : *value);
            }

            template <class T> void field(std::vector<T>& values)
            {
                array(values,
                      [&](T& value)
                      {
                          field(value);
                      });
            }

            template <class... T> void field(std::variant<T...>& value)
            {
                auto tag = static_cast<uint8_t>(value.index());
                field(tag);
                require(tag < sizeof...(T));
                if (reader)
                {
                    static const std::array<std::variant<T...>, sizeof...(T)> alternatives{T{}...};
                    value = alternatives[tag];
                }
                std::visit(
                    [&](auto& data)
                    {
                        field(data);
                    },
                    value);
            }

            template <glm::length_t N, class T, glm::qualifier Q> void field(glm::vec<N, T, Q>& value)
            {
                for (glm::length_t i = 0; i < N; ++i)
                    field(value[i]);
            }

            void field(glm::quat& q)
            {
                fields(q.x, q.y, q.z, q.w);
            }
            void field(glm::mat4& m)
            {
                fields(m[0], m[1], m[2], m[3]);
            }
            void field(GtsNodeTrs& trs)
            {
                fields(trs.translation, trs.rotation, trs.scale);
            }
            void field(GtsModelImageBinding& image)
            {
                fields(image.imageIndex, image.texCoordSet);
                auto& s = image.sampler;
                fields(s.minFilter, s.magFilter, s.mipmapMode, s.addressU, s.addressV, s.addressW, s.maxAnisotropy);
            }
            void field(GtsModelScalarImageBinding& image)
            {
                fields(image.image, image.channel);
            }
            template <class Key>
                requires requires(Key key) { key.inTangent; }
            void field(Key& key)
            {
                fields(key.inTangent, key.value, key.outTangent);
            }
        };
    } // namespace

    std::vector<uint8_t> serializeAnimatedModel(GtsModelImportBundle bundle, AssetId id)
    {
        validateBundle(bundle);
        std::vector<uint8_t> bytes;
        detail::ByteWriter   writer(bytes);
        const uint32_t       layout = AnimatedModelLayout | (bundle.model->cloth.empty() ? 0u : ClothBindings);
        detail::writeHeader(writer, AnimatedModelVersion, CookedAssetType::Model, id, layout);
        const auto start = writer.position();
        ModelArchive(writer).transfer(bundle, layout);
        const auto end = writer.position();
        detail::writeDependencies(writer, {});
        detail::finalizeHeader(writer, end - start, end, writer.position() - end);
        return bytes;
    }

    std::optional<GtsModelImportBundle> deserializeAnimatedModel(const std::vector<uint8_t>& bytes)
    {
        std::string        error;
        detail::Header     header;
        detail::ByteReader prefix(bytes, 0, bytes.size());
        if (prefix.readU32(header.magic) && prefix.readU16(header.version) && header.version == ModelAssetFormatVersion)
            return std::nullopt;
        std::vector<AssetReference> dependencies;
        if (!detail::readHeader(bytes, CookedAssetType::Model, AnimatedModelVersion, header, &error) ||
            !detail::readDependencies(bytes, header, dependencies, &error))
            throw std::runtime_error(error);
        if ((header.flags & ~ClothBindings) != AnimatedModelLayout)
            throw std::runtime_error("Unsupported animated model layout. Recook the source asset.");
        detail::ByteReader   reader(bytes, header.payloadOffset, header.payloadSize);
        GtsModelImportBundle bundle;
        bundle.model.emplace();
        ModelArchive(reader).transfer(bundle, header.flags);
        if (!reader.consumed() || !dependencies.empty())
            throw std::runtime_error("Unexpected animated model payload or dependencies");
        validateBundle(bundle);
        return bundle;
    }
} // namespace gts::rendering
