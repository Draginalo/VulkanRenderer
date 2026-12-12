cmake_minimum_required(VERSION 3.15)

# Finds vulcan header
find_package(Vulkan REQUIRED)

# Gets all source (cpp) files under the directory this file is in
file(
 GLOB_RECURSE VULKAN_CORE_SRC
 RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
 *.c *.cpp
)

add_library(VulkanCore STATIC "${VULKAN_CORE_SRC}" )

#Sets compiler warning settings
if (MSVC)
    message(STATUS "SETTING UP COMPILER CONFIGS FOR MSVC")

    set(COMPILE_OPTIONS
        $<$<CONFIG:Debug>:
            "/Wall" # Enable warnings (level 4; use Wall for highest)
            "/WX" # Warnings as errors
            "/Zc:__cplusplus" # CPP predefined macro is version
            "/Zc:preprocessor" # Preprocessor uses standard
            "/external:W0"
            "/external:anglebrackets"
            "/wd5045"
        >

        $<$<CONFIG:Release>:
            "/Wall" # Enable warnings (level 4; use Wall for highest)
            "/WX" # Warnings as errors
            "/external:W0"
            "/external:anglebrackets"
            "/Zc:__cplusplus" # CPP predefined macro is version
            "/Zc:preprocessor" # Preprocessor uses standard
            "/Zc:inline"
            "/wd4711" "/wd4710" "/wd4738" "/wd5045"
        >
    )

    target_compile_options(VulkanCore PRIVATE
        "${COMPILE_OPTIONS}"
    )
endif()

if(DEFINED ENV{CLION_IDE})
    message(STATUS "SETTING UP COMPILER CONFIGS FOR CLION")
    target_compile_options(VulkanCore PRIVATE
            "-Wall" # Enable warnings (level 4; use Wall for highest)
            "-Werror" # Warnings as errors
            "-external:W0"
            "-external:anglebrackets"
            "$<$<CXX_COMPILER_ID:MSVC>:/wd5054>")
endif ()

target_include_directories(VulkanCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Adds vulcan libraries
target_link_libraries(VulkanCore PRIVATE Vulkan::Vulkan)

# Adds glm, glfw, and external header libraries
target_link_libraries(VulkanCore PUBLIC glfw glm IMGUI utility_includes)