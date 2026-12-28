# ExeSqueeze.Engine: the upstream UPX target, unmodified sources and flags,
# with our own entry point, output name and manifest.
set(UPX_DIR "${PROJECT_SOURCE_DIR}/third_party/upx")
set(UPX_CONFIG_CMAKE_DISABLE_TEST ON)
set(UPX_CONFIG_CMAKE_DISABLE_INSTALL ON)
set(UPX_CONFIG_DISABLE_GITREV ON)
add_subdirectory("${UPX_DIR}" "${PROJECT_BINARY_DIR}/upx")

# Rename the UPX command-line entry point without touching the source
set_source_files_properties("${UPX_DIR}/src/main.cpp"
    TARGET_DIRECTORY upx
    PROPERTIES COMPILE_DEFINITIONS "main=upx_cli_main")

target_sources(upx PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/engine_main.cpp")
set_target_properties(upx PROPERTIES
    OUTPUT_NAME "ExeSqueeze.Engine"
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

# UTF-8 code page and long path support
if(MSVC)
    target_sources(upx PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/engine.manifest")
else()
    # Separate target: windres must not receive the C/C++ flags of upx
    add_library(engine_manifest OBJECT engine.rc)
    target_link_libraries(upx engine_manifest)
    target_link_options(upx PRIVATE -static)
endif()
