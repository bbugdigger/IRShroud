cmake_minimum_required(VERSION 3.16)

project(IRShroud DESCRIPTION "IRShroud LLVM obfuscation pass")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(LLVM CONFIG REQUIRED)

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")
message(STATUS "LLVM Include dirs: ${LLVM_INCLUDE_DIRS}")
message(STATUS "LLVM Definitions: ${LLVM_DEFINITIONS}")

separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})
add_definitions(${LLVM_DEFINITIONS_LIST})

add_library(IRShroud SHARED
        src/IRShroudPlugin.cpp

        src/core/IRShroudCore.cpp
        src/core/IRShroudPassOptions.cpp
        src/core/IRShroudMetaData.cpp

        src/quickjs/QuickRt.cpp
        src/quickjs/QuickConfig.cpp

        src/util/ModuleUtils.cpp
        src/util/Random.cpp
        src/util/FunctionUtils.cpp
        src/util/BasicBlockUtils.cpp

        src/passes/MBASub.cpp
        src/passes/SimpleIndirectBranch.cpp
        src/passes/BasicBlockSplitter.cpp
        src/passes/ControlFlowFlattening.cpp
        src/passes/StringEncryption.cpp
        src/passes/JunkCodeInsertion.cpp
        src/passes/BogusControlFlow.cpp
        src/passes/BreakControlFlow.cpp
        src/passes/IndirectCall.cpp
        src/passes/OpaqueConstants.cpp
        src/passes/FunctionOutline.cpp
        src/passes/MergeFunctions.cpp
        src/passes/JumpObfuscation.cpp
        src/passes/CallingConvObfuscation.cpp
)

target_include_directories(IRShroud PRIVATE
        ${LLVM_INCLUDE_DIRS}
        /usr/include/llvm-18
        /usr/include/llvm-c-18
        include
)

target_compile_options(IRShroud PRIVATE
        -iquote ${CMAKE_CURRENT_LIST_DIR}/deps/quickjs
)

if(APPLE)
    llvm_map_components_to_libnames(LLVM_LIBS
            Core
            Support
            Analysis
            TransformUtils
            IRReader
            Linker
    )

    set_target_properties(IRShroud PROPERTIES
            MACOSX_RPATH ON
            INSTALL_NAME_DIR "@rpath"
    )
endif()

set(IRSHROUD_ROOT ${CMAKE_CURRENT_LIST_DIR})

set(QUICKJS_SRC_DIR ${IRSHROUD_ROOT}/deps/quickjs)
set(QUICKJS_CMAKE_SRC ${IRSHROUD_ROOT}/cmake/quickjs.cmake)
set(QUICKJS_CMAKE_DST ${QUICKJS_SRC_DIR}/CMakeLists.txt)

if(NOT EXISTS ${QUICKJS_CMAKE_DST})
    file(COPY ${QUICKJS_CMAKE_SRC}
            DESTINATION ${QUICKJS_SRC_DIR})
    file(RENAME
            ${QUICKJS_SRC_DIR}/quickjs.cmake
            ${QUICKJS_CMAKE_DST})
endif()

add_subdirectory(deps/quickjs)

target_link_libraries(IRShroud PRIVATE
        quickjs
        ${LLVM_LIBS}
)
