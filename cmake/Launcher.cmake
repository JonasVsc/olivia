get_property(multi GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT multi AND NOT CMAKE_BUILD_TYPE)
    message(FATAL_ERROR "Choose a CMAKE_BUILD_TYPE for Olivia Launcher (for example Debug)")
endif()

set(launcher_dir "${OLIVIA_ROOT}/src/launcher")
add_library(olivia_projects STATIC
    "${launcher_dir}/launcher.c" "${launcher_dir}/files.c" "${launcher_dir}/process.c")
olivia_c23(olivia_projects)
target_include_directories(olivia_projects PUBLIC "${launcher_dir}")

# Separate builds for different checkouts, generators and compilers.
string(SHA256 toolchain "${OLIVIA_ROOT}|${CMAKE_GENERATOR}|${CMAKE_GENERATOR_PLATFORM}|${CMAKE_GENERATOR_TOOLSET}|${CMAKE_GENERATOR_INSTANCE}|${CMAKE_C_COMPILER}|${CMAKE_C_COMPILER_VERSION}")
string(SUBSTRING "${toolchain}" 0 16 toolchain)
target_compile_definitions(olivia_projects PRIVATE
    OLIVIA_CHECKOUT="${OLIVIA_ROOT}" OLIVIA_CMAKE="${CMAKE_COMMAND}"
    OLIVIA_GENERATOR="${CMAKE_GENERATOR}" OLIVIA_COMPILER="${CMAKE_C_COMPILER}"
    OLIVIA_PLATFORM="${CMAKE_GENERATOR_PLATFORM}" OLIVIA_TOOLSET="${CMAKE_GENERATOR_TOOLSET}"
    OLIVIA_INSTANCE="${CMAKE_GENERATOR_INSTANCE}"
    OLIVIA_TOOLCHAIN="${toolchain}" OLIVIA_CONFIG="$<CONFIG>" OLIVIA_MULTI=$<BOOL:${multi}>)

if(WIN32)
    add_executable(olivia_launcher WIN32 "${launcher_dir}/ui_win.c" "${launcher_dir}/native_win.c")
    target_compile_definitions(olivia_launcher PRIVATE UNICODE _UNICODE)
    target_link_libraries(olivia_launcher PRIVATE comctl32 user32 gdi32 ole32 shell32 uuid)
    if(MINGW)
        target_link_options(olivia_launcher PRIVATE -municode)
        target_sources(olivia_launcher PRIVATE "${launcher_dir}/launcher.rc")
    endif()
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(gtk REQUIRED IMPORTED_TARGET gtk+-3.0>=3.24)
    pkg_check_modules(glib REQUIRED IMPORTED_TARGET glib-2.0)
    target_link_libraries(olivia_projects PRIVATE PkgConfig::glib)
    add_executable(olivia_launcher "${launcher_dir}/ui_linux.c" "${launcher_dir}/native_linux.c")
    target_link_libraries(olivia_launcher PRIVATE PkgConfig::gtk)
endif()
olivia_c23(olivia_launcher)

olivia_add_ui("${OLIVIA_ROOT}")
add_library(olivia_launcher_screen STATIC
    "${launcher_dir}/screen.c" "${OLIVIA_ROOT}/src/ui/controls.c" "${OLIVIA_ROOT}/src/ui/text.c")
olivia_c23(olivia_launcher_screen)
target_link_libraries(olivia_launcher_screen PUBLIC olivia_ui olivia_projects)
target_link_libraries(olivia_launcher PRIVATE olivia_launcher_screen)

if(BUILD_TESTING)
    add_executable(test_launcher tests/launcher.c tests/launcher_fixture.c)
    olivia_c23(test_launcher)
    target_link_libraries(test_launcher PRIVATE olivia_projects)
    add_test(NAME olivia_launcher COMMAND test_launcher)

    add_executable(test_launcher_screen tests/launcher_screen.c tests/launcher_fixture.c)
    olivia_c23(test_launcher_screen)
    target_link_libraries(test_launcher_screen PRIVATE olivia_launcher_screen)
    add_test(NAME olivia_launcher_screen COMMAND test_launcher_screen)
endif()
if(MSVC)
    target_compile_options(olivia_projects PRIVATE /utf-8)
    target_compile_options(olivia_launcher PRIVATE /utf-8)
    target_compile_options(olivia_launcher_screen PRIVATE /utf-8)
    if(BUILD_TESTING)
        target_compile_options(test_launcher PRIVATE /utf-8)
        target_compile_options(test_launcher_screen PRIVATE /utf-8)
    endif()
endif()
