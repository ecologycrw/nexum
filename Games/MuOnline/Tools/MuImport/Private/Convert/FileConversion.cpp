#include "MuImport/Convert/FileConversion.hpp"

#include <cstddef>
#include <iterator>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/Convert/HeightConversion.hpp"
#include "MuImport/Convert/ModelConversion.hpp"
#include "MuImport/Convert/ModelCounts.hpp"
#include "MuImport/Convert/TextureConversion.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "MuImport/Formats/Model/ModelFile.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::convert {

namespace {

using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::core::Sha256Digest;

void Append(std::vector<std::string>& messages, std::vector<std::string> more) {
    messages.insert(messages.end(), std::make_move_iterator(more.begin()),
                    std::make_move_iterator(more.end()));
}

// The file ends without a result: refused or failed, with the reason after its warnings.
[[nodiscard]] ConvertedFile Ended(ConvertedFile file, CacheOutcome outcome, std::string reason) {
    file.outcome = outcome;
    file.messages.push_back(std::move(reason));
    return file;
}

// The writing of the engine refuses only what breaks its rules, and the conversions promise to keep them: a
// refusal here would be a fault of the importer, which the file shows as a failure, with the reason.
[[nodiscard]] ConvertedFile WithResult(ConvertedFile file, CacheResultKind kind,
                                       nexum::core::Result<std::vector<std::byte>> written,
                                       std::string_view what) {
    if (!written) {
        return Ended(std::move(file), CacheOutcome::Failed,
                     "could not write the " + std::string(what) +
                         " of the engine: " + written.error().message);
    }
    file.outcome = CacheOutcome::Converted;
    file.resultKind = kind;
    file.result = std::move(*written);
    return file;
}

[[nodiscard]] ConvertedFile ConvertModelFile(std::span<const std::byte> bytes, const Sha256Digest& source) {
    ConvertedFile file;
    auto opened = formats::OpenModelFile(bytes);
    if (!opened) {
        return Ended(std::move(file), CacheOutcome::Failed, std::move(opened.error().message));
    }
    file.messages = std::move(opened->warnings);
    if (opened->kind == formats::ModelFileKind::OtherContent) {
        file.outcome = CacheOutcome::OtherContent;
        return file;
    }
    auto model = formats::ReadModelBody(opened->body);
    if (!model) {
        return Ended(std::move(file), CacheOutcome::Failed, std::move(model.error().message));
    }

    ConvertedModel converted = ConvertModel(*model, source);
    Append(file.messages, std::move(model->warnings));
    Append(file.messages, std::move(converted.warnings));
    const std::vector<std::size_t> perMesh = output::CountApproximateNormals(converted.model);
    const std::size_t corners = std::accumulate(perMesh.begin(), perMesh.end(), std::size_t{0});
    if (auto warning = output::ApproximateNormalWarning(corners)) {
        file.messages.push_back(std::move(*warning));
    }
    file = WithResult(std::move(file), CacheResultKind::Model, nexum::assets::WriteModel(converted.model),
                      "model");
    if (file.outcome == CacheOutcome::Converted) {
        file.counts = CountModel(opened->version, *model, converted.model, corners);
    }
    return file;
}

[[nodiscard]] ConvertedFile ConvertTextureFile(formats::TextureResult<formats::SourceTexture> opened,
                                               const Sha256Digest& source) {
    ConvertedFile file;
    if (!opened) {
        const CacheOutcome outcome =
            opened.error().originalRefusesToo ? CacheOutcome::Refused : CacheOutcome::Failed;
        return Ended(std::move(file), outcome, std::move(opened.error().message));
    }
    const nexum::assets::Texture texture = ConvertTexture(std::move(*opened), source);
    return WithResult(std::move(file), CacheResultKind::Texture, nexum::assets::WriteTexture(texture),
                      "texture");
}

// Every refusal of the reading is a failure.
[[nodiscard]] ConvertedFile ConvertHeightFile(std::span<const std::byte> bytes, formats::HeightMode mode,
                                              const Sha256Digest& source) {
    ConvertedFile file;
    auto read = formats::ReadHeightFile(bytes, mode);
    if (!read) {
        return Ended(std::move(file), CacheOutcome::Failed, std::move(read.error().message));
    }
    file.messages = std::move(read->warnings);
    const nexum::assets::HeightField grid = ConvertHeights(std::move(*read), source);
    file = WithResult(std::move(file), CacheResultKind::HeightField, nexum::assets::WriteHeightField(grid),
                      "height grid");
    if (file.outcome == CacheOutcome::Converted) {
        file.counts.push_back(nexum::assets::CacheCount{.name = std::string(kCountHeightBits),
                                                        .value = formats::HeightBitsOf(mode)});
    }
    return file;
}

} // namespace

SourceKind HeightKindOf(formats::HeightMode mode) noexcept {
    switch (mode) {
    case formats::HeightMode::EightBitsTimesThree:
        return SourceKind::EightBitHeightsTimesThree;
    case formats::HeightMode::TwentyFourBits:
        return SourceKind::TwentyFourBitHeights;
    case formats::HeightMode::EightBits:
        break;
    }
    return SourceKind::EightBitHeights;
}

std::optional<formats::HeightMode> HeightModeOf(SourceKind kind) noexcept {
    switch (kind) {
    case SourceKind::EightBitHeights:
        return formats::HeightMode::EightBits;
    case SourceKind::EightBitHeightsTimesThree:
        return formats::HeightMode::EightBitsTimesThree;
    case SourceKind::TwentyFourBitHeights:
        return formats::HeightMode::TwentyFourBits;
    case SourceKind::Model:
    case SourceKind::JpegTexture:
    case SourceKind::TgaTexture:
    case SourceKind::Table:
    case SourceKind::ScriptWithoutProfile:
        break;
    }
    return std::nullopt;
}

ConvertedFile ConvertFile(SourceKind kind, std::span<const std::byte> file, const Sha256Digest& source) {
    NEXUM_ASSERT(kind != SourceKind::Table);
    if (const std::optional<formats::HeightMode> mode = HeightModeOf(kind)) {
        return ConvertHeightFile(file, *mode, source);
    }
    if (kind == SourceKind::Model) {
        return ConvertModelFile(file, source);
    }
    if (kind == SourceKind::JpegTexture) {
        return ConvertTextureFile(formats::OpenJpegTexture(file), source);
    }
    if (kind == SourceKind::ScriptWithoutProfile) {
        ConvertedFile other;
        other.outcome = CacheOutcome::OtherContent;
        return other;
    }
    NEXUM_ASSERT(kind == SourceKind::TgaTexture);
    return ConvertTextureFile(formats::OpenTgaTexture(file), source);
}

ConvertedFile CheckTableFile(formats::TableProfile profile, std::span<const std::byte> file) {
    formats::TableCheck check = formats::CheckTable(file, profile);
    ConvertedFile checked;
    checked.outcome = CacheOutcome::Checked;
    checked.messages = std::move(check.warnings);
    if (check.storedChecksum) {
        checked.counts.push_back(nexum::assets::CacheCount{.name = std::string(kCountTableChecksum),
                                                           .value = *check.storedChecksum});
    }
    if (check.records) {
        checked.counts.push_back(
            nexum::assets::CacheCount{.name = std::string(kCountTableRecords), .value = *check.records});
    }
    return checked;
}

} // namespace muimport::convert
