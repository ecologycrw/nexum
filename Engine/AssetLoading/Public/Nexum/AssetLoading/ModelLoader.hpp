#pragma once

// The loading of a model of the cache in two phases (III.6 and IV.4 of the reference spec; the plan of slice
// 4, "A carga"). A worker reads the model and the textures of its materials through the VFS and checks them;
// then the main thread sends them to the GPU, one texture or one mesh at a time, until the budget of time of
// the frame is spent, and leaves the rest for the next frame. No frame waits for the disk (INV-06).
//
// Today a loader loads one model at a time, and the model stays until it is released. The groups of life
// (global, per map and per scene) and the counting of references by handle arrive with the maps (III.6).

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace nexum::asset_loading {

// The largest file of a model that the loading reads, in bytes: the same limit as the export of the importer.
inline constexpr std::size_t kLargestModelFile = std::size_t{1024} * 1024 * 1024;

// The time of a frame for sending what was read to the GPU.
inline constexpr time::Seconds kSendingBudget{0.002};

// The checkerboard that stands for a texture that is not in the cache: magenta and black squares of
// kMissingTextureSquare pixels, kMissingTextureSide pixels on each side, the top-left square magenta.
inline constexpr std::uint32_t kMissingTextureSide = 64;
inline constexpr std::uint32_t kMissingTextureSquare = 8;
[[nodiscard]] core::Image MissingTextureImage();

// The names in the VFS to try, in this order, for the texture of a material, as the model names it. The game
// knows how its textures are named in the cache; the loading only tries the names. It runs on a worker, so it
// must only read what does not change while the model loads.
using TextureNames = std::function<std::vector<std::string>(std::string_view texture)>;

struct ModelRequest {
    // The name of the model in the VFS.
    std::string model;
    // Without it, no texture is looked for, and every material gets the checkerboard.
    TextureNames textureNames;
};

// The texture of one material.
struct MaterialTexture {
    // The texture on the GPU, or the checkerboard of the loader when no name was found.
    render::TextureHandle texture;
    // The name in the VFS where the texture was found; empty when none of the names was.
    std::string found;
    // The names tried, in order, for the log when none was found.
    std::vector<std::string> tried;
    // What the file of the texture says (Nexum/Assets/Texture.hpp); false for the checkerboard.
    bool hasAlpha = false;
    bool hasHoles = false;
};

// A model with its meshes and its textures on the GPU.
struct LoadedModel {
    // The name of the model in the VFS.
    std::string name;
    // The model as its file gives it; the vertices and the indices of its meshes stay on the CPU too.
    assets::Model model;
    // One for each mesh of the model, in its order. A mesh without vertices or without triangles has nothing
    // to draw: it keeps the empty handle, which refers to nothing, and is not sent.
    std::vector<render::MeshHandle> meshes;
    // One for each material of the model, in its order.
    std::vector<MaterialTexture> materials;
    // Each texture sent for the model, once, even when materials share it. The checkerboard belongs to the
    // loader, not to the model.
    std::vector<render::TextureHandle> textures;
};

enum class LoadState : std::uint8_t {
    // No model is loading, and none waits to be taken.
    Idle,
    // A worker reads and checks the files.
    Reading,
    // The main thread sends what was read to the GPU, a little in each frame.
    Sending,
    // The model, or the reason it could not be loaded, waits for Take.
    Done,
};

class ModelLoader {
public:
    // The job system, the VFS and the stores must outlive the loader. The job system must stop before the VFS
    // is destroyed, because a worker may still be reading it.
    ModelLoader(jobs::JobSystem& jobs, const assets::Vfs& vfs, render::MeshStore& meshes,
                render::TextureStore& textures);
    ModelLoader(const ModelLoader&) = delete;
    ModelLoader& operator=(const ModelLoader&) = delete;
    ModelLoader(ModelLoader&&) = delete;
    ModelLoader& operator=(ModelLoader&&) = delete;
    // Releases the checkerboard, and what was already sent of a model that was never taken.
    ~ModelLoader();

    // Gives the reading of the model to a worker. Refuses, with the reason: a loader that is not Idle, and a
    // job system that refuses the job.
    [[nodiscard]] core::Result<void> Start(ModelRequest request);

    // Moves the loading on, on the main thread, once per frame, after JobSystem::Poll. Once the worker has
    // read the files, sends them to the GPU, one texture or one mesh at a time: at least one, and then more
    // while the time of the call stays below `budget`. Never waits for the worker. Gives the state after the
    // call.
    LoadState Step(time::Seconds budget = kSendingBudget);

    [[nodiscard]] LoadState State() const noexcept;

    // When Done, gives the model, or the reason it could not be loaded, and the loader is Idle again. The
    // reasons name the file: a model or a texture that is not valid, a file that cannot be read, and the GPU
    // refusing a mesh or a texture. What was already sent of a model that failed is released. Before Done,
    // refuses.
    [[nodiscard]] core::Result<LoadedModel> Take();

    // Releases the meshes and the textures of a model taken from this loader, and empties its handles.
    void Release(LoadedModel& model) noexcept;

    // The checkerboard on the GPU, once a model needed it; nothing before.
    [[nodiscard]] std::optional<render::TextureHandle> MissingTexture() const noexcept;

private:
    struct Inner;
    std::unique_ptr<Inner> m_inner;
};

} // namespace nexum::asset_loading
