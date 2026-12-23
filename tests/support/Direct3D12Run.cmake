# The second run of a test program of the memory of the frames that uses the graphics card (P-0051). The
# developer's computer draws with Vulkan, and the Windows machines of the CI with Direct3D 12, so on Windows CTest
# runs the program again as <program>_direct3d12, with Vulkan hidden. The Vulkan loader finds no driver when its
# list of drivers names only a file that does not exist, as in the test
# muclient_falls_back_to_direct3d12_without_vulkan (Games/MuOnline/App/CMakeLists.txt), and the device falls to
# Direct3D 12. NEXUM_EXPECTED_GPU_BACKEND makes a case of the program check that it did
# (Nexum/TestSupport/ExpectedGpuBackend.hpp). On Linux and macOS, the function adds nothing.
function(nexum_add_direct3d12_run program)
    if(NOT WIN32)
        return()
    endif()
    set(no_vulkan_driver "${CMAKE_CURRENT_BINARY_DIR}/no-vulkan-driver/none.json")
    add_test(NAME ${program}_direct3d12 COMMAND ${program})
    set(environment
        "VK_DRIVER_FILES=${no_vulkan_driver}"
        "VK_ICD_FILENAMES=${no_vulkan_driver}"
        "NEXUM_EXPECTED_GPU_BACKEND=direct3d12")
    set_tests_properties(${program}_direct3d12 PROPERTIES ENVIRONMENT "${environment}")
endfunction()
