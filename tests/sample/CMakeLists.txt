cmake_minimum_required(VERSION 3.20)
project(sample C)
# Static runtime: a self-contained file, large enough to be compressible
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
add_executable(sample main.c)
