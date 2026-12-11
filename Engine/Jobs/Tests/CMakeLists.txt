# CA-07 of slice 4: the workers, the queue of jobs, the queue of completions and the stop with jobs in the queue.
nexum_add_tests(nexum_jobs_tests
    SOURCES JobSystemTest.cpp
    DEPS Nexum::Jobs)
