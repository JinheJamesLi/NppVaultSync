cmake_minimum_required(VERSION 3.20)
project(Wuxianben LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(Wuxianben WIN32
    src/main.cpp
    src/app.rc
)

target_include_directories(Wuxianben PRIVATE src)
target_compile_definitions(Wuxianben PRIVATE UNICODE _UNICODE NOMINMAX)

if(MSVC)
    set_property(TARGET Wuxianben PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_link_options(Wuxianben PRIVATE /ENTRY:wWinMainCRTStartup)
endif()

target_link_libraries(Wuxianben PRIVATE
    comctl32
    comdlg32
    bcrypt
    crypt32
    shell32
    ole32
    uuid
    user32
    gdi32
)
