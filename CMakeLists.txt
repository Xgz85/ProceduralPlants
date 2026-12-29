cmake_minimum_required(VERSION 3.16)
project(ProceduralFoliageTreeCoreTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(tree_core_tests
    Tests/TreeCoreTests.cpp
    Source/ProceduralTreeRuntime/Private/Core/TreeCoreParams.cpp
    Source/ProceduralTreeRuntime/Private/Core/TreeSkeletonGenerator.cpp
    Source/ProceduralTreeRuntime/Private/Core/TreeMeshBuilder.cpp
    Source/ProceduralTreeRuntime/Private/Core/BotanicalTextureSynthesizer.cpp
    Source/ProceduralTreeRuntime/Private/Core/OctahedralImpostorBaker.cpp
    Source/ProceduralTreeRuntime/Private/Core/FlowerCoreParams.cpp
    Source/ProceduralTreeRuntime/Private/Core/FlowerMeshBuilder.cpp
)

target_compile_definitions(tree_core_tests PRIVATE PFT_STANDALONE=1)
target_include_directories(tree_core_tests PRIVATE Source/ProceduralTreeRuntime/Public)

add_executable(pft_export
    Tools/pft_export_cli.cpp
    Source/ProceduralTreeRuntime/Private/Core/TreeCoreParams.cpp
    Source/ProceduralTreeRuntime/Private/Core/TreeSkeletonGenerator.cpp
    Source/ProceduralTreeRuntime/Private/Core/TreeMeshBuilder.cpp
    Source/ProceduralTreeRuntime/Private/Core/BotanicalTextureSynthesizer.cpp
    Source/ProceduralTreeRuntime/Private/Core/OctahedralImpostorBaker.cpp
)
target_compile_definitions(pft_export PRIVATE PFT_STANDALONE=1)
target_include_directories(pft_export PRIVATE Source/ProceduralTreeRuntime/Public)

if (MSVC)
    target_compile_options(tree_core_tests PRIVATE /W4)
    target_compile_options(pft_export PRIVATE /W4)
else()
    target_compile_options(tree_core_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(pft_export PRIVATE -O3 -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME TreeCoreTests COMMAND tree_core_tests)
