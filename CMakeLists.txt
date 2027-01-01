cmake_minimum_required(VERSION 3.25)

project(Kitsmith VERSION 1.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    # Static CRT so the exe and the VST3 run without the VC++ redistributable.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ---------------------------------------------------------------------------
# Dependencies (pinned). Local checkouts skip the download:
#   -DKITSMITH_JUCE_DIR=...  -DKITSMITH_RIGSMITH_DIR=...  -DKITSMITH_NAM_DIR=...  -DKITSMITH_EIGEN_DIR=...
# Kitsmith uses Rigsmith (the family look and its effects), built in from source.
# ---------------------------------------------------------------------------
set(KITSMITH_JUCE_DIR "" CACHE PATH "Optional local JUCE checkout")
set(KITSMITH_RIGSMITH_DIR "" CACHE PATH "Optional local Rigsmith checkout")
set(KITSMITH_NAM_DIR "" CACHE PATH "Optional local NeuralAmpModelerCore checkout")
set(KITSMITH_EIGEN_DIR "" CACHE PATH "Optional Eigen include directory")

if(KITSMITH_JUCE_DIR)
    add_subdirectory(${KITSMITH_JUCE_DIR} ${CMAKE_BINARY_DIR}/juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(RIGSMITH_VERSION "0.44.0")
if(KITSMITH_RIGSMITH_DIR)
    set(RIGSMITH_DIR ${KITSMITH_RIGSMITH_DIR})
else()
    FetchContent_Declare(rigsmith
        GIT_REPOSITORY https://github.com/brown111723/rigsmith.git
        GIT_TAG ac23322c558b32b7500eaeac147ba072c934b688
        SOURCE_SUBDIR _sources_only_)
    FetchContent_MakeAvailable(rigsmith)
    set(RIGSMITH_DIR ${rigsmith_SOURCE_DIR})
endif()

if(KITSMITH_NAM_DIR)
    set(NAM_DIR ${KITSMITH_NAM_DIR})
else()
    FetchContent_Declare(namcore
        GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
        GIT_TAG 0b3d3c97b0859a3a8c92a8628c4dd89a25eb5842
        GIT_SUBMODULES "Dependencies/eigen" "Dependencies/AudioDSPTools"
        SOURCE_SUBDIR _sources_only_)
    FetchContent_MakeAvailable(namcore)
    set(NAM_DIR ${namcore_SOURCE_DIR})
endif()
if(KITSMITH_EIGEN_DIR)
    set(EIGEN_DIR ${KITSMITH_EIGEN_DIR})
else()
    set(EIGEN_DIR ${NAM_DIR}/Dependencies/eigen)
endif()

file(GLOB NAM_SOURCES ${NAM_DIR}/NAM/*.cpp ${NAM_DIR}/NAM/*/*.cpp)
add_library(nam_core STATIC ${NAM_SOURCES})
target_include_directories(nam_core SYSTEM PUBLIC
    ${NAM_DIR} ${NAM_DIR}/NAM ${NAM_DIR}/Dependencies/nlohmann ${NAM_DIR}/Dependencies/AudioDSPTools/dsp ${EIGEN_DIR})
target_compile_definitions(nam_core PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
if(WIN32)
    target_compile_definitions(nam_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
endif()
if(MSVC)
    target_compile_options(nam_core PRIVATE /O2 /Ob2 /bigobj /W0 /fp:fast)
else()
    target_compile_options(nam_core PRIVATE -O3 -w)
endif()

option(KITSMITH_LTO "Link-time optimisation" OFF)

# ---------------------------------------------------------------------------
# The plug-in: Standalone + VST3 instrument
# ---------------------------------------------------------------------------
juce_add_plugin(Kitsmith
    COMPANY_NAME "Kitsmith"
    COMPANY_WEBSITE "https://github.com/brown111723/kitsmith"
    BUNDLE_ID "com.tracksmith.kitsmith"
    PRODUCT_NAME "Kitsmith"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon-small.png"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Trsm
    PLUGIN_CODE Kit1
    FORMATS Standalone VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum)

set(KITSMITH_DIR ${CMAKE_CURRENT_SOURCE_DIR})
include(cmake/KitsmithSources.cmake)

file(GLOB RIGSMITH_SOURCES
    ${RIGSMITH_DIR}/Source/PluginProcessor.cpp
    ${RIGSMITH_DIR}/Source/PluginEditor.cpp
    ${RIGSMITH_DIR}/Source/Engine/*.cpp
    ${RIGSMITH_DIR}/Source/UI/*.cpp
    ${RIGSMITH_DIR}/Source/T3K/*.cpp
    ${RIGSMITH_DIR}/Source/Family/*.cpp)
if(NOT MSVC)
    set_source_files_properties(${RIGSMITH_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
endif()

target_sources(Kitsmith PRIVATE
    Source/Plugin.cpp
    ${KITSMITH_CORE_SOURCES}
    ${KITSMITH_GUI_SOURCES}
    ${RIGSMITH_SOURCES})
target_include_directories(Kitsmith PRIVATE ${KITSMITH_INCLUDE_DIRS} ${RIGSMITH_DIR}/Source)

juce_add_binary_data(KitsmithFonts
    HEADER_NAME RigFonts.h
    NAMESPACE RigFonts
    SOURCES
        ${RIGSMITH_DIR}/Resources/fonts/Inter-Regular.ttf
        ${RIGSMITH_DIR}/Resources/fonts/Inter-Medium.ttf
        ${RIGSMITH_DIR}/Resources/fonts/Inter-SemiBold.ttf
        ${RIGSMITH_DIR}/Resources/fonts/IBMPlexMono-Regular.ttf
        ${RIGSMITH_DIR}/Resources/fonts/Michroma-Regular.ttf
        ${RIGSMITH_DIR}/Resources/keys/KeysmithBanks.bin)
set_target_properties(KitsmithFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)
juce_add_binary_data(KitsmithData HEADER_NAME KitsmithData.h NAMESPACE KitsmithData SOURCES ${KITSMITH_DATA_FILES})
set_target_properties(KitsmithData PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_definitions(Kitsmith PUBLIC
    RIGSMITH_NO_PLUGIN_ENTRY=1
    RIGSMITH_VERSION_STRING="${RIGSMITH_VERSION}"
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=0
    JUCE_PLUGINHOST_LV2=0
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>
    $<$<PLATFORM_ID:Windows>:JUCE_WASAPI=1>
    $<$<PLATFORM_ID:Windows>:JUCE_DIRECTSOUND=1>
    $<$<PLATFORM_ID:Linux>:JUCE_USE_XINPUT=0>
    $<$<PLATFORM_ID:Linux>:JUCE_JACK=1>)

if(MSVC)
    target_compile_options(Kitsmith PRIVATE /bigobj /MP /Zi /utf-8)
    target_link_options(Kitsmith_Standalone PRIVATE /DEBUG /OPT:REF /OPT:ICF)
endif()

target_link_libraries(Kitsmith
    PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,nam_core>"
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_cryptography
        KitsmithFonts
        KitsmithData
    PUBLIC
        juce::juce_recommended_config_flags
        $<$<BOOL:${KITSMITH_LTO}>:juce::juce_recommended_lto_flags>)

option(KITSMITH_TESTS "Build KitsmithTests" OFF)
if(KITSMITH_TESTS)
    juce_add_console_app(KitsmithTests PRODUCT_NAME "KitsmithTests")
    target_sources(KitsmithTests PRIVATE Tests/KitsmithTests.cpp)
    target_include_directories(KitsmithTests PRIVATE ${KITSMITH_INCLUDE_DIRS} ${RIGSMITH_DIR}/Source $<TARGET_PROPERTY:Kitsmith,INCLUDE_DIRECTORIES>)
    target_compile_definitions(KitsmithTests PRIVATE KITSMITH_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}" $<TARGET_PROPERTY:Kitsmith,COMPILE_DEFINITIONS>)
    target_link_libraries(KitsmithTests PRIVATE Kitsmith)
endif()
