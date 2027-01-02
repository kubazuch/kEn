#pragma once

/**
 * @file model.hpp
 * @brief Multi-mesh 3D model loaded from a file via Assimp.
 * @ingroup ken
 */

#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <kEn/core/core.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/renderer/texture.hpp>
#include <kEn/scene/assets/mesh.hpp>

// NOLINTBEGIN(readability-identifier-naming)
struct aiNode;
struct aiScene;
// NOLINTEND(readability-identifier-naming)

namespace kEn {

class Device;
class SceneRenderer;

/**
 * @brief A collection of @ref Mesh objects loaded from a single asset file.
 *
 * Models are loaded via Assimp and split at construction into two ordered
 * vectors: @ref opaque_meshes_ for fully opaque surfaces and
 * @ref transparent_meshes_ for surfaces that carry an opacity map.  Opaque
 * meshes are rendered before transparent ones; proper back-to-front depth
 * sorting of transparent meshes is not yet implemented (see MESH-08).
 *
 * Tangent space is sourced from the file when present.  When the file does
 * not embed tangents, MikkTSpace is run as a fallback.
 *
 * Use the @ref load factory to share a single @c Model instance across
 * multiple consumers.  The per-path cache is keyed on the path passed to
 * @ref load, so the same relative path always returns the same object.
 *
 * @note Copy and move are deleted; models are always shared via
 *       @c std::shared_ptr.
 */
class Model {
 public:
  /**
   * @brief Load and process an asset file synchronously.
   *
   * Resolves @p path relative to @ref kModelPath in Device::files(), imports the scene through
   * Assimp, generates MikkTSpace tangents for any mesh that lacks embedded
   * tangents, and uploads all geometry to immutable GPU buffers.
   *
   * @param device    Device that creates the buffers and textures; must outlive the model.
   * @param path      Path relative to @c models/ in Device::files().
   * @param sampler   Sampler description forwarded to each texture load.
   * @param flip_uvs  Pass @c true for assets whose UVs are vertically flipped
   *                  (e.g. OBJ files exported from certain tools).
   * @throws std::runtime_error if Assimp cannot open or parse the file.
   */
  explicit Model(Device& device, const std::filesystem::path& path, const SamplerDesc& sampler = {},
                 bool flip_uvs = false);

  /** @brief Loads the model on the device of the current Application. */
  explicit Model(const std::filesystem::path& path, const SamplerDesc& sampler = {}, bool flip_uvs = false);

  DELETE_COPY_MOVE(Model);

  /**
   * @brief Draw all opaque meshes followed by all transparent meshes.
   *
   * @param renderer   Renderer whose frame the model is drawn in.
   * @param shader     The active shader program.
   * @param transform  World transform of this model.
   */
  void submit(SceneRenderer& renderer, Shader& shader, const Transform& transform) const;

  /** @brief Draws the model with Renderer::default_instance(). */
  KEN_DEPRECATED("use submit() with a SceneRenderer")
  void render(Shader& shader, const Transform& transform) const;

  /**
   * @brief Return a read-only view of the opaque mesh list.
   *
   * The span is valid as long as this @c Model is alive and unmodified.
   */
  [[nodiscard]] std::span<const Mesh> opaque_meshes() const noexcept;
  [[nodiscard]] std::span<Mesh> opaque_meshes() noexcept;

  /**
   * @brief Return a read-only view of the transparent mesh list.
   *
   * The span is valid as long as this @c Model is alive and unmodified.
   */
  [[nodiscard]] std::span<const Mesh> transparent_meshes() const noexcept;
  [[nodiscard]] std::span<Mesh> transparent_meshes() noexcept;

  /**
   * @brief Return a cached @c Model, loading it on first access.
   *
   * Looks up @p path in the @ref ModelCache of the current Application.  On a cache miss the model is
   * constructed and inserted before being returned.  A failed construction
   * does not pollute the cache.
   *
   * @param path      Path relative to @c models/ in Device::files().
   * @param sampler   Sampler description forwarded on a cache miss.
   * @param flip_uvs  UV-flip flag forwarded on a cache miss.
   * @return Shared ownership of the loaded model.
   * @throws std::runtime_error (forwarded from the constructor) on load failure.
   */
  static std::shared_ptr<Model> load(const std::filesystem::path& path, const SamplerDesc& sampler = {},
                                     bool flip_uvs = false);

  /** @brief Directory of the models; found through Device::files(), not from the working directory. */
  static constexpr std::string_view kModelPath = "assets/models";

 private:
  void load_model(Device& device, const std::filesystem::path& path, const SamplerDesc& sampler, bool flip_uvs);
  /** @brief Adds the meshes of @p node; @p materials has an entry for each one of the scene, null until it is used. */
  void process_node(Device& device, aiNode* node, const aiScene* scene, const SamplerDesc& sampler,
                    const std::filesystem::path& directory, std::span<std::shared_ptr<Material>> materials);

  std::vector<Mesh> opaque_meshes_;
  std::vector<Mesh> transparent_meshes_;
};

/**
 * @brief Loads models and keeps them, keyed by path.
 *
 * The one behind @ref Model::load() is a service of the Application. Must be destroyed before the Device it loads to.
 */
// TODO(kuzu): move towards central asset manager
class ModelCache final {
 public:
  /** @brief Creates an empty cache that loads models to @p device. */
  explicit ModelCache(Device& device) : device_(&device) {}
  ~ModelCache() = default;
  DELETE_COPY_MOVE(ModelCache);

  /** @brief Returns the cached model or loads it; see @ref Model::load(). */
  std::shared_ptr<Model> load(const std::filesystem::path& path, const SamplerDesc& sampler, bool flip_uvs);

 private:
  Device* device_;
  std::unordered_map<std::filesystem::path, std::shared_ptr<Model>> models_;
};

}  // namespace kEn
