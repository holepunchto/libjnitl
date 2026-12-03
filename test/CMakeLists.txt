if(IOS OR ANDROID)
  return()
endif()

set(tests
  array.cc
  array-std.cc
  basic.cc
  class-apply.cc
  class-loader.cc
  exception.cc
  exception-inspect.cc
  exception-lookup.cc
  exception-pending.cc
  exception-thread.cc
  native-method.cc
  native-method-exception.cc
  native-method-exception-cleanup.cc
  native-method-exception-mapping.cc
  native-method-lookup-exception.cc
  native-method-round-trip.cc
  null-string.cc
  object-convert.cc
  optional.cc
  static-method-short.cc
  string-nul.cc
  vm-std.cc
)

add_jar(fixtures SOURCES Hello.java Thrower.java)

get_target_property(fixtures_jar fixtures JAR_FILE)

set(properties ENVIRONMENT "TEST_CLASS_PATH=${fixtures_jar}")

# Windows links against jvm.dll, which sits in a JDK subdirectory that is not
# searched by default.
if(WIN32)
  cmake_path(GET JAVA_JVM_LIBRARY PARENT_PATH java_library_directory)
  cmake_path(GET java_library_directory PARENT_PATH java_home)

  find_file(
    java_runtime jvm.dll
    PATHS "${java_home}/bin/server" "${java_home}/jre/bin/server"
    NO_DEFAULT_PATH
  )

  if(NOT java_runtime)
    message(FATAL_ERROR "Could not find 'jvm.dll' in '${java_home}'")
  endif()

  cmake_path(GET java_runtime PARENT_PATH java_runtime_directory)
  cmake_path(NATIVE_PATH java_runtime_directory java_runtime_directory)

  list(APPEND properties ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${java_runtime_directory}")
endif()

add_test_executables(
  ${tests}
  LINK
    jnitl::headers
    JNI::JVM
  PROPERTIES
    ${properties}
)

# Tests that don't include <jnitl/std.h> are built a second time without
# exceptions, RTTI, or the C++ standard library, which fails to link if the
# core header pulls in anything from the C++ runtime.
include(CheckLinkerFlag)

check_linker_flag(CXX -nostdlib++ supports_nostdlibxx)

if(supports_nostdlibxx)
  set(freestanding_tests)

  foreach(test IN LISTS tests)
    file(READ "${test}" source)

    if(NOT source MATCHES "#include <jnitl/std.h>")
      list(APPEND freestanding_tests "${test}")
    endif()
  endforeach()

  add_test_executables(
    ${freestanding_tests}
    PREFIX freestanding-
    LINK
      jnitl::headers
      JNI::JVM
    PROPERTIES
      ${properties}
  )

  foreach(test IN LISTS freestanding_tests)
    cmake_path(REMOVE_EXTENSION test LAST_ONLY OUTPUT_VARIABLE target)

    if(MSVC)
      target_compile_options(freestanding-${target} PRIVATE /EHs-c- /GR-)
    else()
      target_compile_options(freestanding-${target} PRIVATE -fno-exceptions -fno-rtti)

      target_link_options(freestanding-${target} PRIVATE -nostdlib++)
    endif()
  endforeach()
endif()
