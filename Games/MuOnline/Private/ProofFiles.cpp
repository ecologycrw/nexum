#include "Mu/ProofFiles.hpp"

#include <span>
#include <utility>

#include "Nexum/Core/Assert.hpp"

namespace mu {

namespace core = nexum::core;

namespace {

// A source of the VFS with its files in memory.
class ProofSource final : public nexum::assets::VfsSource {
public:
    explicit ProofSource(std::vector<ProofFile> files) : m_files(std::move(files)) {
        for (const ProofFile& file : m_files) {
            m_names.push_back(file.name);
        }
    }

    [[nodiscard]] std::span<const std::string> Files() const override { return m_names; }

    [[nodiscard]] core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                            std::size_t limit) const override {
        NEXUM_ASSERT(index < m_files.size());
        const ProofFile& file = m_files[index];
        if (file.bytes.size() > limit) {
            return core::MakeError("the file " + file.name + " of the proof scene has " +
                                   std::to_string(file.bytes.size()) + " bytes, more than the limit of " +
                                   std::to_string(limit));
        }
        return file.bytes;
    }

private:
    std::vector<ProofFile> m_files;
    std::vector<std::string> m_names;
};

} // namespace

core::Result<std::unique_ptr<nexum::assets::Vfs>> MountProofFiles(std::vector<ProofFile> files) {
    auto vfs = std::make_unique<nexum::assets::Vfs>();
    if (auto mounted = vfs->Mount(std::make_unique<ProofSource>(std::move(files)), 0); !mounted) {
        return core::MakeError("could not mount the proof scene: " + mounted.error().message);
    }
    return vfs;
}

} // namespace mu
