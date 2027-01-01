#include <doctest/doctest.h>

#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/App/ClientOptions.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Render/GpuBackend.hpp"

using mu::BuildKind;
using mu::app::ClientOptions;
using mu::app::ClientUsage;
using mu::app::MakeSessionOptions;
using mu::app::ParseClientOptions;
using mu::app::ServerAddress;
using nexum::gridrpg::GridCell;
using nexum::render::GpuBackend;

namespace {

// The command line of MuClient with these options after the name of the program.
nexum::core::Result<ClientOptions> Parse(std::initializer_list<std::string_view> options,
                                         BuildKind build = BuildKind::Development) {
    std::vector<std::string_view> arguments{"MuClient"};
    arguments.insert(arguments.end(), options.begin(), options.end());
    return ParseClientOptions(arguments, build);
}

template <typename Value>
std::string ErrorOf(const nexum::core::Result<Value>& result) {
    REQUIRE_FALSE(result.has_value());
    return result.error().message;
}

// The way to the world with these options after --connect and --account.
nexum::core::Result<ClientOptions> ParseOnline(std::initializer_list<std::string_view> options) {
    std::vector<std::string_view> arguments{"MuClient", "--connect", "127.0.0.1:44406", "--account", "test0"};
    arguments.insert(arguments.end(), options.begin(), options.end());
    return ParseClientOptions(arguments, BuildKind::Development);
}

} // namespace

TEST_CASE("without options, the client runs until the window closes, with the backend order of the system") {
    const auto options = Parse({});
    REQUIRE(options.has_value());
    CHECK_FALSE(options->showVersion);
    CHECK_FALSE(options->frameLimit.has_value());
    CHECK_FALSE(options->gpuBackend.has_value());
}

TEST_CASE("an empty command line, without even the name of the program, gives the same options") {
    const auto options = ParseClientOptions({}, BuildKind::Development);
    REQUIRE(options.has_value());
    CHECK_FALSE(options->frameLimit.has_value());
    CHECK_FALSE(options->capturePath.has_value());
}

TEST_CASE("--version alone asks for the version") {
    const auto options = Parse({"--version"});
    REQUIRE(options.has_value());
    CHECK(options->showVersion);
}

TEST_CASE("--frames takes the number of frames, from 1 to 4294967295") {
    CHECK(Parse({"--frames", "300"})->frameLimit == 300U);
    CHECK(Parse({"--frames", "1"})->frameLimit == 1U);
    CHECK(Parse({"--frames", "4294967295"})->frameLimit == 4294967295U);
}

TEST_CASE("[0000-CA-06] --gpu-driver forces a backend, and an unknown name gives a clear error") {
    CHECK(Parse({"--gpu-driver", "vulkan"})->gpuBackend == GpuBackend::Vulkan);
    CHECK(Parse({"--gpu-driver", "direct3d12"})->gpuBackend == GpuBackend::Direct3D12);
    CHECK(Parse({"--gpu-driver", "metal"})->gpuBackend == GpuBackend::Metal);
    CHECK(ErrorOf(Parse({"--gpu-driver", "glide"})) ==
          "unknown GPU driver 'glide': use vulkan, direct3d12 or metal");
    CHECK(ErrorOf(Parse({"--gpu-driver", "Vulkan"})) ==
          "unknown GPU driver 'Vulkan': use vulkan, direct3d12 or metal");
}

TEST_CASE("the options may come in any order") {
    const auto options = Parse({"--gpu-driver", "direct3d12", "--frames", "5"});
    REQUIRE(options.has_value());
    CHECK(options->frameLimit == 5U);
    CHECK(options->gpuBackend == GpuBackend::Direct3D12);
}

TEST_CASE("--frames refuses anything but a whole number from 1 to 4294967295") {
    for (const std::string_view value :
         {"0", "-1", "+5", "abc", "12x", " 5", "5 ", "", "1.5", "4294967296", "99999999999999999999"}) {
        CAPTURE(value);
        CHECK(ErrorOf(Parse({"--frames", value})) ==
              "--frames needs a whole number from 1 to 4294967295, not '" + std::string(value) + "'");
    }
}

TEST_CASE("an option without its value is refused") {
    CHECK(ErrorOf(Parse({"--frames"})) == "--frames needs a value");
    CHECK(ErrorOf(Parse({"--frames", "3", "--gpu-driver"})) == "--gpu-driver needs a value");
}

TEST_CASE("an option given twice is refused") {
    CHECK(ErrorOf(Parse({"--frames", "3", "--frames", "4"})) == "--frames was given twice");
    CHECK(ErrorOf(Parse({"--gpu-driver", "vulkan", "--gpu-driver", "metal"})) ==
          "--gpu-driver was given twice");
}

TEST_CASE("unknown options are refused, and so is --version with other options") {
    CHECK(ErrorOf(Parse({"--unknown"})) == "unknown option '--unknown'");
    CHECK(ErrorOf(Parse({"--frames=300"})) == "unknown option '--frames=300'");
    CHECK(ErrorOf(Parse({"300"})) == "unknown option '300'");
    CHECK(ErrorOf(Parse({"--version", "--frames", "3"})) == "--version comes alone, without other options");
    CHECK(ErrorOf(Parse({"--version", "--version"})) == "--version comes alone, without other options");
}

TEST_CASE("[0000-CA-07] --capture takes the PNG file of the proof scene, with or without --gpu-driver") {
    const auto options = Parse({"--capture", "scene.png"});
    REQUIRE(options.has_value());
    CHECK(options->capturePath == "scene.png");
    CHECK_FALSE(options->frameLimit.has_value());

    const auto forced = Parse({"--gpu-driver", "vulkan", "--capture", "out/scene.png"});
    REQUIRE(forced.has_value());
    CHECK(forced->capturePath == "out/scene.png");
    CHECK(forced->gpuBackend == GpuBackend::Vulkan);
}

TEST_CASE("--capture draws without a window, so it refuses --frames, an empty path and a second --capture") {
    const std::string withFrames = "--capture draws one scene without a window, so it comes without --frames";
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--frames", "3"})) == withFrames);
    CHECK(ErrorOf(Parse({"--frames", "3", "--capture", "a.png"})) == withFrames);
    CHECK(ErrorOf(Parse({"--capture", ""})) == "--capture needs the path of a PNG file");
    CHECK(ErrorOf(Parse({"--capture"})) == "--capture needs a value");
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--capture", "b.png"})) == "--capture was given twice");
}

TEST_CASE("the player build refuses --capture and reads its other options as before (INV-19)") {
    CHECK(ErrorOf(Parse({"--capture", "scene.png"}, BuildKind::Player)) ==
          "--capture exists only in the development build");
    CHECK(ErrorOf(Parse({"--capture"}, BuildKind::Player)) ==
          "--capture exists only in the development build");
    const auto options = Parse({"--frames", "300", "--gpu-driver", "metal"}, BuildKind::Player);
    REQUIRE(options.has_value());
    CHECK(options->frameLimit == 300U);
    CHECK(options->gpuBackend == GpuBackend::Metal);
}

TEST_CASE("only the usage of the development build shows --capture") {
    CHECK(ClientUsage(BuildKind::Development).find("--capture FILE.png") != std::string_view::npos);
    CHECK(ClientUsage(BuildKind::Player).find("--capture") == std::string_view::npos);
    CHECK(ClientUsage(BuildKind::Player).starts_with("Usage: MuClient [--frames N]"));
}

TEST_CASE(
    "--connect and --account take the way to the world, with the first server and character of each list") {
    const auto options = Parse({"--connect", "127.0.0.1:44406", "--account", "test0"});
    REQUIRE(options.has_value());
    CHECK(options->Online());
    CHECK(options->connectServer == ServerAddress{.host = "127.0.0.1", .port = 44406});
    CHECK(options->account == "test0");
    CHECK_FALSE(options->serverId.has_value());
    CHECK_FALSE(options->character.has_value());
    CHECK_FALSE(options->worldSeconds.has_value());
    CHECK_FALSE(Parse({})->Online());
}

TEST_CASE("the way to the world takes the server, the character and the seconds in the world, in any order") {
    const auto options = Parse({"--world-seconds", "180", "--character", "test0Dk", "--server", "2",
                                "--frames", "10", "--account", "test1", "--connect", "localhost:55901"});
    REQUIRE(options.has_value());
    CHECK(options->connectServer == ServerAddress{.host = "localhost", .port = 55901});
    CHECK(options->account == "test1");
    CHECK(options->serverId == 2U);
    CHECK(options->character == "test0Dk");
    CHECK(options->worldSeconds == 180U);
    CHECK(options->frameLimit == 10U);

    CHECK(ParseOnline({"--server", "0"})->serverId == 0U);
    CHECK(ParseOnline({"--server", "65535"})->serverId == 65535U);
    CHECK(ParseOnline({"--world-seconds", "4294967295"})->worldSeconds == 4294967295U);
}

TEST_CASE("--connect needs HOST:PORT, with a port from 1 to 65535") {
    for (const std::string_view value :
         {"127.0.0.1", "127.0.0.1:", ":44406", "127.0.0.1:0", "127.0.0.1:65536", "127.0.0.1:+1",
          "127.0.0.1: 1", "127.0.0.1:44406x", "::1:44406", ""}) {
        CAPTURE(value);
        CHECK(ErrorOf(Parse({"--connect", value, "--account", "test0"})) ==
              "--connect needs HOST:PORT, such as 127.0.0.1:44406, not '" + std::string(value) + "'");
    }
    CHECK(Parse({"--connect", "127.0.0.1:65535", "--account", "test0"})->connectServer->port == 65535U);
    CHECK(Parse({"--connect", "127.0.0.1:1", "--account", "test0"})->connectServer->port == 1U);
}

TEST_CASE("--account takes a name of 1 to 10 bytes, the longest the login holds") {
    CHECK(Parse({"--connect", "127.0.0.1:44406", "--account", "abcdefghij"})->account == "abcdefghij");
    CHECK(ErrorOf(Parse({"--connect", "127.0.0.1:44406", "--account", "abcdefghijk"})) ==
          "--account needs a name of 1 to 10 bytes, not 'abcdefghijk'");
    CHECK(ErrorOf(Parse({"--connect", "127.0.0.1:44406", "--account", ""})) ==
          "--account needs a name of 1 to 10 bytes, not ''");
}

TEST_CASE("--server, --character and --world-seconds refuse what they cannot use") {
    for (const std::string_view value : {"-1", "65536", "x", "", " 1", "1.0"}) {
        CAPTURE(value);
        CHECK(ErrorOf(ParseOnline({"--server", value})) ==
              "--server needs a whole number from 0 to 65535, not '" + std::string(value) + "'");
    }
    CHECK(ErrorOf(ParseOnline({"--character", ""})) == "--character needs the name of a character");
    for (const std::string_view value : {"0", "-5", "4294967296", "1m", ""}) {
        CAPTURE(value);
        CHECK(ErrorOf(ParseOnline({"--world-seconds", value})) ==
              "--world-seconds needs a whole number from 1 to 4294967295, not '" + std::string(value) + "'");
    }
}

TEST_CASE("each option of the way to the world comes once") {
    CHECK(ErrorOf(ParseOnline({"--connect", "127.0.0.1:44406"})) == "--connect was given twice");
    CHECK(ErrorOf(ParseOnline({"--account", "test1"})) == "--account was given twice");
    CHECK(ErrorOf(ParseOnline({"--server", "1", "--server", "2"})) == "--server was given twice");
    CHECK(ErrorOf(ParseOnline({"--character", "a", "--character", "b"})) == "--character was given twice");
    CHECK(ErrorOf(ParseOnline({"--world-seconds", "1", "--world-seconds", "2"})) ==
          "--world-seconds was given twice");
}

TEST_CASE("the options of the way to the world come with --connect, and --connect never with --capture") {
    CHECK(ErrorOf(Parse({"--connect", "127.0.0.1:44406"})) ==
          "--connect needs --account, the account of the login");
    CHECK(ErrorOf(Parse({"--account", "test0"})) == "--account comes with --connect, the Connect Server");
    CHECK(ErrorOf(Parse({"--server", "1"})) == "--server comes with --connect, the Connect Server");
    CHECK(ErrorOf(Parse({"--character", "test0Dk"})) ==
          "--character comes with --connect, the Connect Server");
    CHECK(ErrorOf(Parse({"--world-seconds", "60"})) ==
          "--world-seconds comes with --connect, the Connect Server");
    CHECK(ErrorOf(ParseOnline({"--capture", "scene.png"})) ==
          "--capture draws one scene without a window, so it comes without --connect");
}

TEST_CASE(
    "[0001-CA-12] the password never comes on the command line, and the usage says where it comes from") {
    CHECK(ErrorOf(ParseOnline({"--password", "test0"})) == "unknown option '--password'");
    for (const BuildKind build : {BuildKind::Development, BuildKind::Player}) {
        CHECK(ClientUsage(build).find("--connect HOST:PORT --account NAME") != std::string_view::npos);
        CHECK(ClientUsage(build).find("the password of the account is typed in the terminal") !=
              std::string_view::npos);
    }
}

TEST_CASE(
    "[0002-CA-08] --record takes the file of the recording on the way to the world, and --server-version "
    "the text of its header") {
    const auto recorded = ParseOnline({"--record", "build/session.mucap"});
    REQUIRE(recorded.has_value());
    CHECK(recorded->recordPath == "build/session.mucap");
    CHECK_FALSE(recorded->serverVersion.has_value());
    CHECK(recorded->Online());

    const auto named = ParseOnline({"--server-version", "OpenMU 0.10.1", "--record", "a.mucap"});
    REQUIRE(named.has_value());
    CHECK(named->serverVersion == "OpenMU 0.10.1");
    // The header of the recording holds texts of up to 64 bytes.
    const std::string longest(64, 'v');
    CHECK(ParseOnline({"--record", "a.mucap", "--server-version", longest})->serverVersion == longest);
    const std::string tooLong(65, 'v');
    CHECK(ErrorOf(ParseOnline({"--record", "a.mucap", "--server-version", tooLong})) ==
          "--server-version needs a text of 1 to 64 bytes, not '" + tooLong + "'");
    CHECK(ErrorOf(ParseOnline({"--record", "a.mucap", "--server-version", ""})) ==
          "--server-version needs a text of 1 to 64 bytes, not ''");

    CHECK(ErrorOf(ParseOnline({"--record", ""})) == "--record needs the path of a .mucap file");
    CHECK(ErrorOf(ParseOnline({"--record"})) == "--record needs a value");
    CHECK(ErrorOf(ParseOnline({"--record", "a.mucap", "--record", "b.mucap"})) == "--record was given twice");
    CHECK(ErrorOf(ParseOnline({"--record", "a.mucap", "--server-version", "a", "--server-version", "b"})) ==
          "--server-version was given twice");
}

TEST_CASE("[0002-CA-08] --record comes with --connect, and --server-version with --record") {
    CHECK(ErrorOf(Parse({"--record", "a.mucap"})) == "--record comes with --connect, the Connect Server");
    CHECK(ErrorOf(Parse({"--record", "a.mucap", "--frames", "5"})) ==
          "--record comes with --connect, the Connect Server");
    const std::string withoutRecord = "--server-version comes with --record, the file of the recording";
    CHECK(ErrorOf(ParseOnline({"--server-version", "OpenMU 0.10.1"})) == withoutRecord);
    CHECK(ErrorOf(Parse({"--server-version", "OpenMU 0.10.1"})) == withoutRecord);
    CHECK(ErrorOf(Parse({"--replay", "a.mucap", "--server-version", "OpenMU 0.10.1"})) == withoutRecord);
}

TEST_CASE("[0002-CA-08] --replay takes the file of a recording, alone or with --frames and --gpu-driver") {
    const auto alone = Parse({"--replay", "Tests/Recordings/openmu-two-players.mucap"});
    REQUIRE(alone.has_value());
    CHECK(alone->replayPath == "Tests/Recordings/openmu-two-players.mucap");
    CHECK_FALSE(alone->Online());

    const auto drawn = Parse({"--frames", "100", "--replay", "a.mucap", "--gpu-driver", "vulkan"});
    REQUIRE(drawn.has_value());
    CHECK(drawn->replayPath == "a.mucap");
    CHECK(drawn->frameLimit == 100U);
    CHECK(drawn->gpuBackend == GpuBackend::Vulkan);

    CHECK(ErrorOf(Parse({"--replay", ""})) == "--replay needs the path of a .mucap file");
    CHECK(ErrorOf(Parse({"--replay"})) == "--replay needs a value");
    CHECK(ErrorOf(Parse({"--replay", "a.mucap", "--replay", "b.mucap"})) == "--replay was given twice");
}

TEST_CASE("[0002-CA-08] --replay comes without the options of the way to the world, --record and --capture") {
    const std::vector<std::vector<std::string_view>> others{
        {"--connect", "127.0.0.1:44406"}, {"--account", "test0"},    {"--server", "1"},
        {"--character", "test0Dk"},       {"--world-seconds", "60"}, {"--record", "b.mucap"},
        {"--capture", "scene.png"},
    };
    for (const auto& other : others) {
        CAPTURE(other.front());
        std::vector<std::string_view> arguments{"MuClient", "--replay", "a.mucap"};
        arguments.insert(arguments.end(), other.begin(), other.end());
        CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) ==
              "--replay plays a recording without a server, so it comes without " +
                  std::string(other.front()));
    }
    // The whole way to the world, with the recording: the first of them is named.
    CHECK(ErrorOf(ParseOnline({"--record", "b.mucap", "--replay", "a.mucap"})) ==
          "--replay plays a recording without a server, so it comes without --connect");
}

TEST_CASE("[0002-CA-08] the player build refuses --record, --server-version and --replay, and its usage has "
          "none of them") {
    for (const std::string_view option : {"--record", "--server-version", "--replay"}) {
        CAPTURE(option);
        const std::string refused = std::string(option) + " exists only in the development build";
        CHECK(ErrorOf(Parse({option, "a.mucap"}, BuildKind::Player)) == refused);
        CHECK(ErrorOf(Parse({option}, BuildKind::Player)) == refused);
        CHECK(ClientUsage(BuildKind::Player).find(option) == std::string_view::npos);
    }
    CHECK(
        ErrorOf(ParseClientOptions(std::vector<std::string_view>{"MuClient", "--connect", "127.0.0.1:44406",
                                                                 "--account", "test0", "--record", "a.mucap"},
                                   BuildKind::Player)) == "--record exists only in the development build");

    const std::string_view development = ClientUsage(BuildKind::Development);
    CHECK(development.find("[--record FILE.mucap [--server-version TEXT]]") != std::string_view::npos);
    CHECK(development.find("MuClient --replay FILE.mucap") != std::string_view::npos);
}

TEST_CASE(
    "[0004-CA-15] --authoring opens the model viewer of --model from --cache, with the folders of --textures "
    "in their order") {
    const auto viewer = Parse({"--authoring", "--cache", "cache/mu", "--model", "Monster/Monster01"});
    REQUIRE(viewer.has_value());
    CHECK(viewer->authoring);
    CHECK(viewer->cachePath == "cache/mu");
    CHECK(viewer->model == "Monster/Monster01");
    CHECK(viewer->textureFolders.empty());
    CHECK_FALSE(viewer->Online());
    CHECK_FALSE(Parse({})->authoring);

    const auto folders =
        Parse({"--textures", "Monster", "--frames", "120", "--model", "item/wing01", "--textures",
               "Item/Texture", "--authoring", "--gpu-driver", "vulkan", "--cache", "c"});
    REQUIRE(folders.has_value());
    CHECK(folders->textureFolders == std::vector<std::string>{"textures/monster", "textures/item/texture"});
    CHECK(folders->frameLimit == 120U);
    CHECK(folders->gpuBackend == GpuBackend::Vulkan);
    // The same folder twice is looked for twice, which changes nothing.
    CHECK(Parse({"--authoring", "--cache", "c", "--model", "m", "--textures", "a", "--textures", "a"})
              ->textureFolders.size() == 2);
}

TEST_CASE("[0004-CA-15] --model and --textures take names that make paths of the cache, and --cache a path") {
    const auto modelNamed = [](std::string_view name) {
        return Parse({"--authoring", "--cache", "c", "--model", name});
    };
    CHECK(ErrorOf(modelNamed("../m")) == "--model needs the name of a model in the cache: the model "
                                         "models/../m.nxmodel has the part .. at its "
                                         "byte 7");
    CHECK(ErrorOf(modelNamed("c:/m")) == "--model needs the name of a model in the cache: the model "
                                         "models/c:/m.nxmodel has the character : at "
                                         "its byte 8");
    CHECK(ErrorOf(modelNamed("")) == "--model needs the name of a model, such as monster/monster01, not ''");
    CHECK(ErrorOf(modelNamed("monster/")) ==
          "--model needs the name of a model, such as monster/monster01, not 'monster/'");
    CHECK(modelNamed("player")->model == "player");

    // The viewer, with one more option after it.
    const auto viewerWith = [](std::string_view option, std::string_view value) {
        return Parse({"--authoring", "--cache", "c", "--model", "m", option, value});
    };
    CHECK(ErrorOf(viewerWith("--textures", "..")) == "--textures needs the name of a folder of textures in "
                                                     "the cache: the folder of textures textures/.. has "
                                                     "the part .. at its byte 9");
    CHECK(ErrorOf(viewerWith("--textures", "")) == "--textures needs the name of a folder of textures in the "
                                                   "cache: the folder of textures textures/ has "
                                                   "an empty part at its byte 9");
    CHECK(ErrorOf(Parse({"--authoring", "--model", "m", "--cache", ""})) ==
          "--cache needs the path of the folder of the cache");

    CHECK(ErrorOf(viewerWith("--model", "n")) == "--model was given twice");
    CHECK(ErrorOf(viewerWith("--cache", "d")) == "--cache was given twice");
    CHECK(ErrorOf(Parse({"--authoring", "--authoring", "--cache", "c", "--model", "m"})) ==
          "--authoring was given twice");
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--model"})) == "--model needs a value");
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--model", "m", "--textures"})) ==
          "--textures needs a value");
}

TEST_CASE(
    "[0004-CA-15] --authoring needs --cache, and --cache, --model and --textures come with --authoring") {
    CHECK(ErrorOf(Parse({"--authoring"})) == "--authoring needs --cache, the folder of the converted cache");
    CHECK(ErrorOf(Parse({"--authoring", "--model", "m"})) ==
          "--authoring needs --cache, the folder of the converted cache");
    CHECK(ErrorOf(Parse({"--authoring", "--textures", "t"})) ==
          "--authoring needs --cache, the folder of the converted cache");
    CHECK(ErrorOf(Parse({"--cache", "c", "--model", "m"})) ==
          "--cache comes with --authoring, the model viewer");
    CHECK(ErrorOf(Parse({"--model", "m"})) == "--model comes with --authoring, the model viewer");
    CHECK(ErrorOf(Parse({"--textures", "t", "--frames", "3"})) ==
          "--textures comes with --authoring, the model viewer");
}

TEST_CASE("[0005-CA-13] --authoring opens the viewer without a model when --model is missing") {
    const auto empty = Parse({"--authoring", "--cache", "cache/mu"});
    REQUIRE(empty.has_value());
    CHECK(empty->authoring);
    CHECK(empty->cachePath == "cache/mu");
    CHECK_FALSE(empty->model.has_value());
    CHECK(empty->textureFolders.empty());
    CHECK_FALSE(empty->capturePath.has_value());

    // The folders of textures serve the models the viewer opens while it runs.
    const auto folders = Parse({"--textures", "Monster", "--authoring", "--cache", "c", "--frames", "30"});
    REQUIRE(folders.has_value());
    CHECK_FALSE(folders->model.has_value());
    CHECK(folders->textureFolders == std::vector<std::string>{"textures/monster"});
    CHECK(folders->frameLimit == 30U);

    // The rest of the rules of the viewer stay: the cache, and the options that come with --authoring.
    CHECK(ErrorOf(Parse({"--authoring", "--textures", "t"})) ==
          "--authoring needs --cache, the folder of the converted cache");
    CHECK(ErrorOf(Parse({"--cache", "c"})) == "--cache comes with --authoring, the model viewer");
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c"}, BuildKind::Player)) ==
          "--authoring exists only in the development build");

    const std::string_view development = ClientUsage(BuildKind::Development);
    CHECK(development.find("MuClient --authoring --cache FOLDER [--model NAME] [--textures NAME]...") !=
          std::string_view::npos);
    CHECK(development.find("Without --model, the viewer opens without a model") != std::string_view::npos);
}

TEST_CASE("[0005-CA-08] --user-folder takes the folder of the arrangement of the tools, with --authoring and "
          "without --capture") {
    const auto given = Parse({"--authoring", "--cache", "c", "--user-folder", "layout folder"});
    REQUIRE(given.has_value());
    CHECK(given->userFolder == "layout folder");
    // Without it, the window keeps the arrangement in the user folder of the program.
    const auto missing = Parse({"--authoring", "--cache", "c"});
    REQUIRE(missing.has_value());
    CHECK_FALSE(missing->userFolder.has_value());

    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--user-folder", ""})) ==
          "--user-folder needs the path of a folder");
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--user-folder", "a", "--user-folder", "b"})) ==
          "--user-folder was given twice");
    CHECK(ErrorOf(Parse({"--user-folder", "a"})) == "--user-folder comes with --authoring, the model viewer");
    // The capture draws without a window, and keeps no arrangement.
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--user-folder", "a"})) ==
          "--capture draws one scene without a window, which keeps no arrangement, so it comes without "
          "--user-folder");
    CHECK(ErrorOf(Parse(
              {"--capture", "a.png", "--authoring", "--cache", "c", "--model", "m", "--user-folder", "a"})) ==
          "--capture draws one scene without a window, which keeps no arrangement, so it comes without "
          "--user-folder");

    CHECK(ErrorOf(Parse({"--user-folder", "a"}, BuildKind::Player)) ==
          "--user-folder exists only in the development build");
    CHECK(ClientUsage(BuildKind::Player).find("--user-folder") == std::string_view::npos);
    CHECK(ClientUsage(BuildKind::Development).find("[--user-folder FOLDER]") != std::string_view::npos);
}

TEST_CASE("[0004-CA-15] --authoring comes without --connect, --replay and --record") {
    const std::vector<std::vector<std::string_view>> others{
        {"--connect", "127.0.0.1:44406", "--account", "test0"},
        {"--replay", "a.mucap"},
        {"--connect", "127.0.0.1:44406", "--account", "test0", "--record", "a.mucap"},
        {"--record", "a.mucap"},
    };
    const std::vector<std::string_view> named{"--connect", "--replay", "--connect", "--record"};
    for (std::size_t index = 0; index < others.size(); ++index) {
        CAPTURE(others[index].front());
        std::vector<std::string_view> arguments{"MuClient", "--authoring", "--cache", "c", "--model", "m"};
        arguments.insert(arguments.end(), others[index].begin(), others[index].end());
        CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) ==
              "--authoring opens the model viewer without a server, so it comes without " +
                  std::string(named[index]));
    }
    // The viewer is named before the options it is missing.
    CHECK(ErrorOf(Parse({"--authoring", "--replay", "a.mucap"})) ==
          "--authoring opens the model viewer without a server, so it comes without --replay");
}

TEST_CASE(
    "[0004-CA-18] --capture with --authoring takes the proof scene of the viewer, or a model of the cache") {
    const auto proof = Parse({"--capture", "proof.png", "--authoring"});
    REQUIRE(proof.has_value());
    CHECK(proof->authoring);
    CHECK(proof->capturePath == "proof.png");
    CHECK_FALSE(proof->cachePath.has_value());
    CHECK_FALSE(proof->model.has_value());
    CHECK(proof->textureFolders.empty());

    const auto model = Parse({"--authoring", "--cache", "c", "--model", "monster/monster01", "--textures",
                              "monster", "--capture", "model.png", "--gpu-driver", "vulkan"});
    REQUIRE(model.has_value());
    CHECK(model->capturePath == "model.png");
    CHECK(model->cachePath == "c");
    CHECK(model->model == "monster/monster01");
    CHECK(model->textureFolders == std::vector<std::string>{"textures/monster"});

    // A model of the cache needs both the cache and the model: the window may open without a model, but the
    // capture draws one (CA-13 of slice 5).
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--model", "m"})) ==
          "--authoring needs --cache, the folder of the converted cache");
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--cache", "c"})) ==
          "--capture draws one model of the cache, so it needs --model, the name of the model in the cache");
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--cache", "c", "--textures", "t"})) ==
          "--capture draws one model of the cache, so it needs --model, the name of the model in the cache");
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--textures", "t"})) ==
          "--authoring needs --cache, the folder of the converted cache");
    // The capture draws one scene, without a server.
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--frames", "3"})) ==
          "--capture draws one scene without a window, so it comes without --frames");
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--replay", "a.mucap"})) ==
          "--authoring opens the model viewer without a server, so it comes without --replay");
    // The options of the viewer still come with --authoring.
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--cache", "c", "--model", "m"})) ==
          "--cache comes with --authoring, the model viewer");
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring"}, BuildKind::Player)) ==
          "--capture exists only in the development build");

    const std::string_view development = ClientUsage(BuildKind::Development);
    CHECK(development.find("[--authoring [--cache FOLDER --model NAME [--textures NAME]... | --tools]]") !=
          std::string_view::npos);
}

TEST_CASE(
    "[0004-CA-15] the player build refuses --authoring, --cache, --model and --textures, and its usage has "
    "none of them") {
    for (const std::string_view option : {"--authoring", "--cache", "--model", "--textures"}) {
        CAPTURE(option);
        const std::string refused = std::string(option) + " exists only in the development build";
        CHECK(ErrorOf(Parse({option, "a"}, BuildKind::Player)) == refused);
        CHECK(ErrorOf(Parse({option}, BuildKind::Player)) == refused);
        CHECK(ErrorOf(Parse({"--frames", "3", option, "a"}, BuildKind::Player)) == refused);
        CHECK(ClientUsage(BuildKind::Player).find(option) == std::string_view::npos);
    }
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--model", "m"}, BuildKind::Player)) ==
          "--authoring exists only in the development build");

    const std::string_view development = ClientUsage(BuildKind::Development);
    CHECK(development.find("MuClient --authoring --cache FOLDER [--model NAME] [--textures NAME]...") !=
          std::string_view::npos);
}

TEST_CASE(
    "[0001-CA-12] the session gets the options and the password, refused empty or too long without a trace") {
    const auto options = Parse(
        {"--connect", "10.0.0.5:44406", "--account", "test0", "--server", "1", "--character", "test0Dk"});
    REQUIRE(options.has_value());
    const auto session = MakeSessionOptions(*options, "test0");
    REQUIRE(session.has_value());
    CHECK(session->connectServerHost == "10.0.0.5");
    CHECK(session->connectServerPort == 44406);
    CHECK(session->account == "test0");
    CHECK(session->password == "test0");
    CHECK(session->serverId == 1U);
    CHECK(session->character == "test0Dk");

    // Without --server and --character, the session chooses the first of each list.
    const auto defaults = MakeSessionOptions(*ParseOnline({}), "test0");
    REQUIRE(defaults.has_value());
    CHECK_FALSE(defaults->serverId.has_value());
    CHECK(defaults->character.empty());

    // The login holds at most 20 bytes of password (section 6.6 of the protocol spec).
    CHECK(MakeSessionOptions(*options, std::string(20, 'p')).has_value());
    const std::string refused = ErrorOf(MakeSessionOptions(*options, std::string(21, 'q')));
    CHECK(refused == "the password has more than 20 bytes, and the login holds no more");
    CHECK(refused.find('q') == std::string::npos);
    CHECK(ErrorOf(MakeSessionOptions(*options, "")) == "the password is empty");
    CHECK(ErrorOf(MakeSessionOptions(ClientOptions{}, "test0")) ==
          "the way to the world needs --connect and --account");
}

TEST_CASE(
    "[0005-CA-15] --tools captures the proof scene of the viewer with the tools of the viewer over it") {
    const auto tools = Parse({"--capture", "shell.png", "--authoring", "--tools"});
    REQUIRE(tools.has_value());
    CHECK(tools->tools);
    CHECK(tools->authoring);
    CHECK(tools->capturePath == "shell.png");
    CHECK_FALSE(tools->cachePath.has_value());
    CHECK_FALSE(tools->model.has_value());
    // In any order, and without it, the capture of the viewer as in slice 4.
    CHECK(Parse({"--tools", "--authoring", "--capture", "shell.png"}).has_value());
    const auto without = Parse({"--capture", "viewer.png", "--authoring"});
    REQUIRE(without.has_value());
    CHECK_FALSE(without->tools);
    CHECK_FALSE(Parse({})->tools);
}

TEST_CASE(
    "[0005-CA-15] --tools comes with --authoring and --capture, once, and without a model of the cache") {
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--tools"})) ==
          "--tools comes with --authoring, the model viewer");
    CHECK(ErrorOf(Parse({"--tools"})) == "--tools comes with --authoring, the model viewer");
    // The window always shows the tools.
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--tools"})) ==
          "--tools draws the tools over the proof scene of the viewer in a capture, so it comes with "
          "--capture; "
          "the window always shows them");
    const std::vector<std::pair<std::vector<std::string_view>, std::string_view>> cacheOptions{
        {{"--cache", "c", "--model", "m"}, "--cache"},
        {{"--model", "m"}, "--model"},
        {{"--textures", "t"}, "--textures"},
    };
    for (const auto& [options, named] : cacheOptions) {
        CAPTURE(named);
        std::vector<std::string_view> arguments{"MuClient", "--capture", "a.png", "--authoring", "--tools"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) ==
              "--tools draws the proof scene of the viewer, a model of its own, so it comes without " +
                  std::string(named));
    }
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--tools", "--tools"})) ==
          "--tools was given twice");

    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--tools"}, BuildKind::Player)) ==
          "--capture exists only in the development build");
    CHECK(ErrorOf(Parse({"--tools"}, BuildKind::Player)) == "--tools exists only in the development build");
    CHECK(ClientUsage(BuildKind::Player).find("--tools") == std::string_view::npos);
    CHECK(ClientUsage(BuildKind::Development).find("| --tools]") != std::string_view::npos);
}

TEST_CASE("[0006-CA-07] --parts captures the puppet of the proof scene of the viewer in parts") {
    const auto parts = Parse({"--capture", "parts.png", "--authoring", "--parts"});
    REQUIRE(parts.has_value());
    CHECK(parts->parts);
    CHECK_FALSE(parts->tools);
    CHECK(parts->authoring);
    CHECK(parts->capturePath == "parts.png");
    CHECK_FALSE(parts->cachePath.has_value());
    CHECK_FALSE(parts->model.has_value());
    // In any order, and without it, the capture of the viewer as in slice 4.
    CHECK(Parse({"--parts", "--authoring", "--capture", "parts.png"}).has_value());
    const auto without = Parse({"--capture", "viewer.png", "--authoring"});
    REQUIRE(without.has_value());
    CHECK_FALSE(without->parts);
    CHECK_FALSE(Parse({})->parts);
}

TEST_CASE("[0006-CA-07] --parts comes with --authoring and --capture, once, without a model of the cache and "
          "without --tools") {
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--parts"})) ==
          "--parts comes with --authoring, the model viewer");
    CHECK(ErrorOf(Parse({"--parts"})) == "--parts comes with --authoring, the model viewer");
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--parts"})) ==
          "--parts draws the proof scene of the viewer in parts in a capture, so it comes with --capture");
    const std::vector<std::pair<std::vector<std::string_view>, std::string_view>> otherScenes{
        {{"--cache", "c", "--model", "m"}, "--cache"},
        {{"--model", "m"}, "--model"},
        {{"--textures", "t"}, "--textures"},
        {{"--tools"}, "--tools"},
    };
    for (const auto& [options, named] : otherScenes) {
        CAPTURE(named);
        std::vector<std::string_view> arguments{"MuClient", "--capture", "a.png", "--authoring", "--parts"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) ==
              "--parts draws the proof scene of the viewer in parts, a model of its own without the tools, "
              "so it comes without " +
                  std::string(named));
    }
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--parts", "--parts"})) ==
          "--parts was given twice");

    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--parts"}, BuildKind::Player)) ==
          "--capture exists only in the development build");
    CHECK(ErrorOf(Parse({"--parts"}, BuildKind::Player)) == "--parts exists only in the development build");
    CHECK(ClientUsage(BuildKind::Player).find("--parts") == std::string_view::npos);
    CHECK(ClientUsage(BuildKind::Development).find("MuClient --capture FILE.png --authoring --parts") !=
          std::string_view::npos);
}

TEST_CASE("[0008-CA-15] --map opens the map tool with --authoring and --cache, and takes the options of any "
          "window of the tools") {
    const auto map = Parse({"--authoring", "--map", "--cache", "cache/mu"});
    REQUIRE_MESSAGE(map.has_value(), (map ? "" : map.error().message));
    CHECK(map->map);
    CHECK(map->authoring);
    CHECK(map->cachePath == "cache/mu");
    CHECK_FALSE(map->userFolder.has_value());
    CHECK_FALSE(map->Online());

    const auto whole = Parse({"--gpu-driver", "vulkan", "--cache", "c", "--frames", "30", "--map",
                              "--user-folder", "layout folder", "--authoring"});
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(whole->map);
    CHECK(whole->frameLimit == 30);
    CHECK(whole->gpuBackend == GpuBackend::Vulkan);
    CHECK(whole->userFolder == "layout folder");

    // Without it, --authoring opens the model viewer, as before.
    const auto viewer = Parse({"--authoring", "--cache", "c"});
    REQUIRE(viewer.has_value());
    CHECK_FALSE(viewer->map);
    CHECK(ClientUsage(BuildKind::Development).find("MuClient --authoring --map --cache FOLDER") !=
          std::string_view::npos);
}

TEST_CASE("[0008-CA-15] --map comes once, without a value, with --authoring and with --cache") {
    CHECK(ErrorOf(Parse({"--map"})) ==
          "--map opens the map tool of the authoring mode, so it comes with --authoring");
    // It is named before the other options that --authoring is missing for.
    CHECK(ErrorOf(Parse({"--cache", "c", "--map"})) ==
          "--map opens the map tool of the authoring mode, so it comes with --authoring");
    CHECK(ErrorOf(Parse({"--authoring", "--map"})) ==
          "--map needs --cache, the folder of the converted cache");
    CHECK(ErrorOf(Parse({"--authoring", "--map", "--cache", "c", "--map"})) == "--map was given twice");
    CHECK(ErrorOf(Parse({"--authoring", "--map", "World1", "--cache", "c"})) == "unknown option 'World1'");
}

TEST_CASE("[0008-CA-15] --map refuses the options of the model viewer, each one by its name") {
    const std::string viewer = "--map opens the map tool in place of the model viewer, so it comes without ";
    const std::vector<std::pair<std::vector<std::string_view>, std::string>> refused{
        {{"--model", "m"}, viewer + "--model"},
        {{"--textures", "t"}, viewer + "--textures"},
        {{"--tools"}, viewer + "--tools"},
        {{"--parts"}, viewer + "--parts"},
        // With a session and with a capture too.
        {{"--replay", "a.mucap", "--model", "m"}, viewer + "--model"},
        {{"--capture", "a.png", "--model", "m"}, viewer + "--model"},
        {{"--capture", "a.png", "--textures", "t"}, viewer + "--textures"},
        {{"--capture", "a.png", "--tools"}, viewer + "--tools"},
        {{"--capture", "a.png", "--parts"}, viewer + "--parts"},
    };
    for (const auto& [options, reason] : refused) {
        CAPTURE(options.front());
        // The option is named with the cache and without it.
        for (const bool withCache : {true, false}) {
            CAPTURE(withCache);
            std::vector<std::string_view> arguments{"MuClient", "--authoring", "--map"};
            if (withCache) {
                arguments.insert(arguments.end(), {"--cache", "c"});
            }
            arguments.insert(arguments.end(), options.begin(), options.end());
            CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) == reason);
        }
    }
}

TEST_CASE("[0008-CA-15] --map takes a session, live, recorded or replayed, with every option of it") {
    const auto live =
        Parse({"--authoring", "--map", "--cache", "c", "--connect", "127.0.0.1:44406", "--account", "test0"});
    REQUIRE_MESSAGE(live.has_value(), (live ? "" : live.error().message));
    CHECK(live->map);
    CHECK(live->Online());
    CHECK(live->connectServer == ServerAddress{.host = "127.0.0.1", .port = 44406});
    CHECK(live->account == "test0");
    CHECK_FALSE(live->recordPath.has_value());
    CHECK_FALSE(live->replayPath.has_value());

    const auto whole = Parse({"--record",
                              "a.mucap",
                              "--connect",
                              "127.0.0.1:44406",
                              "--server",
                              "2",
                              "--map",
                              "--character",
                              "test0Dk",
                              "--world-seconds",
                              "60",
                              "--cache",
                              "c",
                              "--server-version",
                              "OpenMU 0.10.1",
                              "--account",
                              "test0",
                              "--authoring",
                              "--frames",
                              "30",
                              "--user-folder",
                              "u"});
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(whole->map);
    CHECK(whole->Online());
    CHECK(whole->serverId == 2);
    CHECK(whole->character == "test0Dk");
    CHECK(whole->worldSeconds == 60U);
    CHECK(whole->recordPath == "a.mucap");
    CHECK(whole->serverVersion == "OpenMU 0.10.1");
    CHECK(whole->frameLimit == 30U);
    CHECK(whole->userFolder == "u");

    const auto replay = Parse({"--authoring", "--map", "--cache", "c", "--replay", "a.mucap", "--frames",
                               "30", "--user-folder", "u"});
    REQUIRE_MESSAGE(replay.has_value(), (replay ? "" : replay.error().message));
    CHECK(replay->map);
    CHECK_FALSE(replay->Online());
    CHECK(replay->replayPath == "a.mucap");

    CHECK(ClientUsage(BuildKind::Development).find("| --replay FILE.mucap]") != std::string_view::npos);
}

TEST_CASE("[0008-CA-15] with --map, the options of a session keep their rules among themselves, each refusal "
          "with the reason that it has without the tool") {
    const std::string replay = "--replay plays a recording without a server, so it comes without ";
    const std::string connect = " comes with --connect, the Connect Server";
    const std::string version = "--server-version comes with --record, the file of the recording";
    const std::vector<std::pair<std::vector<std::string_view>, std::string>> refused{
        {{"--connect", "127.0.0.1:44406"}, "--connect needs --account, the account of the login"},
        {{"--account", "test0"}, "--account" + connect},
        {{"--server", "1"}, "--server" + connect},
        {{"--character", "test0Dk"}, "--character" + connect},
        {{"--world-seconds", "5"}, "--world-seconds" + connect},
        {{"--record", "a.mucap"}, "--record" + connect},
        {{"--record", "a.mucap", "--server-version", "OpenMU"}, "--record" + connect},
        {{"--server-version", "OpenMU"}, version},
        {{"--connect", "127.0.0.1:44406", "--account", "test0", "--server-version", "OpenMU"}, version},
        {{"--replay", "a.mucap", "--server-version", "OpenMU"}, version},
        {{"--replay", "a.mucap", "--connect", "127.0.0.1:44406", "--account", "test0"}, replay + "--connect"},
        {{"--replay", "a.mucap", "--account", "test0"}, replay + "--account"},
        {{"--replay", "a.mucap", "--server", "1"}, replay + "--server"},
        {{"--replay", "a.mucap", "--character", "test0Dk"}, replay + "--character"},
        {{"--replay", "a.mucap", "--world-seconds", "5"}, replay + "--world-seconds"},
        {{"--replay", "a.mucap", "--record", "b.mucap"}, replay + "--record"},
        {{"--replay", "a.mucap", "--replay", "b.mucap"}, "--replay was given twice"},
        {{"--password", "test0"}, "unknown option '--password'"},
    };
    for (const auto& [options, reason] : refused) {
        CAPTURE(reason);
        for (const bool withMap : {true, false}) {
            CAPTURE(withMap);
            std::vector<std::string_view> arguments{"MuClient"};
            if (withMap) {
                arguments.insert(arguments.end(), {"--authoring", "--map", "--cache", "c"});
            }
            arguments.insert(arguments.end(), options.begin(), options.end());
            CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) == reason);
        }
    }
    // The cache is still needed.
    CHECK(ErrorOf(Parse({"--authoring", "--map", "--replay", "a.mucap"})) ==
          "--map needs --cache, the folder of the converted cache");
}

TEST_CASE("[0008-CA-15] without --map, --authoring refuses a session as before") {
    CHECK(ErrorOf(
              Parse({"--authoring", "--cache", "c", "--connect", "127.0.0.1:44406", "--account", "test0"})) ==
          "--authoring opens the model viewer without a server, so it comes without --connect");
    CHECK(ErrorOf(Parse({"--authoring", "--cache", "c", "--replay", "a.mucap"})) ==
          "--authoring opens the model viewer without a server, so it comes without --replay");
}

TEST_CASE("[0008-CA-15] the player build refuses --map, and its usage has no word of it") {
    const std::string refusal = "--map exists only in the development build";
    CHECK(ErrorOf(Parse({"--map"}, BuildKind::Player)) == refusal);
    CHECK(ErrorOf(Parse({"--connect", "127.0.0.1:44406", "--account", "test0", "--map"},
                        BuildKind::Player)) == refusal);
    CHECK(ErrorOf(Parse({"--map", "--authoring", "--cache", "c"}, BuildKind::Player)) == refusal);
    CHECK(ClientUsage(BuildKind::Player).find("--map") == std::string_view::npos);
}

TEST_CASE(
    "[0008-CA-17] --capture with --authoring and --map takes the proof scene of the map tool, without a "
    "cache") {
    const auto map = Parse({"--capture", "map.png", "--authoring", "--map"});
    REQUIRE_MESSAGE(map.has_value(), (map ? "" : map.error().message));
    CHECK(map->map);
    CHECK(map->authoring);
    CHECK(map->capturePath == "map.png");
    CHECK_FALSE(map->cachePath.has_value());
    CHECK_FALSE(map->Online());
    CHECK_FALSE(map->replayPath.has_value());

    const auto driver = Parse({"--map", "--gpu-driver", "vulkan", "--authoring", "--capture", "map.png"});
    REQUIRE_MESSAGE(driver.has_value(), (driver ? "" : driver.error().message));
    CHECK(driver->map);
    CHECK(driver->gpuBackend == GpuBackend::Vulkan);

    // Without it, the capture is the one of the viewer, as before.
    const auto viewer = Parse({"--capture", "viewer.png", "--authoring"});
    REQUIRE(viewer.has_value());
    CHECK_FALSE(viewer->map);
    CHECK(ClientUsage(BuildKind::Development).find("MuClient --capture FILE.png --authoring --map") !=
          std::string_view::npos);
}

TEST_CASE("[0008-CA-17] the capture of the map tool comes without a cache, a session, a folder of the "
          "arrangement and a number of frames, each refusal with its reason") {
    const std::string scene = "--capture draws one scene without a window, so it comes without ";
    const std::string connect = " comes with --connect, the Connect Server";
    const std::string cache = "--capture with --map draws the proof scene of the map tool, with a map of its "
                              "own, so it comes without --cache";
    const std::vector<std::pair<std::vector<std::string_view>, std::string>> refused{
        {{"--cache", "c"}, cache},
        {{"--cache", "c", "--replay", "a.mucap"}, cache},
        {{"--user-folder", "u"},
         "--capture draws one scene without a window, which keeps no arrangement, so it comes without "
         "--user-folder"},
        {{"--frames", "3"}, scene + "--frames"},
        {{"--connect", "127.0.0.1:44406", "--account", "test0"}, scene + "--connect"},
        {{"--connect", "127.0.0.1:44406", "--account", "test0", "--record", "a.mucap"}, scene + "--connect"},
        {{"--replay", "a.mucap"},
         "--replay plays a recording without a server, so it comes without --capture"},
        {{"--account", "test0"}, "--account" + connect},
        {{"--server", "1"}, "--server" + connect},
        {{"--character", "test0Dk"}, "--character" + connect},
        {{"--world-seconds", "5"}, "--world-seconds" + connect},
        {{"--record", "a.mucap"}, "--record" + connect},
        {{"--server-version", "OpenMU"}, "--server-version comes with --record, the file of the recording"},
    };
    for (const auto& [options, reason] : refused) {
        CAPTURE(options.front());
        std::vector<std::string_view> arguments{"MuClient", "--capture", "a.png", "--authoring", "--map"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) == reason);
    }
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--map"})) ==
          "--map opens the map tool of the authoring mode, so it comes with --authoring");
    CHECK(ErrorOf(Parse({"--authoring", "--map", "--capture"})) == "--capture needs a value");
}

TEST_CASE("[0008-CA-17] the player build refuses the capture of the map tool") {
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--map"}, BuildKind::Player)) ==
          "--capture exists only in the development build");
    CHECK(ErrorOf(Parse({"--authoring", "--map", "--capture", "a.png"}, BuildKind::Player)) ==
          "--authoring exists only in the development build");
    CHECK(ErrorOf(Parse({"--map", "--authoring", "--capture", "a.png"}, BuildKind::Player)) ==
          "--map exists only in the development build");
}

namespace {

// The map tool with a live session and these options after it.
nexum::core::Result<ClientOptions> ParseOnMap(const std::vector<std::string_view>& options) {
    std::vector<std::string_view> arguments{"MuClient",  "--authoring",     "--map",     "--cache", "c",
                                            "--connect", "127.0.0.1:44406", "--account", "test0"};
    arguments.insert(arguments.end(), options.begin(), options.end());
    return ParseClientOptions(arguments, BuildKind::Development);
}

} // namespace

TEST_CASE("[0009-CA-16] --walk takes a cell each time it is given, in the order given") {
    const auto none = ParseOnMap({});
    REQUIRE_MESSAGE(none.has_value(), (none ? "" : none.error().message));
    CHECK(none->walkPoints.empty());

    const auto one = ParseOnMap({"--walk", "135,125"});
    REQUIRE_MESSAGE(one.has_value(), (one ? "" : one.error().message));
    CHECK(one->walkPoints == std::vector<GridCell>{{.x = 135, .y = 125}});

    // The first and the last number of a cell, and a cell twice, also with other options between them.
    const auto round = ParseOnMap({"--walk", "255,0", "--walk", "0,255", "--world-seconds", "1800", "--walk",
                                   "255,0", "--record", "a.mucap"});
    REQUIRE_MESSAGE(round.has_value(), (round ? "" : round.error().message));
    CHECK(round->walkPoints ==
          std::vector<GridCell>{{.x = 255, .y = 0}, {.x = 0, .y = 255}, {.x = 255, .y = 0}});
    CHECK(round->worldSeconds == 1800U);
    CHECK(round->recordPath == "a.mucap");
    CHECK(ClientUsage(BuildKind::Development).find("[--walk X,Y]...") != std::string_view::npos);
}

TEST_CASE("[0009-CA-16] --walk takes up to 32 cells") {
    std::vector<std::string_view> options;
    for (int point = 0; point < 32; ++point) {
        options.insert(options.end(), {"--walk", "1,2"});
    }
    const auto most = ParseOnMap(options);
    REQUIRE_MESSAGE(most.has_value(), (most ? "" : most.error().message));
    CHECK(most->walkPoints.size() == 32);
    options.insert(options.end(), {"--walk", "3,4"});
    CHECK(ErrorOf(ParseOnMap(options)) == "--walk takes at most 32 cells, one each time it is given");
}

TEST_CASE("[0009-CA-16] --walk refuses a value that is not a cell") {
    for (const std::string_view value :
         {"",        ",",       "135",   "135,", ",125",     "135,125,1",    "256,0",
          "0,256",   "-1,5",    "5,-1",  "+1,5", "135, 125", " 135,125",     "135,125 ",
          "135;125", "135.125", "1.5,2", "x,y",  "0x1,2",    "99999999999,1"}) {
        CAPTURE(value);
        const std::string reason =
            "--walk needs a cell X,Y, with each number from 0 to 255, such as 135,125, not '" +
            std::string(value) + "'";
        CHECK(ErrorOf(ParseOnMap({"--walk", value})) == reason);
        // After a good one too.
        CHECK(ErrorOf(ParseOnMap({"--walk", "1,2", "--walk", value})) == reason);
    }
    CHECK(ErrorOf(ParseOnMap({"--walk"})) == "--walk needs a value");
}

TEST_CASE("[0009-CA-16] --walk comes with the map tool and a live session, each refusal with its reason") {
    const std::string map = "--walk has the character walk on the map tool, so it comes with --map";
    const std::string connect = "--walk needs --connect, the server where the character walks";
    const std::string replay =
        "--walk has the character walk, and in a replay it only repeats the recording, "
        "so it comes without --replay";
    const std::string capture = "--walk has the character of a session walk, and a capture has none, so it "
                                "comes without --capture";
    const std::vector<std::pair<std::vector<std::string_view>, std::string>> refused{
        {{}, map},
        {{"--connect", "127.0.0.1:44406", "--account", "test0"}, map},
        {{"--authoring", "--cache", "c"}, map},
        {{"--replay", "a.mucap"}, map},
        {{"--capture", "a.png"}, map},
        {{"--authoring", "--map", "--cache", "c"}, connect},
        {{"--authoring", "--map", "--cache", "c", "--account", "test0"}, connect},
        {{"--authoring", "--map", "--cache", "c", "--replay", "a.mucap"}, replay},
        {{"--authoring", "--map", "--capture", "a.png"}, capture},
        {{"--authoring", "--map", "--cache", "c", "--capture", "a.png", "--connect", "127.0.0.1:44406",
          "--account", "test0"},
         capture},
        // With all that it needs, the other options keep their reasons.
        {{"--map", "--cache", "c", "--connect", "127.0.0.1:44406", "--account", "test0"},
         "--map opens the map tool of the authoring mode, so it comes with --authoring"},
        {{"--authoring", "--map", "--connect", "127.0.0.1:44406", "--account", "test0"},
         "--map needs --cache, the folder of the converted cache"},
        {{"--authoring", "--map", "--cache", "c", "--connect", "127.0.0.1:44406"},
         "--connect needs --account, the account of the login"},
    };
    for (const auto& [options, reason] : refused) {
        CAPTURE(reason);
        // Before the other options and after them.
        std::vector<std::string_view> first{"MuClient", "--walk", "135,125"};
        first.insert(first.end(), options.begin(), options.end());
        CHECK(ErrorOf(ParseClientOptions(first, BuildKind::Development)) == reason);
        std::vector<std::string_view> last{"MuClient"};
        last.insert(last.end(), options.begin(), options.end());
        last.insert(last.end(), {"--walk", "135,125"});
        CHECK(ErrorOf(ParseClientOptions(last, BuildKind::Development)) == reason);
    }
}

TEST_CASE("[0009-CA-16] the player build refuses --walk, and its usage has no word of it") {
    const std::string refusal = "--walk exists only in the development build";
    CHECK(ErrorOf(Parse({"--walk", "135,125"}, BuildKind::Player)) == refusal);
    CHECK(ErrorOf(Parse({"--connect", "127.0.0.1:44406", "--account", "test0", "--walk", "135,125"},
                        BuildKind::Player)) == refusal);
    CHECK(ErrorOf(Parse({"--walk"}, BuildKind::Player)) == refusal);
    CHECK(ClientUsage(BuildKind::Player).find("--walk") == std::string_view::npos);
}

TEST_CASE("[0010-CA-20] --at takes the cell where the camera of the map tool starts") {
    const auto none = Parse({"--authoring", "--map", "--cache", "c"});
    REQUIRE_MESSAGE(none.has_value(), (none ? "" : none.error().message));
    CHECK_FALSE(none->at.has_value());
    CHECK_FALSE(none->ground);
    const auto one = Parse({"--authoring", "--map", "--cache", "c", "--at", "166,127"});
    REQUIRE_MESSAGE(one.has_value(), (one ? "" : one.error().message));
    CHECK(one->at == GridCell{.x = 166, .y = 127});
    CHECK(Parse({"--at", "255,0", "--authoring", "--map", "--cache", "c"})->at == GridCell{.x = 255, .y = 0});
    for (const std::string_view value :
         {"", "1", "1,", ",1", "256,1", "1,256", "-1,2", "1,2,3", "1, 2", "a,b"}) {
        CAPTURE(value);
        CHECK(ErrorOf(Parse({"--authoring", "--map", "--cache", "c", "--at", value})) ==
              "--at needs a cell X,Y, with each number from 0 to 255, such as 135,125, not '" +
                  std::string(value) + "'");
    }
    CHECK(ErrorOf(Parse({"--authoring", "--map", "--cache", "c", "--at", "1,2", "--at", "3,4"})) ==
          "--at was given twice");
    CHECK(ErrorOf(Parse({"--authoring", "--map", "--cache", "c", "--at"})) == "--at needs a value");
}

TEST_CASE("[0010-CA-20] --ground captures the ground of a map of the cache, over the cell of --at") {
    const auto ground =
        Parse({"--capture", "a.png", "--authoring", "--map", "--ground", "--cache", "c", "--at", "143,123"});
    REQUIRE_MESSAGE(ground.has_value(), (ground ? "" : ground.error().message));
    CHECK(ground->ground);
    CHECK(ground->capturePath == "a.png");
    CHECK(ground->cachePath == "c");
    CHECK(ground->at == GridCell{.x = 143, .y = 123});
    CHECK(Parse({"--ground", "--cache", "c", "--map", "--authoring", "--capture", "a.png"})->ground);
    CHECK(ErrorOf(Parse({"--capture", "a.png", "--authoring", "--map", "--ground", "--ground"})) ==
          "--ground was given twice");
    CHECK(ClientUsage(BuildKind::Development).find("[--ground [--cache FOLDER [--at X,Y]]]") !=
          std::string_view::npos);
}

TEST_CASE("[0010-CA-23] --ground without --cache captures the proof scene of the ground") {
    const auto ground = Parse({"--capture", "a.png", "--authoring", "--map", "--ground"});
    REQUIRE_MESSAGE(ground.has_value(), (ground ? "" : ground.error().message));
    CHECK(ground->ground);
    CHECK_FALSE(ground->cachePath.has_value());
    CHECK_FALSE(ground->at.has_value());
}

TEST_CASE("[0010-CA-20] --at and --ground come with the map tool, each refusal with its reason") {
    const std::string atMap = "--at says where the camera of the map tool looks, so it comes with --map";
    const std::string session = "--at says where the camera looks, and with a session it follows the "
                                "character, so it comes without ";
    const std::string atProof = "--at says where the camera over the ground looks, and a proof scene has a "
                                "place of its own, so with --capture it comes with --ground and --cache";
    const std::string groundMap = "--ground draws the ground of the map tool, so it comes with --map";
    const std::vector<std::pair<std::vector<std::string_view>, std::string>> refused{
        {{"--at", "1,2"}, atMap},
        {{"--at", "1,2", "--authoring", "--cache", "c"}, atMap},
        {{"--at", "1,2", "--capture", "a.png"}, atMap},
        {{"--at", "1,2", "--authoring", "--map", "--capture", "a.png"}, atProof},
        {{"--at", "1,2", "--authoring", "--map", "--ground", "--capture", "a.png"}, atProof},
        {{"--at", "1,2", "--authoring", "--map", "--cache", "c", "--connect", "127.0.0.1:44406", "--account",
          "test0"},
         session + "--connect"},
        {{"--at", "1,2", "--authoring", "--map", "--cache", "c", "--replay", "a.mucap"},
         session + "--replay"},
        {{"--at", "1,2", "--map", "--cache", "c"},
         "--map opens the map tool of the authoring mode, so it comes with --authoring"},
        {{"--at", "1,2", "--authoring", "--map"}, "--map needs --cache, the folder of the converted cache"},
        {{"--ground"}, groundMap},
        {{"--ground", "--capture", "a.png", "--authoring", "--cache", "c"}, groundMap},
        {{"--ground", "--authoring", "--map", "--cache", "c"},
         "--ground draws only the ground in a capture, so it comes with --capture; the window always shows "
         "it"},
        {{"--ground", "--authoring", "--map", "--capture", "a.png", "--cache", "c", "--user-folder", "u"},
         "--capture draws one scene without a window, which keeps no arrangement, so it comes without "
         "--user-folder"},
        {{"--ground", "--authoring", "--map", "--capture", "a.png", "--cache", "c", "--replay", "a.mucap"},
         "--replay plays a recording without a server, so it comes without --capture"},
    };
    for (const auto& [options, reason] : refused) {
        CAPTURE(reason);
        std::vector<std::string_view> arguments{"MuClient"};
        arguments.insert(arguments.end(), options.begin(), options.end());
        CHECK(ErrorOf(ParseClientOptions(arguments, BuildKind::Development)) == reason);
    }
}

TEST_CASE("[0010-CA-20] the player build refuses --at and --ground, and its usage has no word of them") {
    CHECK(ErrorOf(Parse({"--at", "1,2"}, BuildKind::Player)) == "--at exists only in the development build");
    CHECK(ErrorOf(Parse({"--ground"}, BuildKind::Player)) == "--ground exists only in the development build");
    CHECK(ClientUsage(BuildKind::Player).find("--at") == std::string_view::npos);
    CHECK(ClientUsage(BuildKind::Player).find("--ground") == std::string_view::npos);
}
