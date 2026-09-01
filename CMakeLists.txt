cmake_minimum_required(VERSION 3.21)
project("ll_generator")

add_executable(ll_generator "main.cpp")
add_subdirectory(externals/xjson)

target_link_libraries(ll_generator PRIVATE xjson)