cmake_minimum_required(VERSION 3.16)
project(SuperDash360 CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    # Programa com janela (a dash), sem janela preta de terminal.
    add_executable(SuperDash360 WIN32
        src/gui.cpp
        src/dash.cpp
    )
    target_include_directories(SuperDash360 PRIVATE src)
    target_link_libraries(SuperDash360 PRIVATE xinput shell32 gdi32 gdiplus winmm)
    if(MSVC)
        target_compile_options(SuperDash360 PRIVATE /utf-8)
    endif()
    set_target_properties(SuperDash360 PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    )
    # O botao verde (play) do Visual Studio abre a dash, nao os testes.
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        PROPERTY VS_STARTUP_PROJECT SuperDash360)
endif()

# Testes automaticos do nucleo (programa de terminal, separado da dash).
add_executable(superdash-testes
    src/testes.cpp
    src/dash.cpp
)
target_include_directories(superdash-testes PRIVATE src)
if(MSVC)
    target_compile_options(superdash-testes PRIVATE /utf-8)
endif()
