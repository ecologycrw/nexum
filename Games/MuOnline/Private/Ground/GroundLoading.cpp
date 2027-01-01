#include "Mu/Ground/GroundLoading.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <iterator>
#include <span>
#include <string_view>
#include <utility>

#include "Mu/CountText.hpp"
#include "Mu/Ground/GroundCells.hpp"
#include "Mu/Ground/GroundLight.hpp"
#include "Mu/Ground/GroundTextures.hpp"
#include "Mu/Ground/GroundVertices.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Render/TextureStack.hpp"
#include "Nexum/Time/MonotonicClock.hpp"

#include "../CacheReading.hpp"

namespace mu::ground {

namespace core = nexum::core;
namespace render = nexum::render;

using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::CellSurface;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GroundPart;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::LightGrid;

namespace {

constexpr nexum::debug::LogCategory kGroundCategory{"ground"};

// The largest files of the grids: the header and, for each cell of the largest grid of the format, the three
// numbers of the ground, the float of a height or the byte of an attribute.
constexpr std::size_t kMostCells =
    std::size_t{nexum::assets::kLargestTileFieldSide} * nexum::assets::kLargestTileFieldSide;
static_assert(nexum::assets::kLargestHeightFieldSide == nexum::assets::kLargestTileFieldSide);
static_assert(nexum::assets::kLargestCellFieldSide == nexum::assets::kLargestTileFieldSide);
constexpr std::size_t kLargestGroundFile = nexum::assets::kTileFieldHeaderSize + (kMostCells * 3);
constexpr std::size_t kLargestHeightFile =
    nexum::assets::kHeightFieldHeaderSize + (kMostCells * sizeof(float));
constexpr std::size_t kLargestAttributeFile = nexum::assets::kCellFieldHeaderSize + kMostCells;
constexpr std::size_t kLargestImageFile =
    nexum::assets::kTextureHeaderSize +
    (std::size_t{kLargestGroundTextureSide} * kLargestGroundTextureSide * sizeof(core::Rgba8));

// How many parts of the ground go to the GPU in one trip (GroundStore::UploadMeshes). It comes from a
// measurement on the computer of the developer, and not from the game: 4 parts together take about as long as
// one alone, so Lorencia is there in less than half of the time; with 8, each trip already takes longer.
constexpr std::size_t kPartsAtOnce = 4;

// A part of the ground as the GPU takes it, and the box around it.
struct ReadPart {
    nexum::gridrpg::WorldBox box;
    std::vector<render::GroundVertex> vertices;
};

// What the worker made of a map, ready for the GPU.
struct ReadGround {
    HeightGrid heights;
    LightGrid light;
    // The choice that the light was made with.
    SlopeLight slopes;
    // The color of each corner, as the light above gives it.
    std::vector<core::Rgba8> colors;
    render::TextureStack textures;
    std::vector<ReadPart> parts;
    // The textures that the cells use and the cache does not have: their paths.
    std::vector<std::string> missingTextures;
};

// The three grids of a map, all of one size.
struct ReadGrids {
    nexum::assets::TileField ground;
    AttributeGrid attributes;
    HeightGrid heights;
};

// The textures of a map, in the order in which its cells name them.
struct ReadTextures {
    render::TextureStack stack;
    std::vector<core::Vec2> steps;
    std::vector<std::string> missing;
};

// A file of a map: what it is, such as "ground grid", and its path in the cache.
struct MapFile {
    std::string_view what;
    std::string path;

    [[nodiscard]] std::string Name() const { return "the " + std::string(what) + " " + path; }
};

// Reads a file of the map and checks it whole. The reasons name the file.
template <typename Parse>
[[nodiscard]] auto ReadFile(const nexum::assets::Vfs& cache, const MapFile& file, std::size_t limit,
                            const Parse& parse) -> decltype(parse(std::span<const std::byte>())) {
    const auto bytes = cache.Read(file.path, limit);
    if (!bytes) {
        return core::MakeError("could not read " + file.Name() + ": " + bytes.error().message);
    }
    auto parsed = parse(std::span<const std::byte>(*bytes));
    if (!parsed) {
        return core::MakeError(file.Name() + " is not valid: " + parsed.error().message);
    }
    return parsed;
}

[[nodiscard]] std::string SizeText(std::uint32_t across, std::uint32_t down) {
    return std::to_string(across) + " x " + std::to_string(down);
}

[[nodiscard]] MapFile GroundFileOf(std::uint32_t folder) {
    return {.what = "ground grid", .path = assets::GroundGridCacheName(folder)};
}

// Every grid of a map has the size of the one of the ground.
[[nodiscard]] core::Result<void> CheckSize(const MapFile& file, GridSize size, std::uint32_t folder,
                                           GridSize ground) {
    if (size != ground) {
        return core::MakeError(file.Name() + " has " + SizeText(size.columns, size.rows) + " cells, and " +
                               GroundFileOf(folder).Name() + " has " + SizeText(ground.columns, ground.rows));
    }
    return {};
}

[[nodiscard]] core::Result<nexum::assets::TileField> ReadGroundGrid(const nexum::assets::Vfs& cache,
                                                                    std::uint32_t folder) {
    const MapFile file = GroundFileOf(folder);
    auto ground = ReadFile(cache, file, kLargestGroundFile, nexum::assets::ParseTileField);
    if (ground && (ground->columns > kLargestMapSide || ground->rows > kLargestMapSide)) {
        return core::MakeError(file.Name() + " has " + SizeText(ground->columns, ground->rows) +
                               " cells, and a map has at most " + SizeText(kLargestMapSide, kLargestMapSide));
    }
    return ground;
}

[[nodiscard]] core::Result<AttributeGrid> ReadAttributes(const nexum::assets::Vfs& cache,
                                                         assets::AttributeGridNumbers map, GridSize ground) {
    const MapFile file{.what = "attribute grid",
                       .path = assets::AttributeGridCacheName(map.folder, map.grid)};
    auto cells = ReadFile(cache, file, kLargestAttributeFile, nexum::assets::ParseCellField);
    if (!cells) {
        return tl::unexpected(cells.error());
    }
    const GridSize size{.columns = cells->columns, .rows = cells->rows};
    if (auto checked = CheckSize(file, size, map.folder, ground); !checked) {
        return tl::unexpected(checked.error());
    }
    return AttributeGrid::FromValues(size.columns, size.rows, std::move(cells->cells));
}

[[nodiscard]] core::Result<HeightGrid> ReadHeights(const nexum::assets::Vfs& cache, std::uint32_t folder,
                                                   const AttributeGrid& attributes) {
    const MapFile file{.what = "height grid",
                       .path =
                           assets::HeightFieldCacheName("World" + std::to_string(folder) + "/TerrainHeight")};
    auto field = ReadFile(cache, file, kLargestHeightFile, nexum::assets::ParseHeightField);
    if (!field) {
        return tl::unexpected(field.error());
    }
    const GridSize size{.columns = field->columns, .rows = field->rows};
    if (auto checked = CheckSize(file, size, folder, attributes.Size()); !checked) {
        return tl::unexpected(checked.error());
    }
    return HeightGrid::FromHeights(attributes, std::move(field->heights), kHeightRules);
}

[[nodiscard]] core::Result<ReadGrids> ReadGridsOf(const nexum::assets::Vfs& cache,
                                                  assets::AttributeGridNumbers map) {
    auto ground = ReadGroundGrid(cache, map.folder);
    if (!ground) {
        return tl::unexpected(ground.error());
    }
    auto attributes = ReadAttributes(cache, map, {.columns = ground->columns, .rows = ground->rows});
    if (!attributes) {
        return tl::unexpected(attributes.error());
    }
    auto heights = ReadHeights(cache, map.folder, *attributes);
    if (!heights) {
        return tl::unexpected(heights.error());
    }
    return ReadGrids{
        .ground = *std::move(ground), .attributes = *std::move(attributes), .heights = *std::move(heights)};
}

// The light of a map, from its image, which has the size of the map also in the original file: one that the
// importer had to enlarge is not the light of this map.
[[nodiscard]] core::Result<LightGrid> ReadLightOf(const nexum::assets::Vfs& cache, std::uint32_t folder,
                                                  const HeightGrid& heights, SlopeLight slopes) {
    const MapFile file{.what = "light", .path = GroundLightCacheName(folder)};
    const auto texture = ReadFile(cache, file, kLargestImageFile, nexum::assets::ParseTexture);
    if (!texture) {
        return tl::unexpected(texture.error());
    }
    auto lights = CornerLightsOf(texture->image, heights.Size());
    if (!lights) {
        return core::MakeError(file.Name() + " is not of this map: " + lights.error().message);
    }
    if (texture->original.width != texture->image.Width() ||
        texture->original.height != texture->image.Height()) {
        return core::MakeError(file.Name() + " is not of this map: its original image has " +
                               SizeText(texture->original.width, texture->original.height) +
                               " pixels, and the map has " +
                               SizeText(heights.Size().columns, heights.Size().rows) + " corners");
    }
    return LightGrid::FromColors(heights, *std::move(lights), SlopeRuleOf(slopes, folder));
}

// The color of each corner, as the GPU takes it.
[[nodiscard]] std::vector<core::Rgba8> ColorsOf(const LightGrid& light) {
    std::vector<core::Rgba8> colors;
    colors.reserve(light.Base().size());
    std::ranges::transform(light.Base(), std::back_inserter(colors), nexum::gridrpg::CornerColor);
    return colors;
}

// The textures that the drawn cells use, in the order of their numbers in the game. In the cells, each number
// becomes the place of the texture in this list, so the GPU gets only the ones that the map uses.
[[nodiscard]] std::vector<std::uint8_t> NumberTexturesAgain(std::span<CellSurface> surfaces) {
    std::array<bool, kGroundTextureCount> isUsed{};
    const auto forEachNumber = [surfaces](const auto& visit) {
        for (CellSurface& surface : surfaces) {
            if (surface.hasGround) {
                visit(surface.baseTexture);
                if (surface.topTexture) {
                    visit(*surface.topTexture);
                }
            }
        }
    };
    // SurfacesOf refused every number that is not of the game.
    forEachNumber([&isUsed](const std::uint8_t& number) { isUsed.at(number) = true; });
    std::vector<std::uint8_t> used;
    std::array<std::uint8_t, kGroundTextureCount> places{};
    for (std::uint8_t number = 0; number < kGroundTextureCount; ++number) {
        if (isUsed.at(number)) {
            places.at(number) = static_cast<std::uint8_t>(used.size());
            used.push_back(number);
        }
    }
    forEachNumber([&places](std::uint8_t& number) { number = places.at(number); });
    return used;
}

// A texture of the ground, which the pile of the textures and the places in it need with sides that are
// powers of 2, as every texture that the importer writes.
[[nodiscard]] core::Result<nexum::assets::Texture> ReadTexture(const nexum::assets::Vfs& cache,
                                                               const std::string& path) {
    const MapFile file{.what = "texture", .path = path};
    auto texture = ReadFile(cache, file, kLargestImageFile, nexum::assets::ParseTexture);
    if (!texture) {
        return texture;
    }
    const std::uint32_t width = texture->image.Width();
    const std::uint32_t height = texture->image.Height();
    if (std::max(width, height) > kLargestGroundTextureSide || !std::has_single_bit(width) ||
        !std::has_single_bit(height)) {
        return core::MakeError(file.Name() + " has " + SizeText(width, height) +
                               " pixels, and each side of a texture of the ground is a power of 2, up to " +
                               std::to_string(kLargestGroundTextureSide));
    }
    return texture;
}

// The textures of these numbers. One that the cache does not have is white, as in the original (the spec,
// section 2), and does not stop the map.
[[nodiscard]] core::Result<ReadTextures> ReadTexturesOf(const nexum::assets::Vfs& cache, std::uint32_t folder,
                                                        std::span<const std::uint8_t> numbers) {
    // An empty image stands for a texture that is missing (TextureStack), and a map without any drawn cell
    // has only that one: a stack is never empty.
    std::vector<core::Image> images(std::max<std::size_t>(numbers.size(), 1));
    std::vector<core::Vec2> steps(numbers.size());
    std::vector<std::string> missing;
    for (std::size_t place = 0; place < numbers.size(); ++place) {
        std::string path = GroundTextureCacheName(folder, numbers[place]);
        if (!cache.Find(path)) {
            missing.push_back(std::move(path));
            continue;
        }
        auto texture = ReadTexture(cache, path);
        if (!texture) {
            return tl::unexpected(texture.error());
        }
        steps[place] = TextureStepOf({.width = texture->original.width, .height = texture->original.height});
        images[place] = std::move(texture->image);
    }
    auto stack = render::TextureStack::Create(images);
    if (!stack) {
        return tl::unexpected(stack.error());
    }
    return ReadTextures{.stack = *std::move(stack), .steps = std::move(steps), .missing = std::move(missing)};
}

[[nodiscard]] std::vector<ReadPart> PartsForGpu(std::span<const GroundPart> parts) {
    std::vector<ReadPart> read;
    read.reserve(parts.size());
    for (const GroundPart& part : parts) {
        read.push_back({.box = part.box, .vertices = VerticesOf(part.corners)});
    }
    return read;
}

// The work of the worker: reads the files of a map, checks them and makes what the GPU takes.
[[nodiscard]] core::Result<ReadGround>
ReadGroundOfCache(const nexum::assets::Vfs& cache, assets::AttributeGridNumbers map, SlopeLight slopes) {
    auto grids = ReadGridsOf(cache, map);
    if (!grids) {
        return tl::unexpected(grids.error());
    }
    auto light = ReadLightOf(cache, map.folder, grids->heights, slopes);
    if (!light) {
        return tl::unexpected(light.error());
    }
    auto surfaces = SurfacesOf({.size = grids->heights.Size(),
                                .lower = grids->ground.lower,
                                .upper = grids->ground.upper,
                                .blend = grids->ground.blend},
                               grids->attributes);
    if (!surfaces) {
        return core::MakeError(GroundFileOf(map.folder).Name() +
                               " cannot be drawn: " + surfaces.error().message);
    }
    auto textures = ReadTexturesOf(cache, map.folder, NumberTexturesAgain(*surfaces));
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    const auto parts = nexum::gridrpg::MakeGroundParts(
        grids->heights,
        {.surfaces = *surfaces, .topAlphas = grids->ground.blend, .textureSteps = textures->steps});
    if (!parts) {
        return tl::unexpected(parts.error());
    }
    std::vector<core::Rgba8> colors = ColorsOf(*light);
    return ReadGround{.heights = std::move(grids->heights),
                      .light = *std::move(light),
                      .slopes = slopes,
                      .colors = std::move(colors),
                      .textures = std::move(textures->stack),
                      .parts = PartsForGpu(*parts),
                      .missingTextures = std::move(textures->missing)};
}

[[nodiscard]] std::string NameOfMap(assets::AttributeGridNumbers map) {
    return "the ground of world" + std::to_string(map.folder);
}

[[nodiscard]] std::string MissingText(std::span<const std::string> missing) {
    std::string text;
    for (const std::string& path : missing) {
        text += (text.empty() ? "" : ", ") + path;
    }
    return text;
}

} // namespace

// A map on its way to the GPU, or already there. What was sent goes when it goes, however far it got.
struct GroundLoading::Loading {
    AskedGround asked;
    render::GroundStore& store;
    // The choice that the light has to have. The worker may have begun with another one.
    SlopeLight slopes;
    // What the worker made, only while it is being sent.
    std::optional<ReadGround> read{};
    // What was sent so far, in this order: the textures, the light and the parts. An empty handle refers to
    // nothing.
    render::GroundTexturesHandle textures{};
    render::GroundLightHandle light{};
    std::vector<GroundPartOnGpu> parts{};

    Loading(assets::AttributeGridNumbers map, AskedGroundState state, render::GroundStore& grounds,
            SlopeLight choice)
        : asked{.state = state, .map = map, .ground = {}, .refusal = {}}, store(grounds), slopes(choice) {}
    Loading(const Loading&) = delete;
    Loading& operator=(const Loading&) = delete;
    Loading(Loading&&) = delete;
    Loading& operator=(Loading&&) = delete;
    ~Loading() { ReleaseSent(); }

    void ReleaseSent() noexcept {
        for (const GroundPartOnGpu& part : parts) {
            store.Release(part.mesh);
        }
        parts.clear();
        store.Release(std::exchange(textures, {}));
        store.Release(std::exchange(light, {}));
    }

    void Refuse(std::string reason, nexum::debug::Logger& log) {
        ReleaseSent();
        read.reset();
        asked.ground.reset();
        log.Warning(kGroundCategory, NameOfMap(asked.map) + " is not drawn: " + reason);
        asked.refusal = std::move(reason);
        asked.state = AskedGroundState::Refused;
    }

    // Takes what the worker made, on the main thread.
    void Receive(core::Result<ReadGround> made, nexum::debug::Logger& log) {
        if (!made) {
            Refuse(std::move(made.error().message), log);
            return;
        }
        if (!made->missingTextures.empty()) {
            log.Warning(kGroundCategory, NameOfMap(asked.map) + " has " +
                                             Counted(made->missingTextures.size(), "texture", "textures") +
                                             " that the cache does not have, drawn white: " +
                                             MissingText(made->missingTextures));
        }
        parts.reserve(made->parts.size());
        read.emplace(*std::move(made));
        asked.state = AskedGroundState::Sending;
        if (read->slopes != slopes) {
            UseSlopes(slopes, log);
        }
    }

    // Has the light of this choice, in what the worker made or in the ground that is there, and on the GPU
    // when the light is already there.
    void UseSlopes(SlopeLight choice, nexum::debug::Logger& log) {
        slopes = choice;
        const auto change = [this, choice](const HeightGrid& heights, LightGrid& grid) {
            grid.UseSlopes(heights, SlopeRuleOf(choice, asked.map.folder));
            return ColorsOf(grid);
        };
        std::vector<core::Rgba8> colors;
        if (read) {
            read->slopes = choice;
            read->colors = change(read->heights, read->light);
            colors = read->colors;
        } else if (asked.ground) {
            colors = change(asked.ground->heights, asked.ground->light);
        }
        if (light == render::GroundLightHandle{}) {
            return;
        }
        if (const auto changed = store.ChangeLight(light, colors); !changed) {
            Refuse("could not send its new light to the GPU: " + changed.error().message, log);
        }
    }

    [[nodiscard]] bool IsAllSent(const ReadGround& made) const noexcept {
        return textures != render::GroundTexturesHandle{} && light != render::GroundLightHandle{} &&
               parts.size() == made.parts.size();
    }

    // Makes the next trip to the GPU.
    [[nodiscard]] core::Result<void> SendNext(const ReadGround& made) {
        if (textures == render::GroundTexturesHandle{}) {
            const auto sent = store.UploadTextures(made.textures);
            if (!sent) {
                return core::MakeError("could not send its textures to the GPU: " + sent.error().message);
            }
            textures = *sent;
            return {};
        }
        if (light == render::GroundLightHandle{}) {
            const GridSize size = made.heights.Size();
            const auto sent = store.UploadLight({.columns = size.columns, .rows = size.rows}, made.colors);
            if (!sent) {
                return core::MakeError("could not send its light to the GPU: " + sent.error().message);
            }
            light = *sent;
            return {};
        }
        return SendParts(made.parts);
    }

    // Sends the next ones of these parts, up to kPartsAtOnce of them.
    [[nodiscard]] core::Result<void> SendParts(std::span<const ReadPart> all) {
        const std::size_t first = parts.size();
        const std::span<const ReadPart> next = all.subspan(first, std::min(all.size() - first, kPartsAtOnce));
        std::vector<std::span<const render::GroundVertex>> vertices;
        vertices.reserve(next.size());
        for (const ReadPart& part : next) {
            vertices.emplace_back(part.vertices);
        }
        const auto sent = store.UploadMeshes(vertices);
        if (!sent) {
            return core::MakeError("could not send its parts " + std::to_string(first + 1) + " to " +
                                   std::to_string(first + next.size()) + ", of " +
                                   std::to_string(all.size()) + ", to the GPU: " + sent.error().message);
        }
        for (std::size_t place = 0; place < next.size(); ++place) {
            parts.push_back({.box = next[place].box, .mesh = (*sent)[place]});
        }
        return {};
    }

    // Everything was sent: the ground is there.
    void Finish(ReadGround& made, nexum::debug::Logger& log) {
        const std::uint32_t textureCount = made.textures.LayerCount();
        asked.ground = LoadedGround{.heights = std::move(made.heights),
                                    .light = std::move(made.light),
                                    .parts = parts,
                                    .textures = textures,
                                    .lightOnGpu = light};
        read.reset();
        asked.state = AskedGroundState::Ready;
        log.Info(kGroundCategory, NameOfMap(asked.map) + " is on the GPU, with " +
                                      Counted(parts.size(), "part", "parts") + " and " +
                                      Counted(textureCount, "texture", "textures"));
    }
};

GroundLoading::GroundLoading(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache,
                             render::GroundStore& store, nexum::debug::Logger& log, Clock clock)
    : m_jobs(&jobs), m_cache(cache), m_store(&store), m_log(&log), m_clock(std::move(clock)),
      m_loading(std::make_shared<Loading>(assets::AttributeGridNumbers{}, AskedGroundState::None, *m_store,
                                          m_slopes)) {
    if (!m_clock) {
        m_clock = [monotonic = nexum::time::MonotonicClock()] { return monotonic.Elapsed(); };
    }
}

GroundLoading::~GroundLoading() = default;

const AskedGround& GroundLoading::Asked() const noexcept {
    return m_loading->asked;
}

void GroundLoading::UseSlopes(SlopeLight choice) {
    if (choice != m_slopes) {
        m_slopes = choice;
        m_loading->UseSlopes(choice, *m_log);
    }
}

void GroundLoading::Open(assets::AttributeGridNumbers map) {
    const AskedGroundState state = Asked().state;
    const bool isThere = state != AskedGroundState::None && state != AskedGroundState::Refused;
    if (isThere && Asked().map == map) {
        return;
    }
    // The map before goes here, from the GPU too, and the job that may still be reading it has nobody
    // waiting.
    m_loading = std::make_shared<Loading>(map, AskedGroundState::Reading, *m_store, m_slopes);
    if (m_cache == nullptr) {
        m_loading->Refuse("no cache is open", *m_log);
        return;
    }
    if (const auto special = SpecialGroundOf(map.folder)) {
        m_loading->Refuse(
            "this map has a special ground, which is not drawn in 3D yet: " + std::string(*special), *m_log);
        return;
    }
    auto submitted = m_jobs->Submit(std::make_unique<CacheReading<Loading, ReadGround>>(
        *m_cache, m_loading,
        [map, slopes = m_slopes](const nexum::assets::Vfs& cache) {
            return ReadGroundOfCache(cache, map, slopes);
        },
        [log = m_log](Loading& loading, core::Result<ReadGround> made) {
            loading.Receive(std::move(made), *log);
        }));
    if (!submitted) {
        m_loading->Refuse("could not start reading it: " + submitted.error().message, *m_log);
    }
}

void GroundLoading::Step(nexum::time::Seconds budget) {
    Loading& loading = *m_loading;
    if (!loading.read) {
        return;
    }
    ReadGround& made = *loading.read;
    const nexum::time::Seconds start = m_clock();
    do {
        if (auto sent = loading.SendNext(made); !sent) {
            loading.Refuse(std::move(sent.error().message), *m_log);
            return;
        }
    } while (!loading.IsAllSent(made) && m_clock() - start < budget);
    if (loading.IsAllSent(made)) {
        loading.Finish(made, *m_log);
    }
}

} // namespace mu::ground
