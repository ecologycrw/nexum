nexum_add_library(nexum_core
    ALIAS Nexum::Core
    SOURCES
        Private/Assert.cpp
        Private/ByteReader.cpp
        Private/ByteWriter.cpp
        Private/FrameArena.cpp
        Private/Image.cpp
        Private/Rgba8.cpp
        Private/Sha256.cpp
        Private/Utf8.cpp
        Private/Version.cpp
    PUBLIC_DEPS tl::expected glm::glm-header-only)

# The options of GLM, the same for every file that sees Nexum/Core/Math.hpp (the header explains each one). They
# are public, because two files compiled with different options would see two definitions of the same type.
target_compile_definitions(nexum_core PUBLIC
    GLM_FORCE_EXPLICIT_CTOR
    GLM_FORCE_CTOR_INIT
    GLM_FORCE_XYZW_ONLY
    GLM_FORCE_QUAT_DATA_XYZW)

target_compile_definitions(nexum_core PRIVATE
    NEXUM_ENGINE_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    NEXUM_ENGINE_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    NEXUM_ENGINE_VERSION_PATCH=${PROJECT_VERSION_PATCH})

# NEXUM_ASSERT is on in the development build and off in the player build (Nexum/Core/Assert.hpp). The
# definition is public, so every target that uses the macro sees the same value.
target_compile_definitions(nexum_core PUBLIC NEXUM_ASSERTS_ENABLED=$<BOOL:${NEXUM_AUTHORING}>)

add_subdirectory(Tests)
