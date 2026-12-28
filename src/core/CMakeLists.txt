# Facade used by the UI. It runs the engine process and does not link UPX.
add_library(core STATIC core.cpp process.cpp pe.cpp safety.cpp)
target_include_directories(core PUBLIC include)
if(MSVC)
    target_compile_options(core PRIVATE /W4 /utf-8)
else()
    target_compile_options(core PRIVATE -Wall -Wextra)
endif()
