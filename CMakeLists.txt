cmake_minimum_required(VERSION 3.28)
project(platformer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/assets" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
# Copy the playable course maps when they change.
# Implemented with the help of AI.
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_01.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_01.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_02.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_02.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_03.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_03.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_04.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_04.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_05.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_05.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_06.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_06.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_07.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_07.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_08.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_08.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_09.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_09.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/course_10.map"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/course_10.map" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/sprite_catalog.json"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/sprite_catalog.json" COPYONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/spiringsound.mp3"
               "${CMAKE_CURRENT_BINARY_DIR}/assets/spiringsound.mp3" COPYONLY)

function(enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /Zc:__cplusplus)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_subdirectory(engine)
add_subdirectory(platformer)
