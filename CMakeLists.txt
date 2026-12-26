cmake_minimum_required(VERSION 3.22)
project(rpDSPAndroid LANGUAGES CXX)

if(ANDROID)
    add_library(rpdsp_android SHARED src/hello.cpp)
    target_compile_features(rpdsp_android PUBLIC cxx_std_17)
    target_link_options(rpdsp_android PRIVATE -Wl,-z,max-page-size=16384)
endif()
