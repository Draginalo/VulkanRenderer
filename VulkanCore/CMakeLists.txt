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

target_include_directories(VulkanCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

# Adds vulcan libraries
target_link_libraries(VulkanCore PRIVATE Vulkan::Vulkan)

# Adds glm, glfw, and external header libraries
target_link_libraries(VulkanCore PUBLIC glfw glm IMGUI utility_includes)