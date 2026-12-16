# Harness build for pineapple-pictures: compiles the app's own sources (../app) into the fuzz
# targets / the self-test. Upstream builds a single GUI executable with no library target, so the
# needed app/*.cpp are listed here. PP_MODE=fuzz -> libFuzzer + standalone binaries (sanitizer and
# debug flags come in via CMAKE_CXX_FLAGS); PP_MODE=test -> pp_selftest with normal flags.
cmake_minimum_required(VERSION 3.16)
project(ppic-mayhem CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

set(PP_MODE "fuzz" CACHE STRING "fuzz or test")
set(PP_FUZZ_LINK "-fsanitize=fuzzer" CACHE STRING "libFuzzer link flag")
set(PP_STANDALONE_MAIN "" CACHE FILEPATH "LLVM StandaloneFuzzTargetMain.c")
set(PP_LSAN_OFF "" CACHE FILEPATH "TU defining __lsan_is_turned_off(), linked into every fuzz/standalone binary")

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Svg SvgWidgets)
find_package(exiv2 REQUIRED)
if(NOT TARGET Exiv2::exiv2lib AND TARGET exiv2lib)
    add_library(Exiv2::exiv2lib ALIAS exiv2lib)
endif()

set(APP ${CMAKE_CURRENT_SOURCE_DIR}/../app)
set(HARN ${CMAKE_CURRENT_SOURCE_DIR}/harnesses)

add_library(pp_app STATIC
    ${APP}/metadatamodel.cpp ${APP}/metadatamodel.h
    ${APP}/exiv2wrapper.cpp ${APP}/exiv2wrapper.h
    ${APP}/graphicsview.cpp ${APP}/graphicsview.h
    ${APP}/graphicsscene.cpp ${APP}/graphicsscene.h
    ${APP}/settings.cpp ${APP}/settings.h
)
target_include_directories(pp_app PUBLIC ${APP})
target_compile_definitions(pp_app PUBLIC HAVE_EXIV2_VERSION="${exiv2_VERSION}")
target_link_libraries(pp_app PUBLIC Qt6::Widgets Qt6::Gui Qt6::Svg Qt6::SvgWidgets Exiv2::exiv2lib)

if(PP_MODE STREQUAL "fuzz")
    # The app code is instrumented for coverage; libFuzzer's main is linked only into the fuzzers.
    target_compile_options(pp_app PRIVATE -fsanitize=fuzzer-no-link)
    add_library(pp_standalone_main OBJECT ${PP_STANDALONE_MAIN})
    add_library(pp_lsan_off OBJECT ${PP_LSAN_OFF})
    set_source_files_properties(${PP_LSAN_OFF} PROPERTIES LANGUAGE CXX)
    set_target_properties(pp_standalone_main pp_lsan_off PROPERTIES AUTOMOC OFF)
    set_source_files_properties(${PP_STANDALONE_MAIN} PROPERTIES LANGUAGE C)
    foreach(t fuzz_metadata fuzz_view)
        add_executable(${t} ${HARN}/${t}.cpp $<TARGET_OBJECTS:pp_lsan_off>)
        target_link_libraries(${t} PRIVATE pp_app)
        target_compile_options(${t} PRIVATE -fsanitize=fuzzer-no-link)
        target_link_options(${t} PRIVATE ${PP_FUZZ_LINK})
        add_executable(${t}-standalone ${HARN}/${t}.cpp $<TARGET_OBJECTS:pp_standalone_main> $<TARGET_OBJECTS:pp_lsan_off>)
        target_link_libraries(${t}-standalone PRIVATE pp_app)
    endforeach()
else()
    add_executable(pp_selftest ${HARN}/selftest.cpp)
    target_link_libraries(pp_selftest PRIVATE pp_app)
endif()
