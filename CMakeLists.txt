cmake_minimum_required(VERSION 3.20)
project(NppVaultSync LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 静态链接 VC++ 运行库 (/MT)，确保单 DLL 独立运行
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(NppVaultSync SHARED
    src/PluginMain.cpp
)
target_include_directories(NppVaultSync PRIVATE sdk src)
target_compile_definitions(NppVaultSync PRIVATE UNICODE _UNICODE NOMINMAX)
