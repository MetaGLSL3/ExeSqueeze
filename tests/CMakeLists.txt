add_executable(core_test core_test.cpp)
target_link_libraries(core_test PRIVATE core)
add_executable(safety_test safety_test.cpp)
target_link_libraries(safety_test PRIVATE core)
add_subdirectory(sample)

# Same UTF-8 / long-path opt-in as the engine (see src/core/host.manifest): these harnesses call
# the safety and PE-reading code directly, on paths the engine process never sees.
set(HOST_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/../src/core/host.manifest")
if(MSVC)
    target_sources(core_test PRIVATE "${HOST_MANIFEST}")
    target_sources(safety_test PRIVATE "${HOST_MANIFEST}")
else()
    add_library(host_manifest OBJECT "${CMAKE_CURRENT_SOURCE_DIR}/../src/core/host.rc")
    target_link_libraries(core_test PRIVATE host_manifest)
    target_link_libraries(safety_test PRIVATE host_manifest)
endif()

if(MINGW)
    target_link_options(core_test PRIVATE -static -municode)
    target_link_options(safety_test PRIVATE -static -municode)
    target_link_options(sample PRIVATE -static)
endif()
add_test(NAME core_roundtrip
         COMMAND core_test $<TARGET_FILE:upx> $<TARGET_FILE:sample>)
add_test(NAME file_safety
         COMMAND safety_test $<TARGET_FILE:upx> $<TARGET_FILE:sample>)
