#STB_Image
set(UTILITY_INCLUDES_DIR "${PROJECT_SOURCE_DIR}/Utilities/include")

add_library(utility_includes INTERFACE)
target_include_directories(utility_includes SYSTEM INTERFACE ${UTILITY_INCLUDES_DIR})