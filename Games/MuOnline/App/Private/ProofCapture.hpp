#pragma once

#include "Mu/App/ClientOptions.hpp"
#include "Nexum/Debug/Logger.hpp"

namespace mu::app {

// MuClient --capture FILE (CA-07 of specs/0000-fundacao/spec.md): starts the video and the GPU without any
// window, draws the proof scene and writes it to the PNG file. Returns the exit code of the client: 0 when
// the file was written, 1 otherwise, with the reason in the log. Only the development build has it (INV-19).
[[nodiscard]] int RunProofCapture(const ClientOptions& options, nexum::debug::Logger& log);

// MuClient --capture FILE --authoring (CA-18 of slice 4): the same, with the model viewer. Without --model,
// it draws the proof scene of the viewer, the puppet of its own, with --tools, the tools of the viewer over
// it (CA-15 of slice 5), with the data of the characters that it reads first, as the window does, from the
// folder data next to the program (ReadDataOfCharacters, CA-13 of slice 6), and with --parts, the puppet in
// parts over a skeleton (CA-07 of slice 6); with --cache and --model, it opens the cache and finds the model
// before the video starts, as the window of the viewer does, and draws that model (its capture stays outside
// the repository, INV-17). Returns 0 when the file was written, 1 otherwise, with the reason in the log. The
// options went through ParseClientOptions, with --capture and --authoring.
[[nodiscard]] int RunViewerCapture(const ClientOptions& options, nexum::debug::Logger& log);

// MuClient --capture FILE --authoring --map (CA-17 of slice 8): the same, with the map tool over its proof
// scene (Mu/MapTool/MapCapture.hpp), which has a map, a session and names of its own, so no file is read: not
// a cache, nor the data of the characters, nor the arrangement of the windows. With --ground, it is the
// ground by itself (Mu/MapTool/GroundCapture.hpp): of a proof scene of its own (CA-23 of slice 10), or, with
// --cache, of the first map of the cache (CA-20), over the cell of --at or the middle of the map: the cache
// is opened before the video starts, and the image of a map of the game stays outside the repository
// (INV-17). Returns 0 when the file was written, 1 otherwise, with the reason in the log.
[[nodiscard]] int RunMapCapture(const ClientOptions& options, nexum::debug::Logger& log);

} // namespace mu::app
