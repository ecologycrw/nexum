#pragma once

// The names of the cache of MU: where a model, a texture, the height grid, the attribute grids and the ground
// grid of a map are, and where the importer that writes the cache and the game that reads it look for them.
// The rule is the Nexum's own (the plan of slice 3, "Os nomes no cache"; for the heights, the plan of slice
// 7, "As alturas no muimport"; for the attributes, the plan of slice 8, "Os atributos no muimport"; and, for
// the ground, the plan of slice 10, "O chão no cache"), and it lives in the MU module so both use the same
// one (decision 6 of the spec of slice 4; the game never depends on a tool, INV-02). It knows only the cache:
// which original files give each name is the importer's (INV-08).
//
// Every path here is relative to the cache, in UTF-8, with "/" between its parts. The ASCII letters are in
// small letters, as in the VFS, and every other byte stays as it was.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace mu::assets {

// The text with its ASCII letters in small letters, and every other byte as it was.
[[nodiscard]] std::string SmallAsciiLetters(std::string_view text);

// The path of a model in the cache from its name, the path of the model without the folder of the models and
// without the ending (monster/monster01): models/<name>.nxmodel, in small letters. Nothing is checked.
[[nodiscard]] std::string ModelCacheName(std::string_view name);

// The path of a texture in the cache from its name, the path of the texture with the extension that the
// models ask for (monster/skin.jpg): textures/<name>.ktx2, in small letters. So the name of the texture of a
// material with ".ktx2" after it finds the texture (TexturePathIn). Nothing is checked.
[[nodiscard]] std::string TextureCacheName(std::string_view name);

// The path of the height grid of a map in the cache (Nexum/Assets/HeightField.hpp) from its name, the path of
// the heights without the ending (world1/terrainheight): heights/<name>.nxheight, in small letters. Nothing
// is checked.
[[nodiscard]] std::string HeightFieldCacheName(std::string_view name);

// The path of an attribute grid of a map in the cache (Nexum/Assets/CellField.hpp) from its two numbers, the
// one of the folder of the map and the one of the grid in it: attributes/world<folder>/terrain<grid>.nxcells,
// both in decimal. The two numbers are the same for the grid that a map usually has; a map whose cells change
// with its state also has grids with other numbers.
[[nodiscard]] std::string AttributeGridCacheName(std::uint32_t folder, std::uint32_t grid);

// The two numbers of an attribute grid of a map: the one of the folder of the map and the one of the grid in
// it.
struct AttributeGridNumbers {
    std::uint32_t folder = 0;
    std::uint32_t grid = 0;

    friend bool operator==(const AttributeGridNumbers&, const AttributeGridNumbers&) = default;
};

// The other way of AttributeGridCacheName: the numbers of the grid whose path in the cache is `path`, as a
// path of the index of the cache gives it (nexum::assets::CacheEntry::result). Nothing for any path that
// AttributeGridCacheName does not give, such as one with a 0 in front of a number, with a number that does
// not fit in 32 bits or with a capital letter, so two paths never have the same numbers.
[[nodiscard]] std::optional<AttributeGridNumbers> AttributeGridNumbersOf(std::string_view path);

// The path of the ground grid of a map in the cache (Nexum/Assets/TileField.hpp) from the number of the
// folder of the map: ground/world<folder>.nxtiles, in decimal. A map has only one.
[[nodiscard]] std::string GroundGridCacheName(std::uint32_t folder);

// ModelCacheName, checked: refuses, with the reason, a name that does not make a path of the cache
// (nexum::assets::CheckCachePath).
[[nodiscard]] nexum::core::Result<std::string> ModelPathOf(std::string_view name);

// The name of a model from its path in the cache, as ModelPathOf gave it: the path without the folder of the
// models and without the ending.
[[nodiscard]] std::string_view ModelNameOf(std::string_view path);

// The path of a model in the cache from a name as --model, the model viewer and its list of models take it
// (monster/monster01): ModelPathOf, which also refuses an empty name and a name that ends with "/", which
// names a folder that the path would hide (models/monster/.nxmodel). The reason starts with `who`, what needs
// the name: "--model needs the name of a model, such as monster/monster01, not ''".
[[nodiscard]] nexum::core::Result<std::string> ModelPathOfName(std::string_view name, std::string_view who);

// The other way of ModelPathOfName: the name of the model whose path in the cache is `path`, when the path
// is in the folder of the models, ends with .nxmodel and gives a name that ModelPathOfName takes, as a path
// of the index of the cache does (nexum::assets::CacheEntry::result). Nothing otherwise. A path in small
// letters, as ModelPathOf gives them, comes back from the name as it was.
[[nodiscard]] std::optional<std::string_view> ModelNameOfPath(std::string_view path);

// The path of a folder of textures in the cache from its name, without the "/" at the end:
// textures/<name>, in small letters. Refuses, with the reason, a name that does not make a path of the cache.
[[nodiscard]] nexum::core::Result<std::string> TextureFolderPathOf(std::string_view name);

// The folder of textures of the model's own folder, as TextureFolderPathOf gives it: textures/<folder> for
// the model monster/monster01, and textures itself for a model at the top of the folder of the models. The
// model viewer looks there when it is not given a folder of textures. `name` is a name that ModelPathOf
// accepts.
[[nodiscard]] std::string TextureFolderOfModel(std::string_view name);

// Whether the texture of a material, by the name the model keeps, can be looked for in a folder of the
// cache without leaving it: not when the name has "/", "\" or ":", or is "." or "..".
[[nodiscard]] bool CanLookForTexture(std::string_view texture);

// Where the texture of a material is looked for in a folder of textures, a path that TextureFolderPathOf
// gave: <folder>/<texture>.ktx2, with the name of the texture in small letters. CanLookForTexture(texture)
// holds. The path may still be refused by CheckCachePath, as with a name that is not UTF-8 or that has a
// control character.
[[nodiscard]] std::string TexturePathIn(std::string_view folder, std::string_view texture);

// Where the texture of a material is looked for in the folders of textures, paths that TextureFolderPathOf or
// TextureFolderOfModel gave: TexturePathIn in each folder, in their order. None when the name would leave the
// folder (CanLookForTexture).
[[nodiscard]] std::vector<std::string> TexturePathsIn(std::span<const std::string> folders,
                                                      std::string_view texture);

} // namespace mu::assets
