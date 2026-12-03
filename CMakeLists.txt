cmake_minimum_required(VERSION 3.21)
project("ll_generator")

add_executable(ll_generator "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
                            "${CMAKE_CURRENT_LIST_DIR}/resources.hpp"
                            "${CMAKE_CURRENT_LIST_DIR}/CodeEmitter.hpp"
                            "${CMAKE_CURRENT_LIST_DIR}/CodeEmitter.cpp"
                            "${CMAKE_CURRENT_LIST_DIR}/UniversalDeviceDescriptor.hpp"
                            "${CMAKE_CURRENT_LIST_DIR}/VariantWriter.hpp"
                            "${CMAKE_CURRENT_LIST_DIR}/common/Version.hpp"
                            "${CMAKE_CURRENT_LIST_DIR}/utils/CLIArgs.hpp")

add_subdirectory(externals/xjson)

target_link_libraries(ll_generator PRIVATE xjson)
target_include_directories(ll_generator PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_compile_features(ll_generator PRIVATE cxx_std_23)