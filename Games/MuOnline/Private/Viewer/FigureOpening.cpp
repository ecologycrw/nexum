#include "Mu/Viewer/FigureOpening.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"

namespace mu::viewer {

namespace core = nexum::core;

namespace {

constexpr nexum::debug::LogCategory kViewerCategory{"viewer"};

// "textures/a", "textures/a, then textures/b": the folders of textures, in the order they are looked at.
[[nodiscard]] std::string InOrder(const std::vector<std::string>& folders) {
    std::string text;
    for (std::size_t index = 0; index < folders.size(); ++index) {
        text += index == 0 ? "" : ", then ";
        text += folders[index];
    }
    return text;
}

} // namespace

std::string NamedFigure(FigureKind kind, std::string_view name) {
    std::string_view what = "the model ";
    switch (kind) {
    case FigureKind::Model:
        break;
    case FigureKind::Character:
        what = "the character ";
        break;
    case FigureKind::Monster:
        what = "the monster ";
        break;
    }
    return std::string(what) + std::string(name);
}

FigureOpening::FigureOpening(nexum::asset_loading::ModelLoader& loader, nexum::debug::Logger& log) noexcept
    : m_loader(&loader), m_log(&log) {}

FigureOpening::~FigureOpening() {
    GiveFigureBack();
}

core::Result<void> FigureOpening::Open(FigureRequest figure) {
    auto asked = Ask(std::move(figure));
    if (!asked) {
        return tl::unexpected(asked.error());
    }
    GiveFigureBack();
    m_failure.reset();
    // The loader loads one model at a time: the new figure waits for its turn, in place of one that waited.
    if (m_loader->State() != nexum::asset_loading::LoadState::Idle) {
        m_log->Info(kViewerCategory, NamedFigure(asked->kind, asked->name) +
                                         " waits for the loading of the model " + m_loadingModel + " to end");
        m_waiting.emplace(std::move(*asked));
        return {};
    }
    Start(std::move(*asked));
    return {};
}

core::Result<FigureOpening::AskedFigure> FigureOpening::Ask(FigureRequest figure) {
    if (figure.models.empty()) {
        return core::MakeError("the figure " + figure.name + " has no model to open");
    }
    AskedFigure asked{.name = std::move(figure.name), .kind = figure.kind, .models = {}};
    asked.models.reserve(figure.models.size());
    for (FigureModel& model : figure.models) {
        auto askedModel = AskModel(std::move(model));
        if (!askedModel) {
            return tl::unexpected(askedModel.error());
        }
        asked.models.push_back(std::move(*askedModel));
    }
    return asked;
}

core::Result<FigureOpening::AskedModel> FigureOpening::AskModel(FigureModel model) {
    auto path = assets::ModelPathOfName(model.name, "the viewer");
    if (!path) {
        return tl::unexpected(path.error());
    }
    std::vector<std::string> folders =
        model.textureFolders.empty() ? std::vector<std::string>{assets::TextureFolderOfModel(model.name)}
                                     : std::move(model.textureFolders);
    // The search runs on a worker, so it keeps its own copy of the folders.
    nexum::asset_loading::ModelRequest request{.model = std::move(*path),
                                               .textureNames = [folders](std::string_view texture) {
                                                   return assets::TexturePathsIn(folders, texture);
                                               }};
    return AskedModel{
        .name = std::move(model.name), .request = std::move(request), .textureFolders = std::move(folders)};
}

void FigureOpening::Start(AskedFigure figure) {
    m_name = std::move(figure.name);
    m_kind = figure.kind;
    m_queue = std::move(figure.models);
    m_next = 0;
    m_loaded.reserve(m_queue.size());
    m_loadingClock = nexum::time::MonotonicClock{};
    StartNextModel();
}

void FigureOpening::StartNextModel() {
    AskedModel& model = m_queue[m_next];
    ++m_next;
    m_loadingModel = model.name;
    m_log->Info(kViewerCategory, "loading the model " + model.name + ", with its textures looked for in " +
                                     InOrder(model.textureFolders));
    if (auto started = m_loader->Start(std::move(model.request)); !started) {
        FailFigure(std::move(started.error().message));
    }
}

bool FigureOpening::MoveOn() {
    if (m_loader->State() == nexum::asset_loading::LoadState::Idle) {
        return false;
    }
    if (m_loader->Step() != nexum::asset_loading::LoadState::Done) {
        return false;
    }
    return TakeLoaded();
}

bool FigureOpening::TakeLoaded() {
    auto loaded = m_loader->Take();
    if (m_waiting) {
        // The load was for the figure before the one that waits: the figure that waited takes the loader, and
        // the model that loaded goes back to it without being shown.
        if (!loaded) {
            Fail(std::move(loaded.error().message));
        } else {
            m_loader->Release(*loaded);
            m_log->Info(kViewerCategory,
                        "gave the model " + m_loadingModel + " back without showing it, for " +
                            NamedFigure(m_waiting->kind, m_waiting->name) + " asked while it loaded");
        }
        AskedFigure waiting = std::move(*m_waiting);
        m_waiting.reset();
        Start(std::move(waiting));
        return false;
    }
    if (!loaded) {
        FailFigure(std::move(loaded.error().message));
        return false;
    }
    m_loaded.push_back(std::move(*loaded));
    if (m_next < m_queue.size()) {
        StartNextModel();
        return false;
    }
    m_open = true;
    return true;
}

void FigureOpening::Refuse(std::string reason) {
    if (!m_open) {
        return;
    }
    FailFigure(std::move(reason));
}

void FigureOpening::FailFigure(std::string reason) {
    GiveFigureBack();
    Fail(std::move(reason));
}

void FigureOpening::Fail(std::string reason) {
    m_log->Warning(kViewerCategory, "could not open " + NamedFigure(m_kind, m_name) + ": " + reason);
    m_failure = OpenFailure{.name = m_name, .reason = std::move(reason), .kind = m_kind};
}

void FigureOpening::GiveFigureBack() noexcept {
    for (nexum::asset_loading::LoadedModel& model : m_loaded) {
        m_loader->Release(model);
    }
    m_loaded.clear();
    m_queue.clear();
    m_next = 0;
    m_open = false;
}

bool FigureOpening::Loading() const noexcept {
    return m_loader->State() != nexum::asset_loading::LoadState::Idle || m_waiting.has_value();
}

FigureKind FigureOpening::Kind() const noexcept {
    return m_waiting ? m_waiting->kind : m_kind;
}

std::string_view FigureOpening::Name() const noexcept {
    return m_waiting ? std::string_view(m_waiting->name) : std::string_view(m_name);
}

std::span<const nexum::asset_loading::LoadedModel> FigureOpening::Models() const noexcept {
    if (!m_open) {
        return {};
    }
    return m_loaded;
}

} // namespace mu::viewer
