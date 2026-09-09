# 2018 (c) Juan G. Victores, Bartek Łukawski, Stephen Sinclair
# CopyPolicy: RtMidi license.

# Set minimum CMake required version for this project.
cmake_minimum_required(VERSION 3.24 FATAL_ERROR)

# Define a C++ project.
project(RtMidi LANGUAGES CXX C)

# standards version
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Check for Jack (any OS)
find_library(JACK_LIB jack)
find_package(PkgConfig)
pkg_check_modules(jack jack)
if(JACK_LIB OR jack_FOUND)
  set(HAVE_JACK TRUE)
endif()

# Never select a host JACK installation when cross-compiling to WebAssembly.
if(EMSCRIPTEN)
  set(HAVE_JACK FALSE)
endif()

# Necessary for Windows
if(WIN32)
  set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

# Standard CMake options
set(_rtmidi_default_shared ON)
if(EMSCRIPTEN)
  set(_rtmidi_default_shared OFF)
endif()
option(BUILD_SHARED_LIBS "Build as shared library" ${_rtmidi_default_shared})

if (NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug;Release;RelWithDebInfo;MinSizeRel")
endif()
if(WINDOWS)
  set(CMAKE_DEBUG_POSTFIX d CACHE STRING "Postfix for debug version of library")
endif()

# Build Options
set(RTMIDI_TARGETNAME_UNINSTALL "rt_midi_uninstall" CACHE STRING "Name of 'uninstall' build target")
option(RTMIDI_BUILD_WEBMIDI_EXAMPLES "Include Web MIDI browser examples in the default build." OFF)

# API Options
option(RTMIDI_API_JACK "Compile with JACK support." ${HAVE_JACK})
option(RTMIDI_API_WINMM "Compile with WINMM support." ${WIN32})
option(RTMIDI_API_CORE "Compile with CoreMIDI support." ${APPLE})
option(RTMIDI_API_ALSA "Compile with ALSA support." ${ALSA})
option(RTMIDI_API_AMIDI "Compile with Android support." ${ANDROID})
option(RTMIDI_API_WEBMIDI "Compile with Web MIDI support." ${EMSCRIPTEN})

# Module options
option(RTMIDI_BUILD_MODULES "Build C++ modules for RtMidi" OFF)
option(RTMIDI_USE_NAMESPACE "Force usage of namespace rt::midi for modules" ON)

# Add -Wall if possible
if (CMAKE_COMPILER_IS_GNUCXX)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall")
endif (CMAKE_COMPILER_IS_GNUCXX)

# Add debug flags
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_definitions(-D__RTMIDI_DEBUG__)
  if (CMAKE_COMPILER_IS_GNUCXX)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Werror")
  endif (CMAKE_COMPILER_IS_GNUCXX)
endif ()

# Read libtool version info from configure.ac
set(R "m4_define\\(\\[lt_([a-z]+)\\], ([0-9]+)\\)")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/configure.ac" CONFIGAC
  REGEX ${R})
foreach(_S ${CONFIGAC})
  string(REGEX REPLACE ${R} "\\1" k ${_S})
  string(REGEX REPLACE ${R} "\\2" v ${_S})
  set(SO_${k} ${v})
endforeach()
math(EXPR SO_current_minus_age "${SO_current} - ${SO_age}")
set(SO_VER "${SO_current_minus_age}")
set(FULL_VER "${SO_current_minus_age}.${SO_age}.${SO_revision}")

# Read package version info from configure.ac
set(R "AC_INIT\\(RtMidi, ([0-9\\.]+),.*\\)")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/configure.ac" CONFIGAC
  REGEX ${R})
string(REGEX REPLACE ${R} "\\1" PACKAGE_VERSION ${CONFIGAC})

# Init variables
set(rtmidi_SOURCES RtMidi.cpp RtMidi.h rtmidi_c.cpp rtmidi_c.h)
set(LINKLIBS)
set(PUBLICLINKLIBS)
set(INCDIRS)
set(PKGCONFIG_REQUIRES)
set(LIBS_REQUIRES)
set(API_DEFS)
set(API_LIST)
set(PACKAGE_DEPENDENCIES)

# Tweak API-specific configuration.

# Jack
if(RTMIDI_API_JACK)
  if (NOT HAVE_JACK)
    message(FATAL_ERROR "Jack API requested but no Jack dev libraries found")
  endif()
  set(NEED_PTHREAD ON)
  list(APPEND PKGCONFIG_REQUIRES "jack")
  list(APPEND API_DEFS "-D__UNIX_JACK__")
  list(APPEND API_LIST "jack")
  if(jack_FOUND)
    list(APPEND LINKLIBS ${jack_LIBRARIES})
    list(APPEND INCDIRS ${jack_INCLUDEDIR})
  else()
    list(APPEND LINKLIBS ${JACK_LIB})
  endif()

  # Check for jack_port_rename
  include(CheckSymbolExists)
  set(tmp_CMAKE_REQUIRED_LIBRARIES ${CMAKE_REQUIRED_LIBRARIES})
  list(APPEND CMAKE_REQUIRED_LIBRARIES jack)
  check_symbol_exists(jack_port_rename ${jack_INCLUDEDIR}/jack/jack.h JACK_HAS_PORT_RENAME)
  set(CMAKE_REQUIRED_LIBRARIES ${tmp_CMAKE_REQUIRED_LIBRARIES})
  if(JACK_HAS_PORT_RENAME)
    list(APPEND API_DEFS "-DJACK_HAS_PORT_RENAME")
  endif()
endif()

# ALSA
if(RTMIDI_API_ALSA)
  find_package(ALSA)
  if(ALSA_FOUND)
    set(NEED_PTHREAD ON)
    list(APPEND INCDIRS ${ALSA_INCLUDE_DIR})
    list(APPEND LINKLIBS ALSA::ALSA)
    list(APPEND PKGCONFIG_REQUIRES "alsa")
    list(APPEND API_DEFS "-D__LINUX_ALSA__")
    list(APPEND API_LIST "alsa")
    list(APPEND PACKAGE_DEPENDENCIES "find_dependency(ALSA)")
  endif()
endif()

# WinMM
if(RTMIDI_API_WINMM)
  list(APPEND API_DEFS "-D__WINDOWS_MM__")
  list(APPEND API_LIST "winmm")
  list(APPEND LINKLIBS winmm)
endif()

# CoreMIDI
if(RTMIDI_API_CORE)
  find_library(CORESERVICES_LIB CoreServices)
  find_library(COREAUDIO_LIB CoreAudio)
  find_library(COREMIDI_LIB CoreMIDI)
  find_library(COREFOUNDATION_LIB CoreFoundation)
  list(APPEND API_DEFS "-D__MACOSX_CORE__")
  list(APPEND API_LIST "coremidi")
  list(APPEND LINKLIBS ${CORESERVICES_LIB} ${COREAUDIO_LIB} ${COREMIDI_LIB} ${COREFOUNDATION_LIB})
  list(APPEND LIBS_REQUIRES "-framework CoreServices -framework CoreAudio -framework CoreMIDI -framework CoreFoundation")
  list(APPEND LINKFLAGS "-Wl,-F/Library/Frameworks")
endif()

# Android AMIDI
if(RTMIDI_API_AMIDI)
  set(NEED_PTHREAD ON)
  set(JAVA_INCLUDE_PATH2 NotNeeded)
  set(JAVA_AWT_INCLUDE_PATH NotNeeded)
  find_package(JNI)
#  find_library(ALOG_LIB log android)
  list(APPEND API_DEFS "-D__AMIDI__")
  list(APPEND API_LIST "amidi")
  list(APPEND LINKLIBS log ${JNI_LIBRARIES} amidi)
endif()

# Web MIDI
if(RTMIDI_API_WEBMIDI)
  if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "RTMIDI_API_WEBMIDI requires an Emscripten toolchain")
  endif()

  list(APPEND API_DEFS "-D__WEB_MIDI_API__")
  list(APPEND API_LIST "web")
  list(APPEND rtmidi_SOURCES RtMidiWeb.cpp)

  # RtMidi.cpp contains the historical exported Web MIDI callback. Rename only
  # that free symbol in the legacy translation unit so RtMidiWeb.cpp can supply
  # corrected input dispatch without changing any class declarations.
  set_property(SOURCE RtMidi.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    "rtmidi_onMidiMessageProc=rtmidi_onMidiMessageProc_legacy")
endif()

# pthread
if (NEED_PTHREAD)
  find_package(Threads REQUIRED
    CMAKE_THREAD_PREFER_PTHREAD
    THREADS_PREFER_PTHREAD_FLAG)
  list(APPEND PUBLICLINKLIBS Threads::Threads)
  list(APPEND PACKAGE_DEPENDENCIES "find_dependency(Threads)")
endif()

# Create library targets.
set(LIB_TARGETS)

# Use RTMIDI_BUILD_SHARED_LIBS / RTMIDI_BUILD_STATIC_LIBS if they
# are defined, otherwise default to standard BUILD_SHARED_LIBS.
if (DEFINED RTMIDI_BUILD_SHARED_LIBS AND NOT RTMIDI_BUILD_SHARED_LIBS STREQUAL "")
  if (RTMIDI_BUILD_SHARED_LIBS)
    add_library(rtmidi SHARED ${rtmidi_SOURCES})
  else()
    add_library(rtmidi STATIC ${rtmidi_SOURCES})
  endif()
elseif (DEFINED RTMIDI_BUILD_STATIC_LIBS AND NOT RTMIDI_BUILD_STATIC_LIBS STREQUAL "")
  if (RTMIDI_BUILD_STATIC_LIBS)
    add_library(rtmidi STATIC ${rtmidi_SOURCES})
  else()
    add_library(rtmidi SHARED ${rtmidi_SOURCES})
  endif()
else()
  add_library(rtmidi ${rtmidi_SOURCES})
endif()
list(APPEND LIB_TARGETS rtmidi)
list(GET LIB_TARGETS 0 LIBRTMIDI)

# Add headers destination for install rule.
set_property(TARGET rtmidi PROPERTY PUBLIC_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/RtMidi.h" "${CMAKE_CURRENT_SOURCE_DIR}/rtmidi_c.h")
set_target_properties(rtmidi PROPERTIES
  SOVERSION ${SO_VER}
  VERSION ${FULL_VER})

# Set standard installation directories.
include(GNUInstallDirs)

# Set include paths, populate target interface.
target_include_directories(rtmidi PRIVATE ${INCDIRS}
                                  PUBLIC
                                    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
                                    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

# Set compile-time definitions
target_compile_definitions(rtmidi PRIVATE ${API_DEFS})
target_compile_definitions(rtmidi PRIVATE RTMIDI_EXPORT)
target_link_libraries(rtmidi PUBLIC ${PUBLICLINKLIBS}
                             PRIVATE ${LINKLIBS})

# The historical Web MIDI bridge invokes Module.ccall() and reads
# Module.HEAPU8 from EM_ASM. Modern Emscripten does not expose either on
# Module by default. The undefined-symbol linker request also guarantees that
# RtMidiWeb.cpp is extracted from a static archive even though JavaScript
# refers to the callback only by name.
if(RTMIDI_API_WEBMIDI)
  target_link_options(rtmidi INTERFACE
    "-sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8"
    "-Wl,-u,rtmidi_onMidiMessageProc")
endif()

if(RTMIDI_BUILD_MODULES)
  if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.28)
    message(STATUS "Building rtmidi C++ module")
    add_subdirectory(modules)
  else()
    message(WARNING "Skipping rtmidi C++ module (requires CMake 3.28+, found ${CMAKE_VERSION})")
  endif()
endif()

# Add tests if requested.
option(RTMIDI_BUILD_TESTING "Build test programs" ON)
if (NOT DEFINED RTMIDI_BUILD_TESTING OR RTMIDI_BUILD_TESTING STREQUAL "")
  set(RTMIDI_BUILD_TESTING ${BUILD_TESTING})
endif()
if(RTMIDI_BUILD_TESTING)
  include(CTest)

  if(EMSCRIPTEN)
    if(NOT RTMIDI_API_WEBMIDI)
      message(FATAL_ERROR "Emscripten tests require RTMIDI_API_WEBMIDI=ON")
    endif()

    find_program(NODE_EXECUTABLE node REQUIRED)
    add_executable(webmidi-smoke tests/webmidi-smoke.cpp)
    target_link_libraries(webmidi-smoke PRIVATE ${LIBRTMIDI})
    target_link_options(webmidi-smoke PRIVATE
      "-sENVIRONMENT=node"
      "-sEXPORTED_FUNCTIONS=_main,_malloc"
      "--pre-js" "${CMAKE_CURRENT_SOURCE_DIR}/tests/webmidi-pre.js")
    set_target_properties(webmidi-smoke PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY tests)
    add_test(NAME webmidi-smoke
      COMMAND ${NODE_EXECUTABLE} $<TARGET_FILE:webmidi-smoke>)
  else()
    add_executable(cmidiin    tests/cmidiin.cpp)
    add_executable(midiclock  tests/midiclock.cpp)
    add_executable(midiout    tests/midiout.cpp)
    add_executable(midiprobe  tests/midiprobe.cpp)
    add_executable(qmidiin    tests/qmidiin.cpp)
    add_executable(sysextest  tests/sysextest.cpp)
    add_executable(apinames   tests/apinames.cpp)
    add_executable(testcapi   tests/testcapi.c)
    set_target_properties(cmidiin midiclock midiout midiprobe qmidiin sysextest apinames testcapi
      PROPERTIES RUNTIME_OUTPUT_DIRECTORY tests
                 INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}
                 LINK_LIBRARIES ${LIBRTMIDI})
    add_test(NAME apinames COMMAND apinames)
  endif()
endif()

# Browser targets are always available with the Web MIDI API. By default they
# are excluded from the aggregate build; RTMIDI_BUILD_WEBMIDI_EXAMPLES=ON opts
# them into the normal "all" target. Explicit --target builds always work.
if(RTMIDI_API_WEBMIDI)
  function(rtmidi_add_webmidi_example target source shell exports)
    if(RTMIDI_BUILD_WEBMIDI_EXAMPLES)
      add_executable(${target} ${source})
    else()
      add_executable(${target} EXCLUDE_FROM_ALL ${source})
    endif()
    target_link_libraries(${target} PRIVATE ${LIBRTMIDI})
    target_link_options(${target} PRIVATE
      "-sENVIRONMENT=web"
      "-sEXPORTED_FUNCTIONS=${exports},_malloc"
      "-sEXIT_RUNTIME=0"
      "--shell-file" "${CMAKE_CURRENT_SOURCE_DIR}/${shell}")
    set_target_properties(${target} PROPERTIES
      SUFFIX ".html"
      RUNTIME_OUTPUT_DIRECTORY tests)
  endfunction()

  rtmidi_add_webmidi_example(
    webmidiprobe tests/webmidiprobe.cpp tests/webmidiprobe.html
    "_main,_rtmidi_web_access_state,_rtmidi_web_init,_rtmidi_web_probe")

  rtmidi_add_webmidi_example(
    webmidiin tests/webmidiin.cpp tests/webmidiin.html
    "_main,_webmidiin_access_state,_webmidiin_init,_webmidiin_port_count,_webmidiin_port_name,_webmidiin_open,_webmidiin_close")

  rtmidi_add_webmidi_example(
    webmidiout tests/webmidiout.cpp tests/webmidiout.html
    "_main,_webmidiout_access_state,_webmidiout_init,_webmidiout_port_count,_webmidiout_port_name,_webmidiout_open,_webmidiout_close,_webmidiout_note_on,_webmidiout_note_off,_webmidiout_cc,_webmidiout_all_notes_off,_webmidiout_panic")
endif()

# Set standard installation directories.
include(GNUInstallDirs)

# Message
string(REPLACE ";" " " apilist "${API_LIST}")
message(STATUS "Compiling with support for: ${apilist}")

# PkgConfig file
string(REPLACE ";" " " req "${PKGCONFIG_REQUIRES}")
string(REPLACE ";" " " req_libs "${LIBS_REQUIRES}")
string(REPLACE ";" " " api "${API_DEFS}")
set(prefix ${CMAKE_INSTALL_PREFIX})
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/rtmidi.pc.in" "rtmidi.pc" @ONLY)

# Add install rule.
install(TARGETS ${LIB_TARGETS}
        EXPORT RtMidiTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/rtmidi)

# Store the package in the user registry.
export(PACKAGE RtMidi)

# Set installation path for CMake files.
set(RTMIDI_CMAKE_DESTINATION share/rtmidi)

# Export library target (build-tree).
export(EXPORT RtMidiTargets
       NAMESPACE RtMidi::)

# Export library target (install-tree).
install(EXPORT RtMidiTargets
        DESTINATION ${RTMIDI_CMAKE_DESTINATION}
        NAMESPACE RtMidi::)

# Configure uninstall target.
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/RtMidiConfigUninstall.cmake.in"
    "${CMAKE_BINARY_DIR}/RtMidiConfigUninstall.cmake" @ONLY)

# Create uninstall target.
add_custom_target(${RTMIDI_TARGETNAME_UNINSTALL}
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_BINARY_DIR}/RtMidiConfigUninstall.cmake)

install(
    FILES ${CMAKE_CURRENT_BINARY_DIR}/rtmidi.pc
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)

# Set up CMake package
include(CMakePackageConfigHelpers)

# Write cmake package version file
write_basic_package_version_file(
    rtmidi-config-version.cmake
    VERSION ${FULL_VER}
    COMPATIBILITY SameMajorVersion
)

string(REPLACE ";" "\n" package_dependencies "${PACKAGE_DEPENDENCIES}")

# Write cmake package config file
configure_package_config_file (
    cmake/rtmidi-config.cmake.in
    rtmidi-config.cmake
    INSTALL_DESTINATION "${RTMIDI_CMAKE_DESTINATION}"
)

# Install package files
install (
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/rtmidi-config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/rtmidi-config-version.cmake"
    DESTINATION
        "${RTMIDI_CMAKE_DESTINATION}"
)
