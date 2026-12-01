cmake_minimum_required(VERSION 4.0)

find_package(cmake-fetch REQUIRED PATHS node_modules/cmake-fetch)
find_package(cmake-java REQUIRED PATHS node_modules/cmake-java)
find_package(cmake-prelude REQUIRED PATHS node_modules/cmake-prelude)
find_package(cmake-test REQUIRED PATHS node_modules/cmake-test)

project(jnitl LANGUAGES C CXX VERSION 0.0.0)

use_java()

add_library_targets(
  jnitl
  HEADERS
    include/jnitl.h
    include/jnitl/std.h
  FEATURES
    cxx_std_20
  LINK
    JNI::JNI
  DEPENDENCIES
    JNI
  SOURCES NONE
)

if(ANDROID AND TARGET JNI::NativeHelper)
  target_link_libraries(
    jnitl_headers
    INTERFACE
      JNI::NativeHelper
  )
endif()

add_test_subdirectory(test)
