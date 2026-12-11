# The workers of the engine: N = cores - 1 threads, from 1 to 8, the queue of jobs and the queue of completions
# that the main thread reads at every frame (docs/ARCHITECTURE.md, "Threads e filas"; IV.3 of the reference spec).
nexum_add_library(nexum_jobs
    ALIAS Nexum::Jobs
    SOURCES
        Private/JobSystem.cpp
    PUBLIC_DEPS Nexum::Core
    PRIVATE_DEPS Threads::Threads)

add_subdirectory(Tests)
