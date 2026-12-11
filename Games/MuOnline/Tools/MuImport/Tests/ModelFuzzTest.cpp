// Fuzz target of the model files of the original game (cmake/NexumFuzzing.cmake), CA-14 of slice 3: any bytes
// give a model, another content or an error, never a crash. Each model that the opening and the reading of
// its body accept is converted, written in the format of the engine and read back, which must give the same
// model: the conversion promises a model that passes the rules of the writing (ModelConversion.hpp). The
// count of the approximate normals, which the import gives for every model, runs on it too, and so does the
// glTF of the export, which gives a .glb or a reason.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <vector>

#include "MuImport/Convert/ModelConversion.hpp"
#include "MuImport/Formats/Model/ModelFile.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "MuImport/Output/GltfExport.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// Each mesh gets one count, which never passes the corners of the mesh.
void CheckApproximateNormals(const nexum::assets::Model& model) {
    const std::vector<std::size_t> counts = muimport::output::CountApproximateNormals(model);
    Require(counts.size() == model.meshes.size());
    for (std::size_t mesh = 0; mesh < counts.size(); ++mesh) {
        Require(counts[mesh] <= model.meshes[mesh].indices.size());
    }
}

// Every mesh in, and no texture: the export gives a .glb or a refusal with its reason.
void CheckGltf(const nexum::assets::Model& model) {
    muimport::output::GltfOptions options;
    options.name = "fuzz";
    options.leftOut.assign(model.meshes.size(), false);
    options.textureOfMaterial.assign(model.materials.size(), std::nullopt);
    const auto file = muimport::output::ExportGltf(model, options);
    Require(file ? !file->bytes.empty() : !file.error().message.empty());
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto bytes = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const auto file = muimport::formats::OpenModelFile(bytes);
    if (!file) {
        return 0;
    }
    if (file->kind == muimport::formats::ModelFileKind::OtherContent) {
        Require(file->body.empty());
        return 0;
    }
    const auto source = muimport::formats::ReadModelBody(file->body);
    if (!source) {
        return 0;
    }

    const muimport::convert::ConvertedModel converted =
        muimport::convert::ConvertModel(*source, nexum::core::Sha256Of(bytes));
    const auto written = nexum::assets::WriteModel(converted.model);
    Require(written.has_value());
    const auto readBack = nexum::assets::ParseModel(*written);
    Require(readBack.has_value() && *readBack == converted.model);
    CheckApproximateNormals(converted.model);
    CheckGltf(converted.model);
    return 0;
}
