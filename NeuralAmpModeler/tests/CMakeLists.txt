cmake_minimum_required(VERSION 3.14)
project(NAMAssetLibraryTests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)
enable_testing()

add_executable(editor_size_test editor_size_test.cpp)
add_test(NAME editor_size COMMAND editor_size_test)

get_filename_component(REPOSITORY_ROOT "../.." ABSOLUTE)
target_include_directories(editor_size_test SYSTEM PRIVATE
                           "${REPOSITORY_ROOT}/iPlug2/IPlug"
                           "${REPOSITORY_ROOT}/iPlug2/WDL")
add_executable(asset_library_test asset_library_test.cpp)
target_link_libraries(asset_library_test PRIVATE Threads::Threads)
add_test(NAME asset_library COMMAND asset_library_test)

add_executable(amp_catalog_test amp_catalog_test.cpp)
add_test(NAME amp_catalog COMMAND amp_catalog_test "${REPOSITORY_ROOT}/Models")

add_executable(cabinet_catalog_test cabinet_catalog_test.cpp)
target_include_directories(cabinet_catalog_test SYSTEM PRIVATE
                           "${REPOSITORY_ROOT}/NeuralAmpModelerCore/Dependencies/nlohmann")
add_test(NAME cabinet_catalog COMMAND cabinet_catalog_test "${REPOSITORY_ROOT}/Models")

file(GLOB NAM_SOURCES "${REPOSITORY_ROOT}/NeuralAmpModelerCore/NAM/*.cpp"
                      "${REPOSITORY_ROOT}/NeuralAmpModelerCore/NAM/*/*.cpp")
add_executable(asset_validation_test asset_validation_test.cpp ${NAM_SOURCES}
               "${REPOSITORY_ROOT}/AudioDSPTools/dsp/wav.cpp")
target_include_directories(asset_validation_test SYSTEM PRIVATE
                           "${REPOSITORY_ROOT}/eigen"
                           "${REPOSITORY_ROOT}/NeuralAmpModelerCore/Dependencies/nlohmann")
target_link_libraries(asset_validation_test PRIVATE Threads::Threads)
file(GLOB_RECURSE MODEL_FIXTURES CONFIGURE_DEPENDS
     "${REPOSITORY_ROOT}/Models/Amp/*.nam"
     "${REPOSITORY_ROOT}/Models/FX/*.nam")
file(GLOB_RECURSE IR_FIXTURES CONFIGURE_DEPENDS "${REPOSITORY_ROOT}/Models/IR/*.wav")
list(GET IR_FIXTURES 0 IR_FIXTURE)
add_test(NAME asset_validation COMMAND asset_validation_test
         "${IR_FIXTURE}" ${MODEL_FIXTURES})

add_executable(cabinet_mixer_test cabinet_mixer_test.cpp
               "${REPOSITORY_ROOT}/AudioDSPTools/dsp/dsp.cpp"
               "${REPOSITORY_ROOT}/AudioDSPTools/dsp/ImpulseResponse.cpp"
               "${REPOSITORY_ROOT}/AudioDSPTools/dsp/wav.cpp")
target_include_directories(cabinet_mixer_test SYSTEM PRIVATE "${REPOSITORY_ROOT}/eigen")
target_link_libraries(cabinet_mixer_test PRIVATE Threads::Threads)
list(GET IR_FIXTURES 1 SECOND_IR_FIXTURE)
add_test(NAME cabinet_mixer COMMAND cabinet_mixer_test "${IR_FIXTURE}" "${SECOND_IR_FIXTURE}")

# Assertions are the test oracle, including in release builds.
foreach(target amp_catalog_test asset_library_test asset_validation_test cabinet_catalog_test cabinet_mixer_test editor_size_test)
  if(MSVC)
    target_compile_options(${target} PRIVATE /UNDEBUG)
    target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  else()
    target_compile_options(${target} PRIVATE -UNDEBUG)
  endif()
endforeach()
