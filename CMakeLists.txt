cmake_minimum_required(VERSION 3.10)
project(gst_app LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GST REQUIRED gstreamer-1.0)
pkg_check_modules(GST REQUIRED gstreamer-app-1.0)
pkg_check_modules(FREETYPE2 REQUIRED freetype2)
pkg_check_modules(PIXMAN REQUIRED pixman-1)

add_library(subtitle
    src/subtitle.cpp
	src/utf8.c
	src/ttfutils.c
	src/videofe.c
	src/lodepng.cpp
)
target_compile_definitions(subtitle PUBLIC LODEPNG_NO_COMPILE_CPP)
#target_compile_definitions(subtitle PUBLIC LODEPNG_COMPILE_CPP=0)

target_include_directories(subtitle PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(subtitle PUBLIC ${GST_INCLUDE_DIRS})
target_include_directories(subtitle PUBLIC ${FREETYPE2_INCLUDE_DIRS})
target_include_directories(subtitle PUBLIC ${PIXMAN_INCLUDE_DIRS})

target_compile_options(subtitle PRIVATE ${GST_CFLAGS_OTHER})

add_executable(main appsrc/main.c)
add_executable(main2 appsrc/main2.c)
add_executable(subtitleexample appsrc/subtitleexample.cpp)
add_executable(karaoke appsrc/karaoke.cpp)

target_include_directories(subtitleexample PRIVATE src/)
target_link_libraries(subtitleexample PRIVATE subtitle)

target_include_directories(main PRIVATE ${GST_INCLUDE_DIRS})
target_link_libraries(main PRIVATE ${GST_LIBRARIES})
target_compile_options(main PRIVATE ${GST_CFLAGS_OTHER})

target_include_directories(main2 PRIVATE ${GST_INCLUDE_DIRS})
target_link_libraries(main2 PRIVATE ${GST_LIBRARIES})
target_compile_options(main2 PRIVATE ${GST_CFLAGS_OTHER})

target_include_directories(karaoke PRIVATE ${GST_INCLUDE_DIRS} ${FREETYPE2_INCLUDE_DIRS} ${PIXMAN_INCLUDE_DIRS} src/)
target_link_libraries(karaoke PRIVATE ${GST_LIBRARIES} ${FREETYPE2_LIBRARIES} ${PIXMAN_LIBRARIES} subtitle)
target_compile_options(karaoke PRIVATE ${GST_CFLAGS_OTHER})
target_compile_definitions(karaoke PRIVATE LODEPNG_NO_COMPILE_CPP)
