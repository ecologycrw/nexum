#pragma once

// The opening of the figures of the model viewer, only in the development build (the plan of slice 6, "A
// abertura de figuras (P-0048)"): what is open, the queue of the loads of its models and the models loaded,
// which go back to the loader when another figure opens. A figure is the models that the viewer draws
// together: a loose model of the cache, a figure of one model; a character (the model of the player, whose
// skeleton gives the pose, and the 5 parts of its form, Mu/Viewer/CharacterFigure.hpp); or a monster (its
// monster model, or the model of the player and the parts of its body, Mu/Viewer/MonsterFigure.hpp). The
// loader loads one model at a time (nexum::asset_loading::ModelLoader), so the models of a figure load one
// after the other, in their order, and the figure opens when the last one is on the GPU. A load that fails
// gives back what was already loaded, and the figure does not open, with the reason (CA-08 of slice 6). The
// viewer (ModelViewer) asks for a figure, and draws it once it is open.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::viewer {

// One model of a figure.
struct FigureModel {
    // The name of the model, by its path in the cache without the folder of the models and without the
    // ending, as --model gives it (monster/monster01).
    std::string name;
    // The folders where its textures are looked for, in their order, as mu::assets::TextureFolderPathOf gives
    // their paths (textures/monster); none for the folder of its own model
    // (mu::assets::TextureFolderOfModel).
    std::vector<std::string> textureFolders;
};

// What a figure is, which the log says before its name ("could not open the character Dark Knight").
enum class FigureKind : std::uint8_t {
    // A loose model of the cache, the only model of its figure: "the model".
    Model,
    // The model of the player and the 5 parts of a form: "the character".
    Character,
    // A monster of the data: its monster model, or the model of the player and the parts of its body, as the
    // Skeleton: "the monster".
    Monster,
};

// A figure to open: its name, which the log and the failure give, what it is, and its models, in the order
// they load.
struct FigureRequest {
    std::string name;
    std::vector<FigureModel> models;
    FigureKind kind = FigureKind::Model;
};

// A figure that the viewer could not open, and why.
struct OpenFailure {
    // The name of the figure, as Open took it: the name of the model, for a loose model, the name of the
    // form, for a character, and the name of the monster, for a monster.
    std::string name;
    // The reason, which names the file: a model or a texture that is not valid, a file that cannot be read,
    // the GPU refusing a mesh or a texture, the workers refusing a loading, or why the viewer could not show
    // the figure, such as a model with more meshes than a scene draws.
    std::string reason;
    // What the figure is, so each panel says only the failures of its own figures.
    FigureKind kind = FigureKind::Model;
};

// The figure, as the log names it: "the model test/model", "the character Dark Knight", "the monster Hound".
[[nodiscard]] std::string NamedFigure(FigureKind kind, std::string_view name);

class FigureOpening {
public:
    // Without a figure. The loader and `log` must outlive the opening; the loader must be Idle, and only the
    // opening uses it.
    FigureOpening(nexum::asset_loading::ModelLoader& loader, nexum::debug::Logger& log) noexcept;
    FigureOpening(const FigureOpening&) = delete;
    FigureOpening& operator=(const FigureOpening&) = delete;
    FigureOpening(FigureOpening&&) = delete;
    FigureOpening& operator=(FigureOpening&&) = delete;
    // Gives the models of the figure, open or not, back to the loader.
    ~FigureOpening();

    // Opens `figure` in place of the one before: the models that one loaded, open or not, go back to the
    // loader at once, and the rest of its queue is forgotten. The models of the figure load one after the
    // other, each on a worker and then sent to the GPU by the frames (MoveOn). While the loader loads a model
    // of a figure before, the new figure waits for that load to end, and that model then goes back to the
    // loader without being shown; a figure asked while another waits takes its place. A model that cannot be
    // loaded, because the workers refuse its loading or because it does not load later, fails the figure: the
    // models it loaded go back to the loader, the rest of its queue is forgotten, and the figure goes to
    // Failure and to the log; a figure that waited for it loads after it. Refuses, with the reason, a figure
    // without models and a name of a model that does not make a path of the cache
    // (mu::assets::ModelPathOfName), which change nothing. Asks for memory.
    [[nodiscard]] nexum::core::Result<void> Open(FigureRequest figure);

    // Moves the queue on, once per frame, after nexum::jobs::JobSystem::Poll: the loader sends what its
    // worker read to the GPU, within its budget, and the model it loaded is kept, and the next one of the
    // queue starts loading. Gives true in the frame where the figure asked opens: its last model is on the
    // GPU, and Models gives them all. Never waits for a worker. Asks for no memory while no model loads.
    [[nodiscard]] bool MoveOn();

    // The figure open could not be shown: its models go back to the loader, and it fails with `reason`, to
    // Failure and to the log, as when a model of it does not load. Without a figure open, it does nothing.
    void Refuse(std::string reason);

    // Whether a figure was asked and is not open yet: one whose models load, or one that waits for a load to
    // end.
    [[nodiscard]] bool Loading() const noexcept;
    // Whether the figure asked is open: every model of it is on the GPU.
    [[nodiscard]] bool Opened() const noexcept { return m_open; }
    // What the figure asked last is, as Name gives it; a model before the first.
    [[nodiscard]] FigureKind Kind() const noexcept;
    // The name of the figure asked last, open, loading, waiting or that could not be opened, as Open took it;
    // empty before the first.
    [[nodiscard]] std::string_view Name() const noexcept;
    // The last figure that could not be opened since the last Open that took a figure, and why; nothing when
    // none failed. A figure that failed while another waited for it stays here while the other one loads.
    [[nodiscard]] const std::optional<OpenFailure>& Failure() const noexcept { return m_failure; }
    // The models of the figure open, as the loader gave them, with their meshes and their textures on the
    // GPU, in the order of the figure; none without a figure open.
    [[nodiscard]] std::span<const nexum::asset_loading::LoadedModel> Models() const noexcept;
    // The time since the first model of the figure started loading, for the log.
    [[nodiscard]] nexum::time::Seconds LoadingTime() const noexcept { return m_loadingClock.Elapsed(); }

private:
    // A model that Open took: its name, the request of its loading, and the folders where its textures are
    // looked for, in their order.
    struct AskedModel {
        std::string name;
        nexum::asset_loading::ModelRequest request;
        std::vector<std::string> textureFolders;
    };

    // A figure that Open took, with its models in their order.
    struct AskedFigure {
        std::string name;
        FigureKind kind = FigureKind::Model;
        std::vector<AskedModel> models;
    };

    // The figure with the request of each model, its textures looked for in the folders given or in the
    // folder of its own model. Refuses a figure without models, and a name that does not make a path of the
    // cache.
    [[nodiscard]] static nexum::core::Result<AskedFigure> Ask(FigureRequest figure);
    [[nodiscard]] static nexum::core::Result<AskedModel> AskModel(FigureModel model);
    // The figure becomes the one asked, and its first model starts loading.
    void Start(AskedFigure figure);
    // Gives the next model of the queue to the loader, which is Idle, and writes to the log where its
    // textures are looked for. A loader that refuses it fails the figure.
    void StartNextModel();
    // The loader is done: the model it loaded is kept, or given back when another figure waits for its turn.
    // A model that did not load fails its figure, and the figure that waited starts loading. Gives whether
    // the figure opened.
    [[nodiscard]] bool TakeLoaded();
    // The figure asked could not be opened: gives back what it loaded, forgets the rest of its queue, writes
    // to the log why, and keeps it for Failure.
    void FailFigure(std::string reason);
    // The figure of m_name could not be opened: writes to the log why, and keeps it for Failure.
    void Fail(std::string reason);
    // Gives the models loaded back to the loader, and forgets the rest of the queue.
    void GiveFigureBack() noexcept;

    nexum::asset_loading::ModelLoader* m_loader;
    nexum::debug::Logger* m_log;
    // The figure asked last that does not wait: open, loading its models, or that could not be opened.
    std::string m_name;
    FigureKind m_kind = FigureKind::Model;
    // Its models, in their order: those from m_next on did not start loading yet.
    std::vector<AskedModel> m_queue;
    std::size_t m_next = 0;
    // Its models that loaded, in their order.
    std::vector<nexum::asset_loading::LoadedModel> m_loaded;
    bool m_open = false;
    // The model that the loader loads, or loaded last.
    std::string m_loadingModel;
    // The figure asked while the loader loads a model of the figure before, which starts loading when that
    // load ends.
    std::optional<AskedFigure> m_waiting;
    std::optional<OpenFailure> m_failure;
    // From the start of the loading of the first model of the figure.
    nexum::time::MonotonicClock m_loadingClock;
};

} // namespace mu::viewer
