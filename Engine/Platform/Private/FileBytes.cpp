#include "Nexum/Platform/FileBytes.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>

#include "SdlFile.hpp"

namespace nexum::platform {

namespace {

[[nodiscard]] std::string ReadFailure(const std::string& file) {
    return "could not read the file " + file + ": " + SDL_GetError();
}

[[nodiscard]] std::string WriteFailure(const std::string& file) {
    return "could not write the file " + file + ": " + SDL_GetError();
}

// SDL may give fewer bytes than asked in one call, so the reading goes on until every byte is in.
[[nodiscard]] core::Result<void> ReadAll(SDL_IOStream* stream, std::span<std::byte> destination,
                                         const std::string& file) {
    std::size_t done = 0;
    while (done < destination.size()) {
        const std::span<std::byte> rest = destination.subspan(done);
        const std::size_t read = SDL_ReadIO(stream, rest.data(), rest.size());
        if (read == 0) {
            if (SDL_GetIOStatus(stream) == SDL_IO_STATUS_EOF) {
                return core::MakeError("the file " + file + " ended after " + std::to_string(done) +
                                       " of its " + std::to_string(destination.size()) + " bytes");
            }
            return core::MakeError(ReadFailure(file));
        }
        done += read;
    }
    return {};
}

// A file open for reading, with its size.
struct OpenToRead {
    Stream stream;
    std::uint64_t size = 0;
};

[[nodiscard]] core::Result<OpenToRead> Open(const std::string& file) {
    Stream stream{SDL_IOFromFile(file.c_str(), "rb")};
    if (!stream) {
        return core::MakeError(ReadFailure(file));
    }
    const Sint64 size = SDL_GetIOSize(stream.get());
    if (size < 0) {
        return core::MakeError(ReadFailure(file));
    }
    return OpenToRead{.stream = std::move(stream), .size = static_cast<std::uint64_t>(size)};
}

// The first `count` bytes of the open file, which has at least that many.
[[nodiscard]] core::Result<std::vector<std::byte>> ReadFirst(const OpenToRead& open, std::uint64_t count,
                                                             const std::string& file) {
    std::vector<std::byte> content(static_cast<std::size_t>(count));
    auto read = ReadAll(open.stream.get(), content, file);
    if (!read) {
        return core::MakeError(std::move(read.error().message));
    }
    return content;
}

} // namespace

core::Result<std::vector<std::byte>> ReadFileBytes(const std::filesystem::path& path, std::size_t limit) {
    const std::string file = ToUtf8(path);
    const auto open = Open(file);
    if (!open) {
        return tl::unexpected(open.error());
    }
    if (open->size > limit) {
        return core::MakeError("the file " + file + " has " + std::to_string(open->size) +
                               " bytes, more than the limit of " + std::to_string(limit));
    }
    return ReadFirst(*open, open->size, file);
}

core::Result<std::vector<std::byte>> ReadFileStart(const std::filesystem::path& path, std::size_t count) {
    const std::string file = ToUtf8(path);
    const auto open = Open(file);
    if (!open) {
        return tl::unexpected(open.error());
    }
    return ReadFirst(*open, std::min(open->size, std::uint64_t{count}), file);
}

core::Result<void> WriteFileBytes(const std::filesystem::path& path, std::span<const std::byte> bytes) {
    const std::string file = ToUtf8(path);
    Stream stream{SDL_IOFromFile(file.c_str(), "wb")};
    if (!stream) {
        return core::MakeError(WriteFailure(file));
    }
    if (SDL_WriteIO(stream.get(), bytes.data(), bytes.size()) != bytes.size()) {
        return core::MakeError(WriteFailure(file));
    }
    // Closing writes what SDL still holds, so the last bytes can fail here.
    if (!SDL_CloseIO(stream.release())) {
        return core::MakeError(WriteFailure(file));
    }
    return {};
}

core::Result<void> ReplaceFileBytes(const std::filesystem::path& path, std::span<const std::byte> bytes) {
    std::filesystem::path fresh = path;
    fresh += kNewFileEnding;
    std::error_code ignored;
    if (auto written = WriteFileBytes(fresh, bytes); !written) {
        std::filesystem::remove(fresh, ignored);
        return written;
    }
    std::error_code error;
    std::filesystem::rename(fresh, path, error);
    if (error) {
        std::filesystem::remove(fresh, ignored);
        return core::MakeError("could not put the file " + ToUtf8(fresh) + " in the place of " +
                               ToUtf8(path) + ": " + error.message());
    }
    return {};
}

} // namespace nexum::platform
