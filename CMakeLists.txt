# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# Host build for development and tests. Vendor firmware projects do not need CMake:
# they add the sources of proto/ and firmware/ to their own build (see firmware/README.md).
cmake_minimum_required(VERSION 3.20)
project(OHACP LANGUAGES C)

option(OHACP_BUILD_TESTS "Build the host tests" ON)
option(OHACP_WERROR "Treat warnings as errors" ON)
option(OHACP_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(OHACP_FUZZ "Build fuzz targets with libFuzzer (clang only)" OFF)
option(OHACP_PERIPH_APP "Build the macOS earphone emulator app (tools/ohacp-periph)" ON)

include(cmake/OhacpCompilerFlags.cmake)
include(cmake/OhacpTests.cmake)

if(OHACP_BUILD_TESTS)
  enable_testing()
  add_library(ohacp_test_support STATIC tests/support/ohacp_test.c)
  target_include_directories(ohacp_test_support PUBLIC tests/support)
  ohacp_apply_flags(ohacp_test_support)
endif()

add_subdirectory(proto)
add_subdirectory(codec)
add_subdirectory(dsp)
add_subdirectory(firmware)

if(OHACP_BUILD_TESTS)
  add_subdirectory(tests)
  add_subdirectory(tools/m0-probe)
  add_subdirectory(tools/openanc-designer)
  add_subdirectory(tools/caps-page)
  # Integration options tool (ADR-0012): selection rules, catalog consistency, generated headers build.
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_test(NAME tools_ohacp_configure
             COMMAND ${Python3_EXECUTABLE} -m unittest discover -s ${PROJECT_SOURCE_DIR}/tools/ohacp-configure -p "test_*.py")
    set_tests_properties(tools_ohacp_configure PROPERTIES ENVIRONMENT "CC=${CMAKE_C_COMPILER}")
    # Conformance tests: the emulated earphone passes, wrong devices are noticed (tools/conformance/tests).
    add_test(NAME tools_conformance
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/conformance/tests/test_conformance.py)
  endif()
endif()
add_subdirectory(tools/ohacp-periph)
if(OHACP_BUILD_TESTS AND Python3_FOUND)
  set_tests_properties(tools_conformance PROPERTIES TIMEOUT 1200
    ENVIRONMENT "OHACP_PERIPH_PIPE=$<TARGET_FILE:ohacp-periph-pipe>")
  # The Designer's measurement tool against the emulated development firmware.
  add_test(NAME tools_openanc_designer_device
           COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/openanc-designer/device/test_oad_device.py)
  set_tests_properties(tools_openanc_designer_device PROPERTIES TIMEOUT 1200 ENVIRONMENT
    "OHACP_PERIPH_PIPE_ANC=$<TARGET_FILE:ohacp-periph-pipe-anc>;OAD_DESIGNER=$<TARGET_FILE:openanc-designer>;OAD_MAKE_PROJECT=$<TARGET_FILE:oad_make_project>")
endif()
