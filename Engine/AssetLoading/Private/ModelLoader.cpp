#include "Nexum/AssetLoading/ModelLoader.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Time/MonotonicClock.hpp"

namespace nexum::asset_loading {

namespace {

constexpr core::Rgba8 kMagenta{.r = 255, .g = 0, .b = 255, .a = 255};
constexpr core::Rgba8 kBlack{.r = 0, .g = 0, .b = 0, .a = 255};

// A texture that a material found, read and checked.
struct ReadTexture {
    core::Image image;
    bool hasAlpha = false;
    bool hasHoles = false;
};

// The texture of a material, as the worker left it.
struct ReadMaterial {
    // The place of the texture in ReadFiles::textures, or nothing for the checkerboard.
    std::optional<std::size_t> texture;
    std::string found;
    std::vector<std::string> tried;
};

// What the worker read and checked, ready for the GPU.
struct ReadFiles {
    assets::Model model;
    // The vertices of each mesh, as the GPU takes them.
    std::vector<std::vector<render::MeshVertex>> vertices;
    std::vector<ReadMaterial> materials;
    // Each texture found, once.
    std::vector<ReadTexture> textures;
};

[[nodiscard]] std::vector<render::MeshVertex> VerticesOf(const assets::ModelMesh& mesh) {
    std::vector<render::MeshVertex> vertices;
    vertices.reserve(mesh.vertices.size());
    for (const assets::ModelVertex& vertex : mesh.vertices) {
        vertices.push_back(render::MeshVertex{.position = vertex.position,
                                              .normal = vertex.normal,
                                              .uv = vertex.uv,
                                              .positionBone = vertex.positionBone,
                                              .normalBone = vertex.normalBone});
    }
    return vertices;
}

// Finds the texture of a material: the first of its names that the VFS has. Reads and checks it, unless an
// earlier material already did.
[[nodiscard]] core::Result<void> ReadMaterialTexture(const assets::Vfs& vfs, const ModelRequest& request,
                                                     const assets::ModelMaterial& material,
                                                     std::vector<std::string>& foundNames, ReadFiles& files,
                                                     ReadMaterial& read) {
    if (request.textureNames) {
        read.tried = request.textureNames(material.texture);
    }
    const auto name = std::ranges::find_if(
        read.tried, [&vfs](const std::string& tried) { return vfs.Find(tried).has_value(); });
    if (name == read.tried.end()) {
        return {};
    }
    read.found = *name;
    if (const auto known = std::ranges::find(foundNames, read.found); known != foundNames.end()) {
        read.texture = static_cast<std::size_t>(std::distance(foundNames.begin(), known));
        return {};
    }
    auto bytes = vfs.Read(read.found, assets::kLargestTextureFile);
    if (!bytes) {
        return core::MakeError("could not read the texture " + read.found + ": " + bytes.error().message);
    }
    auto texture = assets::ParseTexture(*bytes);
    if (!texture) {
        return core::MakeError("the texture " + read.found + " is not valid: " + texture.error().message);
    }
    foundNames.push_back(read.found);
    files.textures.push_back(ReadTexture{
        .image = std::move(texture->image), .hasAlpha = texture->hasAlpha, .hasHoles = texture->hasHoles});
    read.texture = files.textures.size() - 1;
    return {};
}

// The work of the worker: reads and checks the model, then the textures of its materials.
[[nodiscard]] core::Result<ReadFiles> ReadModelFiles(const assets::Vfs& vfs, const ModelRequest& request) {
    auto bytes = vfs.Read(request.model, kLargestModelFile);
    if (!bytes) {
        return core::MakeError("could not read the model " + request.model + ": " + bytes.error().message);
    }
    auto model = assets::ParseModel(*bytes);
    if (!model) {
        return core::MakeError("the model " + request.model + " is not valid: " + model.error().message);
    }
    bytes->clear();
    bytes->shrink_to_fit();

    ReadFiles files;
    files.vertices.reserve(model->meshes.size());
    for (const assets::ModelMesh& mesh : model->meshes) {
        files.vertices.push_back(VerticesOf(mesh));
    }
    files.materials.resize(model->materials.size());
    std::vector<std::string> foundNames;
    for (std::size_t index = 0; index < model->materials.size(); ++index) {
        if (auto read = ReadMaterialTexture(vfs, request, model->materials[index], foundNames, files,
                                            files.materials[index]);
            !read) {
            return tl::unexpected(read.error());
        }
    }
    files.model = std::move(*model);
    return files;
}

// Where the result of the worker goes. The loader and the job share it, so a loader destroyed before its job
// completes leaves the result to nobody, and nothing points to a loader that is gone.
struct Mailbox {
    std::optional<core::Result<ReadFiles>> result;
};

class ReadJob final : public jobs::Job {
public:
    ReadJob(const assets::Vfs& vfs, ModelRequest request, std::shared_ptr<Mailbox> mailbox)
        : m_vfs(vfs), m_request(std::move(request)), m_mailbox(std::move(mailbox)) {}

    void Run() override { m_result = ReadModelFiles(m_vfs, m_request); }

    void Complete() override { m_mailbox->result = std::move(m_result); }

private:
    const assets::Vfs& m_vfs;
    ModelRequest m_request;
    std::shared_ptr<Mailbox> m_mailbox;
    core::Result<ReadFiles> m_result = core::MakeError("the reading of the model did not run");
};

} // namespace

core::Image MissingTextureImage() {
    core::Image image(kMissingTextureSide, kMissingTextureSide, kBlack);
    for (std::uint32_t y = 0; y < kMissingTextureSide; ++y) {
        for (std::uint32_t x = 0; x < kMissingTextureSide; ++x) {
            if ((((x / kMissingTextureSquare) + (y / kMissingTextureSquare)) % 2) == 0) {
                image.At(x, y) = kMagenta;
            }
        }
    }
    return image;
}

struct ModelLoader::Inner {
    jobs::JobSystem& jobs;
    const assets::Vfs& vfs;
    render::MeshStore& meshes;
    render::TextureStore& textures;

    LoadState state = LoadState::Idle;
    std::shared_ptr<Mailbox> mailbox{};
    std::optional<render::TextureHandle> missing{};

    // The model being sent, and what is left of it: the textures first, then the meshes that have something
    // to draw, by their place in the model.
    ReadFiles files{};
    LoadedModel loaded{};
    std::vector<std::size_t> meshesToSend{};
    std::size_t nextTexture = 0;
    std::size_t nextMesh = 0;
    std::optional<core::Error> failure{};

    // Takes what the worker read, and lists what is to be sent.
    void Receive(ReadFiles read) {
        files = std::move(read);
        loaded.meshes.assign(files.vertices.size(), render::MeshHandle{});
        loaded.textures.reserve(files.textures.size());
        meshesToSend.clear();
        for (std::size_t index = 0; index < files.vertices.size(); ++index) {
            if (!files.vertices[index].empty() && !files.model.meshes[index].indices.empty()) {
                meshesToSend.push_back(index);
            }
        }
        nextTexture = 0;
        nextMesh = 0;
    }

    // Releases what was sent of the model being loaded, and forgets the rest.
    void Abandon(ModelLoader& loader) noexcept {
        loader.Release(loaded);
        loaded = LoadedModel{};
        files = ReadFiles{};
        meshesToSend.clear();
        nextTexture = 0;
        nextMesh = 0;
    }

    [[nodiscard]] bool NeedsMissing() const noexcept {
        return std::ranges::any_of(
            files.materials, [](const ReadMaterial& material) { return !material.texture.has_value(); });
    }

    [[nodiscard]] bool AllSent() const noexcept {
        return nextTexture == files.textures.size() && nextMesh == meshesToSend.size() &&
               (missing.has_value() || !NeedsMissing());
    }

    // Sends one thing to the GPU: the checkerboard, when a material needs it and the loader has none yet;
    // then a texture; then a mesh.
    [[nodiscard]] core::Result<void> SendOne() {
        if (!missing && NeedsMissing()) {
            auto sent = textures.Upload(MissingTextureImage());
            if (!sent) {
                return core::MakeError("could not send the texture of a missing texture to the GPU: " +
                                       sent.error().message);
            }
            missing = *sent;
            return {};
        }
        if (nextTexture < files.textures.size()) {
            ReadTexture& texture = files.textures[nextTexture];
            auto sent = textures.Upload(texture.image);
            if (!sent) {
                return core::MakeError("could not send the texture " + NameOfTexture(nextTexture) +
                                       " to the GPU: " + sent.error().message);
            }
            loaded.textures.push_back(*sent);
            texture.image = core::Image{};
            ++nextTexture;
            return {};
        }
        const std::size_t index = meshesToSend[nextMesh];
        auto sent = meshes.Upload(files.vertices[index], files.model.meshes[index].indices);
        if (!sent) {
            return core::MakeError("could not send mesh " + std::to_string(index) + " of the model " +
                                   loaded.name + " to the GPU: " + sent.error().message);
        }
        loaded.meshes[index] = *sent;
        files.vertices[index] = {};
        ++nextMesh;
        return {};
    }

    // The name of the texture at `index` of ReadFiles::textures: the name the first material that uses it
    // found.
    [[nodiscard]] std::string NameOfTexture(std::size_t index) const {
        const auto material =
            std::ranges::find(files.materials, std::optional<std::size_t>(index), &ReadMaterial::texture);
        return material == files.materials.end() ? std::string() : material->found;
    }

    // Hands over the model, once everything was sent.
    void Finish() {
        loaded.materials.reserve(files.materials.size());
        for (ReadMaterial& read : files.materials) {
            MaterialTexture material{.texture = {},
                                     .found = std::move(read.found),
                                     .tried = std::move(read.tried),
                                     .hasAlpha = false,
                                     .hasHoles = false};
            if (read.texture) {
                const ReadTexture& texture = files.textures[*read.texture];
                material.texture = loaded.textures[*read.texture];
                material.hasAlpha = texture.hasAlpha;
                material.hasHoles = texture.hasHoles;
            } else {
                material.texture = *missing;
            }
            loaded.materials.push_back(std::move(material));
        }
        loaded.model = std::move(files.model);
        files = ReadFiles{};
        meshesToSend.clear();
        nextTexture = 0;
        nextMesh = 0;
    }
};

ModelLoader::ModelLoader(jobs::JobSystem& jobs, const assets::Vfs& vfs, render::MeshStore& meshes,
                         render::TextureStore& textures)
    : m_inner(
          std::make_unique<Inner>(Inner{.jobs = jobs, .vfs = vfs, .meshes = meshes, .textures = textures})) {}

ModelLoader::~ModelLoader() {
    m_inner->Abandon(*this);
    if (m_inner->missing) {
        m_inner->textures.Release(*m_inner->missing);
    }
}

core::Result<void> ModelLoader::Start(ModelRequest request) {
    if (m_inner->state != LoadState::Idle) {
        return core::MakeError(m_inner->state == LoadState::Done
                                   ? "the loader has a model that was not taken yet"
                                   : "the loader is already loading the model " + m_inner->loaded.name);
    }
    auto mailbox = std::make_shared<Mailbox>();
    std::string name = request.model;
    if (auto submitted =
            m_inner->jobs.Submit(std::make_unique<ReadJob>(m_inner->vfs, std::move(request), mailbox));
        !submitted) {
        return core::MakeError("could not start loading the model " + name + ": " +
                               submitted.error().message);
    }
    m_inner->mailbox = std::move(mailbox);
    m_inner->loaded = LoadedModel{};
    m_inner->loaded.name = std::move(name);
    m_inner->failure.reset();
    m_inner->state = LoadState::Reading;
    return {};
}

LoadState ModelLoader::Step(time::Seconds budget) {
    Inner& inner = *m_inner;
    if (inner.state == LoadState::Reading) {
        if (!inner.mailbox->result) {
            return inner.state;
        }
        core::Result<ReadFiles> read = std::move(*inner.mailbox->result);
        inner.mailbox.reset();
        if (!read) {
            inner.failure = read.error();
            inner.state = LoadState::Done;
            return inner.state;
        }
        inner.Receive(std::move(*read));
        inner.state = LoadState::Sending;
    }
    if (inner.state != LoadState::Sending) {
        return inner.state;
    }
    const time::MonotonicClock clock;
    while (!inner.AllSent()) {
        if (auto sent = inner.SendOne(); !sent) {
            inner.failure = sent.error();
            inner.Abandon(*this);
            inner.state = LoadState::Done;
            return inner.state;
        }
        if (clock.Elapsed() >= budget) {
            break;
        }
    }
    if (inner.AllSent()) {
        inner.Finish();
        inner.state = LoadState::Done;
    }
    return inner.state;
}

LoadState ModelLoader::State() const noexcept {
    return m_inner->state;
}

core::Result<LoadedModel> ModelLoader::Take() {
    Inner& inner = *m_inner;
    if (inner.state != LoadState::Done) {
        return core::MakeError("the loader has no model to give: it is not done");
    }
    inner.state = LoadState::Idle;
    if (inner.failure) {
        core::Error failure = std::move(*inner.failure);
        inner.failure.reset();
        inner.loaded = LoadedModel{};
        return tl::unexpected(std::move(failure));
    }
    return std::exchange(inner.loaded, LoadedModel{});
}

void ModelLoader::Release(LoadedModel& model) noexcept {
    for (const render::MeshHandle mesh : model.meshes) {
        if (mesh != render::MeshHandle{}) {
            m_inner->meshes.Release(mesh);
        }
    }
    for (const render::TextureHandle texture : model.textures) {
        m_inner->textures.Release(texture);
    }
    model.meshes.clear();
    model.textures.clear();
    model.materials.clear();
}

std::optional<render::TextureHandle> ModelLoader::MissingTexture() const noexcept {
    return m_inner->missing;
}

} // namespace nexum::asset_loading
