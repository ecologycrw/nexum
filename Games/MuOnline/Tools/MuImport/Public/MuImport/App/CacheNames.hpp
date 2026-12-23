#pragma once

// Which files of the installation the importer opens, and the names of their results in the cache (the plan
// of slice 3, item 10 and "Os nomes no cache"). Every path here is relative, in UTF-8, with "/" between its
// parts. The names follow the rule of the MU module (Mu/Assets/CacheNames.hpp), which the game uses too;
// only the importer knows which original file gives each name (INV-08).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Convert/FileConversion.hpp"

namespace muimport::app {

// The extension of the last part of a path, without the dot, with the ASCII letters in small letters; empty
// when the last part has no dot.
[[nodiscard]] std::string ExtensionOf(std::string_view path);

// The two numbers of the path of an attribute file, World{folder}/EncTerrain{file}.att.
struct AttributeFileNumbers {
    std::uint32_t folder = 0;
    std::uint32_t file = 0;

    friend bool operator==(const AttributeFileNumbers&, const AttributeFileNumbers&) = default;
};

// The numbers of the attribute file at `path`, World{N}/EncTerrain{M}.att right below the data folder,
// without case, with N and M in decimal, the first digit not 0 (the plan of slice 8, "Os atributos no
// muimport"). Nothing for any other path, another .att included. A number that does not fit in 32 bits is not
// the one of a map (a rule of the Nexum's own), so its path gives nothing either.
[[nodiscard]] std::optional<AttributeFileNumbers> AttributeFileNumbersOf(std::string_view path);

// The files that the importer opens, without case: the data tables with a profile (formats::TableIdentityOf,
// the plan of slice 7, "As tabelas no muimport"), each .bmd and the path of the camera at the login; the
// other models (.bmd) and the textures without transparency (.OZJ) and with it (.OZT), by their extensions;
// every other .cws, which has no profile; each audio file in any folder, .wav, .mp3 and .ogg, with the kind
// of its extension (convert::AudioKindOfExtension, the plan of slice 7, "Os áudios no muimport"); the heights
// of a map, only World{N}/TerrainHeight.OZB right below the data folder, which is the folder of the
// installation, with the kind of the mode of its folder (formats::HeightModeOfFolder and
// convert::HeightKindOf); and the attributes of a map, only the files with numbers (AttributeFileNumbersOf).
// Nothing for any other file, another .OZB or .att included, which the importer never opens.
[[nodiscard]] std::optional<convert::SourceKind> SourceKindOf(std::string_view path);

// The path of the result of a source in the cache: models/<path>.nxmodel for a model
// (mu::assets::ModelCacheName); textures/<path>.jpg.ktx2 or textures/<path>.tga.ktx2 for a texture, with the
// extensions that the models ask for (mu::assets::TextureCacheName); heights/<path>.nxheight for the heights
// of a map, in any mode (mu::assets::HeightFieldCacheName); and attributes/world<N>/terrain<M>.nxcells for
// the attributes of a map, from its two numbers (mu::assets::AttributeGridCacheName). <path> is the path of
// the source without its extension, with the ASCII letters in small letters, as in the VFS of destination;
// the other bytes do not change. So two textures with the same name and different kinds stay apart. `source`
// is a path of `kind`: with the extension .OZB, without case, for the heights, and with the two numbers for
// the attributes. Empty for a table, a .cws without a profile and an audio file, which never have a result in
// the cache.
[[nodiscard]] std::string CacheNameOf(std::string_view source, convert::SourceKind kind);

// For each name, the positions of the other names in the list that are the same, in order: empty for a name
// that no other has, and for an empty name, of a file without a result. Two sources with the same name in the
// cache would overwrite each other, so the importer refuses each of them, with the other paths (CA-11 of
// slice 3).
[[nodiscard]] std::vector<std::vector<std::size_t>> SameNames(std::span<const std::string> names);

} // namespace muimport::app
