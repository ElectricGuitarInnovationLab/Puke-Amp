cmake_minimum_required(VERSION 3.25)
project(PukeAmpLinux LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
  message(FATAL_ERROR "This build targets x86-64 Linux VST3 hosts.")
endif()

get_filename_component(root "../../.." ABSOLUTE)
set(amp "${root}/NeuralAmpModeler")
set(acoustic "${root}/Acoustic")
set(models "${root}/Models")
set(nam "${root}/NeuralAmpModelerCore")
set(dsp "${root}/AudioDSPTools/dsp")

# The native macOS and Windows projects use the repository's iPlug2 submodule.
# This upstream revision provides the X11 VST3 editor and its host run loop.
include(FetchContent)
FetchContent_Declare(iplug2_linux
  GIT_REPOSITORY https://github.com/iPlug2/iPlug2.git
  GIT_TAG 2171bc715ada5b2f64ee2d35dd7b18d40caae1f5
  SOURCE_SUBDIR unused)
FetchContent_Declare(steinberg
  GIT_REPOSITORY https://github.com/steinbergmedia/vst3sdk.git
  GIT_TAG 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
  GIT_SUBMODULES base cmake pluginterfaces public.sdk
  SOURCE_DIR "${CMAKE_BINARY_DIR}/sdk/VST3_SDK"
  SOURCE_SUBDIR unused)
FetchContent_MakeAvailable(iplug2_linux steinberg)

set(IPLUG2_DIR "${iplug2_linux_SOURCE_DIR}")
find_package(Git REQUIRED)
set(linux_patch "${amp}/patches/iplug2-linux-nanovg.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${linux_patch}")
execute_process(COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${linux_patch}"
  WORKING_DIRECTORY "${IPLUG2_DIR}" RESULT_VARIABLE patch_status
  OUTPUT_QUIET ERROR_QUIET)
if(NOT patch_status EQUAL 0)
  execute_process(COMMAND "${GIT_EXECUTABLE}" apply "${linux_patch}"
    WORKING_DIRECTORY "${IPLUG2_DIR}" COMMAND_ERROR_IS_FATAL ANY)
endif()

# iPlug2's non-const IColor comparisons are ambiguous under C++20's rewritten
# comparison candidates. Add const qualification without changing the upstream
# checkout or requiring a second generated patch file.
set(igraphics_structs "${IPLUG2_DIR}/IGraphics/IGraphicsStructs.h")
file(READ "${igraphics_structs}" igraphics_text)
string(REPLACE "bool operator==(const IColor& rhs) {" "bool operator==(const IColor& rhs) const {" igraphics_text "${igraphics_text}")
string(REPLACE "bool operator!=(const IColor& rhs) {" "bool operator!=(const IColor& rhs) const {" igraphics_text "${igraphics_text}")
file(WRITE "${igraphics_structs}" "${igraphics_text}")

set(IPLUG2_CXX_STANDARD 20)
include("${IPLUG2_DIR}/iPlug2.cmake")
include("${IPLUG2_CMAKE_DIR}/IPlug.cmake")
include("${IPLUG2_CMAKE_DIR}/IGraphics.cmake")
get_filename_component(IPLUG_DEPS_DIR "${steinberg_SOURCE_DIR}" DIRECTORY)
include("${IPLUG2_CMAKE_DIR}/VST3.cmake")
if(NOT IPLUG2_VST3_SUPPORTED)
  message(FATAL_ERROR "The Steinberg VST3 SDK is incomplete.")
endif()

function(puke_linux_plugin target bundle_name)
  add_library(${target} MODULE ${ARGN})
  iplug_configure_vst3(${target} "${bundle_name}")
  target_link_libraries(${target} PRIVATE iPlug2::IGraphics::NanoVG::GL3)
  target_link_options(${target} PRIVATE LINKER:--no-undefined)
  set_target_properties(${target} PROPERTIES C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
endfunction()

add_library(puke_ir STATIC "${dsp}/dsp.cpp" "${dsp}/ImpulseResponse.cpp" "${dsp}/wav.cpp")
target_include_directories(puke_ir SYSTEM PUBLIC "${root}/eigen")
set_target_properties(puke_ir PROPERTIES POSITION_INDEPENDENT_CODE ON)

file(GLOB nam_sources CONFIGURE_DEPENDS "${nam}/NAM/*.cpp" "${nam}/NAM/*/*.cpp")
puke_linux_plugin(PukeAmpVST3 "Puke Amp" "${amp}/NeuralAmpModeler.cpp"
  "${amp}/ToneStack.cpp" "${dsp}/NoiseGate.cpp" "${dsp}/RecursiveLinearFilter.cpp" ${nam_sources})
target_include_directories(PukeAmpVST3 PRIVATE "${amp}")
target_include_directories(PukeAmpVST3 SYSTEM PRIVATE "${nam}/Dependencies/nlohmann")
# Ubuntu 20.04's libstdc++10 lacks std::atomic<std::shared_ptr<T>>. NAM's
# existing libc++ compatibility branch uses the portable atomic_* free functions.
target_compile_definitions(PukeAmpVST3 PRIVATE GRAYED_ALPHA=0.5f NAM_ENABLE_A2_FAST _LIBCPP_VERSION)
target_link_libraries(PukeAmpVST3 PRIVATE puke_ir)

set(amp_resources "${CMAKE_BINARY_DIR}/out/Puke Amp.vst3/Contents/Resources")
file(GLOB amp_images CONFIGURE_DEPENDS "${amp}/resources/img/*")
file(GLOB amp_fonts CONFIGURE_DEPENDS "${amp}/resources/fonts/*")
foreach(resource IN LISTS amp_images amp_fonts)
  get_filename_component(name "${resource}" NAME)
  configure_file("${resource}" "${amp_resources}/${name}" COPYONLY)
endforeach()
configure_file("${amp}/installer/ThirdPartyNotices.txt" "${amp_resources}/ThirdPartyNotices.txt" COPYONLY)
add_custom_target(puke_amp_models
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${amp_resources}/Models"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory "${models}" "${amp_resources}/Models"
  VERBATIM)
add_dependencies(PukeAmpVST3 puke_amp_models)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${amp}/config.h")
file(STRINGS "${amp}/config.h" version REGEX "^#define PLUG_VERSION_STR ")
file(STRINGS "${amp}/config.h" version_hex REGEX "^#define PLUG_VERSION_HEX ")
string(REGEX REPLACE "^#define PLUG_VERSION_STR " "" version "${version}")
string(REGEX REPLACE "^#define PLUG_VERSION_HEX " "" version_hex "${version_hex}")

puke_linux_plugin(AcousticVST3 PukeAcoustic "${acoustic}/PukeAcoustic.cpp")
target_include_directories(AcousticVST3 PRIVATE "${acoustic}" "${amp}")
target_compile_definitions(AcousticVST3 PRIVATE PLUG_VERSION_STR=${version} PLUG_VERSION_HEX=${version_hex})
target_link_libraries(AcousticVST3 PRIVATE puke_ir)

include("${acoustic}/BundleResources.cmake")
set(acoustic_resources "${CMAKE_BINARY_DIR}/out/PukeAcoustic.vst3/Contents/Resources")
puke_acoustic_ui_resources("${root}" "${acoustic_resources}")
puke_acoustic_bundle_resources("${root}" "${acoustic_resources}")

# Build the SDK's command-line host without its GUI or example plugins.
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF)
add_subdirectory("${steinberg_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/validator-sdk" EXCLUDE_FROM_ALL)

enable_testing()
add_test(NAME PukeAmpVST3 COMMAND validator "${CMAKE_BINARY_DIR}/out/Puke Amp.vst3")
add_test(NAME AcousticVST3 COMMAND validator "${CMAKE_BINARY_DIR}/out/PukeAcoustic.vst3")
