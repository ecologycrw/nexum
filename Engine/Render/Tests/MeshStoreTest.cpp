#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "GpuFixture.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/MeshStore.hpp"

using nexum::core::Vec2;
using nexum::core::Vec3;
using nexum::render::MeshHandle;
using nexum::render::MeshStore;
using nexum::render::MeshVertex;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::StartGpu;

namespace {

MeshStore MakeStore(GpuFixture& gpu, std::uint32_t capacity) {
    auto store = MeshStore::Create(gpu.device, capacity);
    REQUIRE_MESSAGE(store.has_value(), (store ? "" : store.error().message));
    return std::move(*store);
}

MeshVertex VertexAt(float x, float y, std::uint16_t positionBone = 0, std::uint16_t normalBone = 0) {
    return MeshVertex{.position = Vec3{x, y, 0.0F},
                      .normal = Vec3{0.0F, 0.0F, 1.0F},
                      .uv = Vec2{x, y},
                      .positionBone = positionBone,
                      .normalBone = normalBone};
}

// A square of two triangles.
const std::vector<MeshVertex> kSquare{VertexAt(0.0F, 0.0F), VertexAt(1.0F, 0.0F), VertexAt(1.0F, 1.0F),
                                      VertexAt(0.0F, 1.0F)};
const std::vector<std::uint32_t> kSquareIndices{0, 1, 2, 0, 2, 3};

MeshHandle UploadOrFail(MeshStore& store, const std::vector<MeshVertex>& vertices,
                        const std::vector<std::uint32_t>& indices) {
    auto mesh = store.Upload(vertices, indices);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? "" : mesh.error().message));
    return *mesh;
}

std::string RefusalOf(MeshStore& store, const std::vector<MeshVertex>& vertices,
                      const std::vector<std::uint32_t>& indices) {
    const auto refused = store.Upload(vertices, indices);
    REQUIRE_FALSE(refused.has_value());
    return refused.error().message;
}

} // namespace

TEST_CASE("[0004-CA-12] an uploaded mesh knows the bones it reaches until it is released") {
    GpuFixture gpu = StartGpu();
    MeshStore store = MakeStore(gpu, 4);
    CHECK(store.Capacity() == 4);
    CHECK(store.Count() == 0);

    // The highest bone is the bone of a normal.
    const std::vector<MeshVertex> vertices{VertexAt(0.0F, 0.0F, 3, 0), VertexAt(1.0F, 0.0F, 0, 5),
                                           VertexAt(1.0F, 1.0F, 2, 2)};
    const MeshHandle mesh = UploadOrFail(store, vertices, {0, 1, 2});
    CHECK(store.Count() == 1);
    CHECK(store.BoneCountOf(mesh) == 6U);

    const MeshHandle square = UploadOrFail(store, kSquare, kSquareIndices);
    CHECK(store.Count() == 2);
    CHECK(store.BoneCountOf(square) == 1U);

    CHECK(store.Release(mesh));
    CHECK(store.Count() == 1);
    CHECK_FALSE(store.BoneCountOf(mesh).has_value());
    CHECK_FALSE(store.Release(mesh));
}

TEST_CASE("[0004-CA-12] the handle of a released mesh is refused after its place holds a new mesh") {
    GpuFixture gpu = StartGpu();
    MeshStore store = MakeStore(gpu, 1);
    const MeshHandle old = UploadOrFail(store, kSquare, kSquareIndices);
    REQUIRE(store.Release(old));

    const MeshHandle current = UploadOrFail(store, kSquare, kSquareIndices);
    CHECK(current.index == old.index);
    CHECK_FALSE(store.BoneCountOf(old).has_value());
    CHECK_FALSE(store.Release(old));
    CHECK(store.BoneCountOf(current) == 1U);
}

TEST_CASE("[0004-CA-12] a mesh store refuses a mesh that the GPU could not draw, with the reason") {
    GpuFixture gpu = StartGpu();
    MeshStore store = MakeStore(gpu, 2);

    CHECK(RefusalOf(store, {}, kSquareIndices) == "a mesh needs at least one vertex");
    CHECK(RefusalOf(store, kSquare, {}) == "a mesh needs at least one triangle");
    CHECK(RefusalOf(store, kSquare, {0, 1, 2, 0}) ==
          "a mesh needs three indices for each triangle, not 4 indices");
    CHECK(RefusalOf(store, kSquare, {0, 1, 2, 0, 2, 4}) == "index 5 of the mesh is 4, beyond its 4 vertices");
    CHECK(store.Count() == 0);
}

TEST_CASE("a full mesh store refuses another mesh") {
    GpuFixture gpu = StartGpu();
    MeshStore store = MakeStore(gpu, 1);
    UploadOrFail(store, kSquare, kSquareIndices);
    CHECK(RefusalOf(store, kSquare, kSquareIndices) == "the mesh store is full (1 meshes)");
}

TEST_CASE("a mesh store needs room for at least one mesh") {
    GpuFixture gpu = StartGpu();
    const auto refused = MeshStore::Create(gpu.device, 0);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "a mesh store needs room for at least one mesh");
}
