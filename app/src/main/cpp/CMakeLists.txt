cmake_minimum_required(VERSION 3.22.1)
project("ts3native")

add_library(ts3native SHARED native-lib.cpp TscInterpreter.cpp)
find_library(log-lib log)
target_link_libraries(ts3native ${log-lib})
