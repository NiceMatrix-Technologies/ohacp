# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# m0-probe: the M0 firmware probe module (vendor projects add fw/*.c to their own build) and
# its host test against a simulated BLE stack and Flash.
add_library(ohacp_m0_probe STATIC fw/m0_probe.c fw/m0_probe_flash.c)
target_include_directories(ohacp_m0_probe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/fw)
ohacp_apply_flags(ohacp_m0_probe)

add_executable(ohacp_m0_probe_test fw/test_m0_probe.c)
target_link_libraries(ohacp_m0_probe_test PRIVATE ohacp_m0_probe ohacp_test_support)
ohacp_apply_flags(ohacp_m0_probe_test)
add_test(NAME tools_m0_probe COMMAND ohacp_m0_probe_test)

# Phone-side statistics shared by the test apps (stats/), checked against the analysis script.
add_library(ohacp_m0_stats STATIC stats/m0_stats.c)
target_include_directories(ohacp_m0_stats PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/stats)
ohacp_apply_flags(ohacp_m0_stats)
add_executable(m0-stats stats/m0_stats_cli.c)
target_link_libraries(m0-stats PRIVATE ohacp_m0_stats)
ohacp_apply_flags(m0-stats)

# Mac stand-in for a probe earphone, to try the phone apps' M0 screen (macOS only).
if(APPLE)
  enable_language(OBJC)
  add_executable(m0-probe-mac mac/m0_probe_mac.m)
  target_link_libraries(m0-probe-mac PRIVATE ohacp_m0_probe "-framework Foundation"
    "-framework CoreBluetooth")
  target_compile_options(m0-probe-mac PRIVATE -fobjc-arc -Wall -Wextra -Werror)
  if(OHACP_SANITIZE) # the probe library is instrumented: link the runtimes
    target_compile_options(m0-probe-mac PRIVATE -fsanitize=address,undefined)
    target_link_options(m0-probe-mac PRIVATE -fsanitize=address,undefined)
  endif()
  target_link_options(m0-probe-mac PRIVATE
    "LINKER:-sectcreate,__TEXT,__info_plist,${PROJECT_SOURCE_DIR}/tools/ohacp-periph/Info.plist")
endif()

find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME tools_m0_probe_analyze
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/analyze/m0_probe_analyze.py --self-test)
  add_test(NAME tools_m0_stats_cross_check
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/stats/cross_check.py
      $<TARGET_FILE:m0-stats> ${CMAKE_CURRENT_BINARY_DIR}/cross_check)
endif()
