cmake_minimum_required(VERSION 3.22.1)
project("ts3native")

add_library(ts3native SHARED native-lib.cpp TscInterpreter.cpp HudSystem.cpp DppParser.cpp)
find_library(log-lib log)
find_library(gles-lib GLESv3)
find_library(z-lib z)
target_link_libraries(ts3native ${log-lib} ${gles-lib} ${z-lib})
