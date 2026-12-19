cmake_minimum_required(VERSION 3.19)

set(CMAKE_CONFIGURATION_TYPES Debug Release)

project(Spark LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Force static CRT (/MT) and disable CEF sandbox by default for clean Windows 7
# standalone execution and VS 2022 compatibility with CEF 109.
set(CEF_RUNTIME_LIBRARY_FLAG "/MT" CACHE STRING "MSVC runtime library flag" FORCE)
set(USE_SANDBOX OFF CACHE BOOL "Enable or disable use of the CEF sandbox" FORCE)

# Locate CEF binary distribution (defaults to ./cef in the repo root).
if(NOT DEFINED CEF_ROOT)
  set(CEF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/cef")
endif()
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")

file(TO_CMAKE_PATH "${CEF_ROOT}" CEF_ROOT)
find_package(CEF REQUIRED)

# Include libcef_dll_wrapper target from the CEF binary distribution.
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

# Common cross-platform sources.
set(SPARK_SRCS
  src/main.cpp
  src/browser_app.cpp
  src/browser_app.h
  src/browser_handler.cpp
  src/browser_handler.h
  src/settings_manager.cpp
  src/settings_manager.h
  src/tab_manager.cpp
  src/tab_manager.h
  src/adblocker.cpp
  src/adblocker.h
  src/platform_utils.cpp
  src/platform_utils.h
)

set(SPARK_TARGET "Spark")

if(NOT OS_MAC)
  ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")
endif()

SET_CEF_TARGET_OUT_DIR()

if(OS_WINDOWS)
  add_executable(${SPARK_TARGET} WIN32 ${SPARK_SRCS} win/spark.rc)
  add_dependencies(${SPARK_TARGET} libcef_dll_wrapper)

  # Apply CEF standard executable properties (/MT, /LARGEADDRESSAWARE,
  # _WIN32_WINNT=0x0601, /STACK:0x8000 on x86, /std:c++17).
  SET_EXECUTABLE_TARGET_PROPERTIES(${SPARK_TARGET})

  # Explicitly enforce Atom N270 & Windows 7 32-bit requirements on target.
  target_compile_definitions(${SPARK_TARGET} PRIVATE
    WINVER=0x0601
    _WIN32_WINNT=0x0601
  )
  target_compile_options(${SPARK_TARGET} PRIVATE
    $<$<STREQUAL:${PROJECT_ARCH},x86>:/arch:SSE2>
    $<$<CONFIG:Release>:/MT>
    $<$<CONFIG:Debug>:/MTd>
  )
  target_link_options(${SPARK_TARGET} PRIVATE
    /LARGEADDRESSAWARE
  )

  target_include_directories(${SPARK_TARGET} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(${SPARK_TARGET}
    libcef_lib
    libcef_dll_wrapper
    ${CEF_STANDARD_LIBS}
    psapi.lib
    shell32.lib
    ole32.lib
  )

  # Embed Windows 7 compatibility & Common-Controls v6 manifest.
  ADD_WINDOWS_MANIFEST("${CMAKE_CURRENT_SOURCE_DIR}/win" "Spark" "exe")

  # Copy CEF binaries, resources, and local UI assets to the output directory.
  COPY_FILES("${SPARK_TARGET}" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
  COPY_FILES("${SPARK_TARGET}" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")

  add_custom_command(
    TARGET ${SPARK_TARGET}
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CEF_TARGET_OUT_DIR}/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui.html"
            "${CEF_TARGET_OUT_DIR}/assets/ui.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/newtab.html"
            "${CEF_TARGET_OUT_DIR}/assets/newtab.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/settings.html"
            "${CEF_TARGET_OUT_DIR}/assets/settings.html"
    VERBATIM
  )
elseif(OS_LINUX)
  FIND_LINUX_LIBRARIES("gtk+-3.0 x11")

  add_executable(${SPARK_TARGET} ${SPARK_SRCS})
  SET_EXECUTABLE_TARGET_PROPERTIES(${SPARK_TARGET})
  add_dependencies(${SPARK_TARGET} libcef_dll_wrapper)

  target_include_directories(${SPARK_TARGET} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
  target_link_libraries(${SPARK_TARGET}
    libcef_lib
    libcef_dll_wrapper
    ${CEF_STANDARD_LIBS}
  )

  set_target_properties(${SPARK_TARGET} PROPERTIES
    INSTALL_RPATH "$ORIGIN"
    BUILD_WITH_INSTALL_RPATH TRUE
    RUNTIME_OUTPUT_DIRECTORY "${CEF_TARGET_OUT_DIR}"
  )

  COPY_FILES("${SPARK_TARGET}" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
  COPY_FILES("${SPARK_TARGET}" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")

  add_custom_command(
    TARGET ${SPARK_TARGET}
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CEF_TARGET_OUT_DIR}/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui.html"
            "${CEF_TARGET_OUT_DIR}/assets/ui.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/newtab.html"
            "${CEF_TARGET_OUT_DIR}/assets/newtab.html"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/settings.html"
            "${CEF_TARGET_OUT_DIR}/assets/settings.html"
    VERBATIM
  )
endif()

PRINT_CEF_CONFIG()
