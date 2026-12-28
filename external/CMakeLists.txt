add_subdirectory(imgui)
add_subdirectory(ImGuizmo)
target_link_libraries(imguizmo PUBLIC ImGui)

set(YYJSON_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(YYJSON_BUILD_DOCS  OFF CACHE BOOL "" FORCE)
set(YYJSON_BUILD_MISC  OFF CACHE BOOL "" FORCE)
add_subdirectory(yyjson)
