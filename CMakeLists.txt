cmake_minimum_required(VERSION 3.16)

project(lpr_sdk)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

enable_language(ASM)

include_directories(include)

#
# -------- Detect iOS Simulator ----------
#

string(TOLOWER "${CMAKE_OSX_SYSROOT}" SYSROOT_LOWER)

if(IOS AND SYSROOT_LOWER MATCHES "iphonesimulator")
    message(STATUS "building for ios simulator")
    set(IS_IOS_SIMULATOR TRUE)
else()
    set(IS_IOS_SIMULATOR FALSE)
endif()

#
# -------- ONNXRUNTIME CONFIG ----------
#

set(ONNXRUNTIME_ROOT ${CMAKE_SOURCE_DIR}/third_party/onnxruntime)

if(ANDROID)
    set(ONNXRUNTIME_DIR ${ONNXRUNTIME_ROOT}/android)
elseif(IOS)
    set(ONNXRUNTIME_DIR ${ONNXRUNTIME_ROOT}/ios)
elseif(APPLE)
    set(ONNXRUNTIME_DIR ${ONNXRUNTIME_ROOT}/macos)
else()
    set(ONNXRUNTIME_DIR ${ONNXRUNTIME_ROOT}/linux)
endif()

# ignore ONNX for ios simulator
if(NOT IS_IOS_SIMULATOR)
    include_directories(${ONNXRUNTIME_DIR}/include)
endif()

#
# Import ONNX Runtime library
#

if(ANDROID)

    add_library(onnxruntime SHARED IMPORTED)

    set_target_properties(
        onnxruntime
        PROPERTIES IMPORTED_LOCATION
        ${CMAKE_SOURCE_DIR}/third_party/onnxruntime/android/lib/${ANDROID_ABI}/libonnxruntime.so
    )

elseif(IOS AND NOT IS_IOS_SIMULATOR)

    add_library(onnxruntime STATIC IMPORTED)

    set_target_properties(
        onnxruntime
        PROPERTIES IMPORTED_LOCATION
        ${ONNXRUNTIME_DIR}/onnxruntime.xcframework/ios-arm64/libonnxruntime.a
    )

elseif(APPLE)

    add_library(onnxruntime SHARED IMPORTED)

    set_target_properties(
        onnxruntime
        PROPERTIES IMPORTED_LOCATION
        ${ONNXRUNTIME_DIR}/libonnxruntime.1.23.2.dylib
    )

elseif(NOT IS_IOS_SIMULATOR)

    add_library(onnxruntime SHARED IMPORTED)

    set_target_properties(
        onnxruntime
        PROPERTIES IMPORTED_LOCATION
        ${ONNXRUNTIME_DIR}/libonnxruntime.so.1.23.2
    )

endif()

#
# -------- EMBED MODELS (.incbin) ----------
#

if(IOS)
    set(EMBED_PLATFORM ios)
elseif(APPLE)
    set(EMBED_PLATFORM darwin)
elseif(ANDROID)
    set(EMBED_PLATFORM android)
else()
    set(EMBED_PLATFORM linux)
endif()

set(MODELS_DIR ${CMAKE_BINARY_DIR}/models)
file(MAKE_DIRECTORY ${MODELS_DIR})

set(EMBED_SCRIPT ${CMAKE_SOURCE_DIR}/embed_model.py)

set(MODEL_OBJECTS)

foreach(MODEL whoami.onnx cct_xs_v1_global.onnx yolo11n.onnx)

    string(REPLACE "." "_" MODEL_VAR ${MODEL})
    string(REPLACE "-" "_" MODEL_VAR ${MODEL_VAR})

    set(MODEL_SRC ${CMAKE_SOURCE_DIR}/models/${MODEL})
    set(MODEL_SRC_ASM ${MODELS_DIR}/${MODEL_VAR}.S)

    add_custom_command(
        OUTPUT ${MODEL_SRC_ASM}
        COMMAND python3 ${EMBED_SCRIPT}
                ${MODEL_SRC}
                ${MODEL_SRC_ASM}
                ${MODEL_VAR}
                ${EMBED_PLATFORM}
        DEPENDS ${MODEL_SRC}
        COMMENT "Embedding ${MODEL}"
    )

    list(APPEND MODEL_OBJECTS ${MODEL_SRC_ASM})

endforeach()

add_custom_target(models_embedded DEPENDS ${MODEL_OBJECTS})

#
# -------- LPR SDK ----------
#

if(IS_IOS_SIMULATOR)
    message(STATUS "Building LPR SDK with STUB (iOS Simulator)")
    set(LPR_CORE src/lpr_stub.cpp)
else()
    set(LPR_CORE src/lpr.cpp)
endif()

set(LPR_SOURCES
    ${LPR_CORE}
    src/lpr_c.cpp
    ${MODEL_OBJECTS}
)

# STATIC LIB
add_library(lpr_sdk_static STATIC ${LPR_SOURCES})
add_dependencies(lpr_sdk_static models_embedded)

if(ANDROID)
    target_link_libraries(
        lpr_sdk_static
        onnxruntime
        log
    )
elseif(NOT IS_IOS_SIMULATOR)
    target_link_libraries(
        lpr_sdk_static
        onnxruntime
    )
endif()

# SHARED LIB
if(NOT IOS)
    add_library(lpr_sdk_shared SHARED ${LPR_SOURCES})

    if(ANDROID)
        target_link_options(lpr_sdk_shared PRIVATE
            -Wl,-z,max-page-size=16384
        )
    endif()

    add_dependencies(lpr_sdk_shared models_embedded)

    if(ANDROID)
        target_link_libraries(
            lpr_sdk_shared
            onnxruntime
            log
        )
    else()
        target_link_libraries(
            lpr_sdk_shared
            onnxruntime
        )
    endif()
endif()

#
# -------- Desktop test ----------
#

if(NOT IOS AND NOT ANDROID)

    include_directories(third_party/stb)

    # On Linux the library's soname is libonnxruntime.so.1, but the repository only has
    # libonnxruntime.so.1.23.2: the executables look for the soname next to them in the build dir.
    if(NOT APPLE)
        file(CREATE_LINK
            ${ONNXRUNTIME_DIR}/libonnxruntime.so.1.23.2
            ${CMAKE_BINARY_DIR}/libonnxruntime.so.1
            SYMBOLIC
        )
    endif()

    add_executable(open_lpr
        tests/test.cpp
    )

    add_dependencies(open_lpr models_embedded)

    set_target_properties(open_lpr PROPERTIES
        BUILD_RPATH "${ONNXRUNTIME_DIR};${CMAKE_BINARY_DIR}"
    )

    set_target_properties(open_lpr PROPERTIES
        INSTALL_RPATH "@loader_path"
    )

    target_link_libraries(
        open_lpr
        lpr_sdk_shared
    )

    #
    # -------- Tests (ctest --test-dir build --output-on-failure) ----------
    #

    enable_testing()

    add_executable(lpr_tests
        tests/lpr_tests.cpp
    )

    target_compile_definitions(lpr_tests PRIVATE
        LPR_DATASET_DIR="${CMAKE_SOURCE_DIR}/dataset"
    )

    set_target_properties(lpr_tests PROPERTIES
        BUILD_RPATH "${ONNXRUNTIME_DIR};${CMAKE_BINARY_DIR}"
    )

    target_link_libraries(
        lpr_tests
        lpr_sdk_shared
    )

    foreach(TEST_NAME dataset invalid_input empty_frames max_results many_engines)
        add_test(NAME ${TEST_NAME} COMMAND lpr_tests ${TEST_NAME})
        if(NOT APPLE)
            # The run path is not inherited: liblpr_sdk_shared.so looks for libonnxruntime.so.1 on its own.
            set_tests_properties(${TEST_NAME} PROPERTIES
                ENVIRONMENT "LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}"
            )
        endif()
    endforeach()

endif()