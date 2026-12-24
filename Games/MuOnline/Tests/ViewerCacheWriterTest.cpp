// Writes the cache of the tests of the model viewer of MuClient (CA-15 of slice 4 and CA-11 of slice 5),
// whose files are in ViewerTestCache.hpp, into the folder given, whose folders models/test, textures/test,
// textures/player, textures/monster and textures/skill exist.
//
// muonline_viewer_test_cache FOLDER

#include <cstddef>
#include <span>

#include "CacheWriting.hpp"
#include "ViewerTestCache.hpp"

int main(int argc, char* argv[]) {
    return cache_writing::WriteCache(std::span(argv, static_cast<std::size_t>(argc)),
                                     "muonline_viewer_test_cache", viewer_test_cache::CacheFiles());
}
