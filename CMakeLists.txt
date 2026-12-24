cmake_minimum_required(VERSION 3.20)
project(HawkEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(HawkEngine WIN32
    main.cpp
    renderer.cpp
    renderer.h
    scene.h
    geometry.h
    hawk_math.h
)

if(MSVC)
    # Static C runtime: the exe needs no Visual C++ DLLs, which keeps it simple under Winlator.
    set_target_properties(HawkEngine PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded")
    target_compile_options(HawkEngine PRIVATE /W4 /permissive-)
    target_link_libraries(HawkEngine PRIVATE d3d11 dxgi d3dcompiler)
else()
    target_link_options(HawkEngine PRIVATE -static)
    target_link_libraries(HawkEngine PRIVATE d3d11 dxgi d3dcompiler_47)
endif()
