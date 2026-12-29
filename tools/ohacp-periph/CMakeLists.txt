# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# ohacp-periph: earphone emulator for App SDK development without hardware. The device core is
# compiled again with the largest RAM retention store (size chosen at run time). DEV_MODE stays off:
# binding needs the "accept" console command, as a real earphone needs its button, so the SDK's
# confirmation flow is exercised; clients identify the emulator by its model "OHACP-EMU". The
# portable core and its test build everywhere; the BLE peripheral shell is macOS only.
add_library(ohacp_periph_core STATIC ${OHACP_FIRMWARE_SOURCES}
  periph.c periph_anc.c periph_audio.c periph_capture.c periph_cmd.c periph_flash.c periph_notice.c periph_pair.c periph_settings.c periph_state.c)
target_include_directories(ohacp_periph_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/firmware/include
  ${PROJECT_SOURCE_DIR}/firmware/config)
target_compile_definitions(ohacp_periph_core PUBLIC OHACP_CFG_SPOOL_BYTES=65535 OHACP_CFG_NOISE_CONTROL=1
  OHACP_CFG_RECORDING_NOTICE=1 OHACP_CFG_TWS=1 OHACP_CFG_CALL_NUMBER=1 OHACP_CFG_SETTINGS=1)
find_library(OHACP_LIBM m)
target_link_libraries(ohacp_periph_core PUBLIC ohacp_proto ohacp_codec ohacp_dsp
  $<$<BOOL:${OHACP_LIBM}>:${OHACP_LIBM}>)
ohacp_apply_flags(ohacp_periph_core)

# Opaque wrapper used by the App SDK tests (Swift Package, Kotlin JNI test library).
add_library(ohacp_periph_emu STATIC emu/ohacp_emu.c)
target_include_directories(ohacp_periph_emu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/emu/include)
target_link_libraries(ohacp_periph_emu PRIVATE ohacp_periph_core)
ohacp_apply_flags(ohacp_periph_emu)

# The emulator on stdin/stdout with simulated time, for tools/conformance.
add_executable(ohacp-periph-pipe pipe/periph_pipe.c)
target_link_libraries(ohacp-periph-pipe PRIVATE ohacp_periph_core)
ohacp_apply_flags(ohacp-periph-pipe)

if(OHACP_BUILD_TESTS)
  add_executable(ohacp_periph_test_pair tests/test_pair.c)
  target_include_directories(ohacp_periph_test_pair PRIVATE ${PROJECT_SOURCE_DIR}/firmware/core)
  target_link_libraries(ohacp_periph_test_pair PRIVATE ohacp_periph_core ohacp_test_support)
  ohacp_apply_flags(ohacp_periph_test_pair)
  ohacp_add_timed_test(periph_pair COMMAND ohacp_periph_test_pair)

  # The same without a retention store (LIVE only), as on the smallest earbuds.
  get_target_property(OHACP_PERIPH_SOURCES ohacp_periph_core SOURCES)
  add_library(ohacp_periph_core_live STATIC ${OHACP_PERIPH_SOURCES})
  target_include_directories(ohacp_periph_core_live PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/firmware/include ${PROJECT_SOURCE_DIR}/firmware/config)
  target_compile_definitions(ohacp_periph_core_live PUBLIC OHACP_CFG_SPOOL_BYTES=0 OHACP_CFG_NOISE_CONTROL=1
    OHACP_CFG_RECORDING_NOTICE=1 OHACP_CFG_TWS=1 OHACP_CFG_CALL_NUMBER=1 OHACP_CFG_SETTINGS=1)
  target_link_libraries(ohacp_periph_core_live PUBLIC ohacp_proto ohacp_codec ohacp_dsp
    $<$<BOOL:${OHACP_LIBM}>:${OHACP_LIBM}>)
  ohacp_apply_flags(ohacp_periph_core_live)
  # The smallest configuration (ADR-0011) on stdin/stdout: one session, two bindings, no stream changes.
  add_library(ohacp_periph_core_nano STATIC ${OHACP_PERIPH_SOURCES})
  target_include_directories(ohacp_periph_core_nano PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/firmware/include ${PROJECT_SOURCE_DIR}/firmware/config)
  target_compile_definitions(ohacp_periph_core_nano PUBLIC OHACP_PROFILE_NANO OHACP_CFG_TWS=1)
  target_link_libraries(ohacp_periph_core_nano PUBLIC ohacp_proto ohacp_codec ohacp_dsp
    $<$<BOOL:${OHACP_LIBM}>:${OHACP_LIBM}>)
  ohacp_apply_flags(ohacp_periph_core_nano)
  add_executable(ohacp-periph-pipe-nano pipe/periph_pipe.c)
  target_link_libraries(ohacp-periph-pipe-nano PRIVATE ohacp_periph_core_nano)
  ohacp_apply_flags(ohacp-periph-pipe-nano)

  # Development firmware with ANC debugging (spec 3.13) and an engine between synthetic microphones and
  # speaker, on stdin/stdout.
  add_library(ohacp_periph_core_anc STATIC ${OHACP_PERIPH_SOURCES})
  target_include_directories(ohacp_periph_core_anc PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/firmware/include ${PROJECT_SOURCE_DIR}/firmware/config)
  target_compile_definitions(ohacp_periph_core_anc PUBLIC OHACP_CFG_SPOOL_BYTES=65535 OHACP_CFG_NOISE_CONTROL=1
    OHACP_CFG_ANC_ENGINE=1 OHACP_CFG_DEV_MODE=1 OHACP_CFG_ANC_DEBUG=1 OHACP_CFG_ANC_LOAD_LIMIT_MAX=29203
    OHACP_CFG_RECORDING_NOTICE=1 OHACP_CFG_TWS=1 OHACP_CFG_CALL_NUMBER=1 OHACP_CFG_SETTINGS=1)
  target_link_libraries(ohacp_periph_core_anc PUBLIC ohacp_proto ohacp_codec ohacp_dsp
    $<$<BOOL:${OHACP_LIBM}>:${OHACP_LIBM}>)
  ohacp_apply_flags(ohacp_periph_core_anc)
  add_executable(ohacp-periph-pipe-anc pipe/periph_pipe.c pipe/pipe_ear.c)
  target_link_libraries(ohacp-periph-pipe-anc PRIVATE ohacp_periph_core_anc oad_test_plant)
  ohacp_apply_flags(ohacp-periph-pipe-anc)

  add_executable(ohacp_periph_test_pair_live tests/test_pair.c)
  target_include_directories(ohacp_periph_test_pair_live PRIVATE ${PROJECT_SOURCE_DIR}/firmware/core)
  target_link_libraries(ohacp_periph_test_pair_live PRIVATE ohacp_periph_core_live ohacp_test_support)
  ohacp_apply_flags(ohacp_periph_test_pair_live)
  ohacp_add_timed_test(periph_pair_live COMMAND ohacp_periph_test_pair_live)

  foreach(v "" _live)
    add_executable(ohacp_periph_test_number${v} tests/test_number.c tests/rig.c)
    target_include_directories(ohacp_periph_test_number${v} PRIVATE ${PROJECT_SOURCE_DIR}/firmware/core)
    target_link_libraries(ohacp_periph_test_number${v} PRIVATE ohacp_periph_core${v} ohacp_test_support)
    ohacp_apply_flags(ohacp_periph_test_number${v})
    ohacp_add_timed_test(periph_number${v} COMMAND ohacp_periph_test_number${v})
  endforeach()
  add_executable(ohacp_periph_test_clock tests/test_clock.c tests/rig.c)
  target_include_directories(ohacp_periph_test_clock PRIVATE ${PROJECT_SOURCE_DIR}/firmware/core)
  target_link_libraries(ohacp_periph_test_clock PRIVATE ohacp_periph_core ohacp_test_support)
  ohacp_apply_flags(ohacp_periph_test_clock)
  ohacp_add_timed_test(periph_clock COMMAND ohacp_periph_test_clock)
  add_executable(ohacp_periph_test_auto_once tests/test_auto_once.c tests/rig.c)
  target_include_directories(ohacp_periph_test_auto_once PRIVATE ${PROJECT_SOURCE_DIR}/firmware/core)
  target_link_libraries(ohacp_periph_test_auto_once PRIVATE ohacp_periph_core ohacp_test_support)
  ohacp_apply_flags(ohacp_periph_test_auto_once)
  ohacp_add_timed_test(periph_auto_once COMMAND ohacp_periph_test_auto_once)
endif()

if(APPLE AND OHACP_PERIPH_APP)
  enable_language(OBJC)
  add_executable(ohacp-periph periph_mac.m periph_mac_main.m)
  target_link_libraries(ohacp-periph PRIVATE ohacp_periph_core "-framework Foundation"
    "-framework CoreBluetooth")
  target_compile_options(ohacp-periph PRIVATE -fobjc-arc -Wall -Wextra -Werror)
  if(OHACP_SANITIZE) # the core library is instrumented: link the runtimes
    target_compile_options(ohacp-periph PRIVATE -fsanitize=address,undefined)
    target_link_options(ohacp-periph PRIVATE -fsanitize=address,undefined)
  endif()
  # Command-line tools need an embedded Info.plist for the Bluetooth permission prompt.
  target_link_options(ohacp-periph PRIVATE
    "LINKER:-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_SOURCE_DIR}/Info.plist")
endif()
