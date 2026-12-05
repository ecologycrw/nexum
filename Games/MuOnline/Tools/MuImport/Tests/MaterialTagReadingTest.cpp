// The marks of a material, read from the name of its texture (CA-07 of slice 3). The names come from the
// knowledge center, which worked them out from the rule (docs/specs/formatos/texturas-ozj-ozt.md,
// "Vetores", "Texture Script"), and from the plan of the slice, which worked out the others from the
// description ("Comportamento: as letras no nome e o prefixo hid").
#include <cstdint>
#include <string>
#include <string_view>

#include <doctest/doctest.h>

#include "Mu/Assets/MaterialTags.hpp"
#include "MuImport/Convert/MaterialTagReading.hpp"

namespace {

using muimport::convert::ReadMaterialTags;
namespace tags = mu::assets;

TEST_CASE("[0003-CA-07] the letters after the first underscore give the marks of the knowledge center") {
    CHECK(ReadMaterialTags("tri_R.jpg") == tags::kMaterialMayGlow);
    // The 4 letters, and then a 5th that is never read.
    constexpr std::uint32_t kFourMarks = tags::kMaterialMayGlow | tags::kMaterialHiddenInSomeDrawings |
                                         tags::kMaterialMovingTexture | tags::kMaterialNoReflections;
    CHECK(ReadMaterialTags("a_RHSN.jpg") == kFourMarks);
    CHECK(ReadMaterialTags("a_RHSNX.jpg") == kFourMarks);
    // DC takes 2 letters.
    CHECK(ReadMaterialTags("a_DCR.tga") == (tags::kMaterialBlackCopy | tags::kMaterialMayGlow));
}

TEST_CASE("[0003-CA-07] a letter that gives no mark cancels every mark of the name") {
    // D is the 4th letter, without C or T after it.
    CHECK(ReadMaterialTags("a_RHSD.tga") == 0U);
    // Lower case does not count.
    CHECK(ReadMaterialTags("a_r.jpg") == 0U);
    // Only the first underscore counts, and an a comes after it.
    CHECK(ReadMaterialTags("corpo_azul_R.tga") == 0U);
}

TEST_CASE("[0003-CA-07] the examples the plan worked out from the description give their marks") {
    // Without a dot, the letters go to the end of the name.
    CHECK(ReadMaterialTags("a_R") == tags::kMaterialMayGlow);
    CHECK(ReadMaterialTags("a_DT.tga") == tags::kMaterialTexturedCopy);
    // An underscore without letters, and a D followed by neither C nor T.
    CHECK(ReadMaterialTags("a_.jpg") == 0U);
    CHECK(ReadMaterialTags("a_DX.tga") == 0U);
}

TEST_CASE("[0003-CA-07] the exact name mu_rgb_lights.jpg may glow, though its letters give no mark") {
    CHECK(ReadMaterialTags("mu_rgb_lights.jpg") == tags::kMaterialMayGlow);
    // Worked out from the description: only that exact name.
    CHECK(ReadMaterialTags("Mu_rgb_lights.jpg") == 0U);
    CHECK(ReadMaterialTags("mu_rgb_lights.tga") == 0U);
}

TEST_CASE("[0003-CA-07] the prefix hid in lower case hides the mesh, and its letters are read apart") {
    CHECK(ReadMaterialTags("hid_a.jpg") == tags::kMaterialHiddenMesh);
    CHECK(ReadMaterialTags("Hid_a.jpg") == 0U);
    // Worked out from the description: the prefix and the letters are two readings of the same name.
    CHECK(ReadMaterialTags("hid_R.jpg") == (tags::kMaterialHiddenMesh | tags::kMaterialMayGlow));
    CHECK(ReadMaterialTags("hidden.jpg") == tags::kMaterialHiddenMesh);
    // Only at the start of the name.
    CHECK(ReadMaterialTags("ahid.jpg") == 0U);
}

TEST_CASE("a name without an underscore, or an empty one, has no mark") {
    CHECK(ReadMaterialTags("tri.jpg") == 0U);
    CHECK(ReadMaterialTags("RHSN.jpg") == 0U);
    CHECK(ReadMaterialTags("") == 0U);
}

TEST_CASE("a byte outside ASCII among the letters cancels the marks, as any other letter does") {
    const std::string name = std::string("a_R") + '\xE9' + ".jpg";
    CHECK(ReadMaterialTags(name) == 0U);
}

} // namespace
