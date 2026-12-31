#pragma once

// The ground of a map of the tests, from its cells to the picture of the GPU: the choices of the MU for each
// cell, the parts of the kit, the ones that the camera of the MU sees, and the drawing of the engine. The
// maps, the textures and the light are made in the tests (INV-17).

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "GpuOfTests.hpp"
#include "GroundOfTests.hpp"
#include "Mu/Ground/CameraTarget.hpp"
#include "Mu/Ground/GroundCells.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundVertices.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStack.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace ground_of_tests {

// As wide for its height as the window of the examples, 1280 x 768, and small, for the detectors of memory.
inline constexpr nexum::gridrpg::ImageSize kPicture{.width = 320, .height = 192};

template <typename T>
[[nodiscard]] T Taken(nexum::core::Result<T> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return *std::move(result);
}

// The camera of the game for someone in the middle of a cell.
[[nodiscard]] inline nexum::gridrpg::AerialCamera CameraOver(const nexum::gridrpg::HeightGrid& heights,
                                                             nexum::gridrpg::GridCell cell, double distance) {
    return {mu::ground::kCameraRules, mu::ground::CameraTargetAt(heights, MiddleOf(cell)), distance};
}

// The point of level ground that a place of the picture shows: where its line of sight goes through this
// height. None where the ground is farther than the drawing goes, or above the place.
[[nodiscard]] inline std::optional<nexum::core::DVec3>
LevelPointAt(const nexum::gridrpg::AerialCamera& camera, nexum::core::Vec2 place, double height) {
    const nexum::core::DVec3 eye = camera.Eye();
    const auto end = camera.PointSeenAt(place, kPicture, mu::ground::kCameraRules.farDistance);
    if (!end || end->z >= height) {
        return std::nullopt;
    }
    return eye + ((*end - eye) * ((eye.z - height) / (eye.z - end->z)));
}

// A map in the stores of the GPU, as the opening of one will leave it: the parts and their boxes, the
// textures and the light.
class MapOnGpu {
public:
    // The textures of the map by their numbers, and the light of each corner, row by row from y = 0. The
    // originals are the sizes of the textures before they were enlarged; without them, none of them was.
    MapOnGpu(const MapOfTests& map, const LayersOfTests& layers, const std::vector<std::uint8_t>& attributes,
             const std::vector<nexum::core::Image>& textures, const std::vector<nexum::core::Rgba8>& light,
             std::vector<nexum::render::TextureSize> originals = {})
        : m_gpu(gpu_of_tests::OpenGpu()), m_heights(map.Read()),
          m_meshes(Taken(nexum::render::MeshStore::Create(m_gpu->device, 1))),
          m_textures(Taken(nexum::render::TextureStore::Create(m_gpu->device, 1))),
          m_grounds(Taken(nexum::render::GroundStore::Create(m_gpu->device,
                                                             {.meshes = 256, .textures = 1, .lights = 1}))),
          m_target(Taken(nexum::render::OffscreenTarget::Create(
              m_gpu->device, {.width = kPicture.width, .height = kPicture.height}))) {
        if (originals.empty()) {
            for (const nexum::core::Image& texture : textures) {
                originals.push_back({.width = texture.Width(), .height = texture.Height()});
            }
        }
        std::vector<nexum::core::Vec2> steps;
        for (const nexum::render::TextureSize original : originals) {
            steps.push_back(mu::ground::TextureStepOf(original));
        }
        const auto grid =
            Taken(nexum::gridrpg::AttributeGrid::FromValues(kMapSize.columns, kMapSize.rows, attributes));
        const auto surfaces = Taken(mu::ground::SurfacesOf(layers.View(), grid));
        m_parts = Taken(nexum::gridrpg::MakeGroundParts(
            m_heights, {.surfaces = surfaces, .topAlphas = layers.View().blend, .textureSteps = steps}));
        for (const nexum::gridrpg::GroundPart& part : m_parts) {
            m_handles.push_back(Taken(m_grounds.UploadMesh(mu::ground::VerticesOf(part.corners))));
        }
        m_ground = {
            .textures = Taken(m_grounds.UploadTextures(Taken(nexum::render::TextureStack::Create(textures)))),
            .light =
                Taken(m_grounds.UploadLight({.columns = kMapSize.columns, .rows = kMapSize.rows}, light))};
    }

    [[nodiscard]] const nexum::gridrpg::HeightGrid& Heights() const { return m_heights; }
    [[nodiscard]] std::size_t PartCount() const { return m_parts.size(); }

    // The places of the parts that the camera sees.
    [[nodiscard]] std::vector<std::size_t> SeenBy(const nexum::gridrpg::AerialCamera& camera) const {
        const nexum::gridrpg::ViewVolume volume(camera.Projection(kPicture) * camera.View());
        std::vector<std::size_t> seen;
        for (std::size_t place = 0; place < m_parts.size(); ++place) {
            if (volume.MaySee(m_parts[place].box)) {
                seen.push_back(place);
            }
        }
        return seen;
    }

    [[nodiscard]] std::vector<std::size_t> All() const {
        std::vector<std::size_t> all;
        for (std::size_t place = 0; place < m_parts.size(); ++place) {
            all.push_back(place);
        }
        return all;
    }

    // The picture with these parts, which the frame counts, and with the textures that move this far.
    [[nodiscard]] nexum::core::Image Draw(const nexum::gridrpg::AerialCamera& camera,
                                          const std::vector<std::size_t>& parts,
                                          const nexum::render::GroundMovement& movement = {}) {
        const auto list = std::make_unique<nexum::render::SceneList>(mu::ground::kBackground);
        list->SetViewProjection(nexum::core::Mat4{camera.Projection(kPicture) * camera.View()});
        nexum::render::GroundDraw ground = m_ground;
        ground.movement = movement;
        list->SetGround(ground);
        for (const std::size_t place : parts) {
            REQUIRE(list->AddGroundPart(m_handles.at(place)).has_value());
        }
        const auto drawn = m_target.DrawScene(*list, m_meshes, m_textures, m_grounds);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        CHECK(m_target.LastFrameStats().ground.draws ==
              (nexum::render::kFrameStatsEnabled ? parts.size() : 0U));
        return Taken(m_target.ReadImage());
    }

private:
    std::shared_ptr<gpu_of_tests::Gpu> m_gpu;
    nexum::gridrpg::HeightGrid m_heights;
    nexum::render::MeshStore m_meshes;
    nexum::render::TextureStore m_textures;
    nexum::render::GroundStore m_grounds;
    nexum::render::OffscreenTarget m_target;
    std::vector<nexum::gridrpg::GroundPart> m_parts;
    std::vector<nexum::render::GroundMeshHandle> m_handles;
    nexum::render::GroundDraw m_ground;
};

} // namespace ground_of_tests
