# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# firmware: portable C99 device core. Vendor projects add these sources to their own build with
# their own ohacp_config.h first on the include path (see firmware/README.md).
set(OHACP_FIRMWARE_SOURCES
  core/ohacp_dev.c
  core/ohacp_dev_dispatch.c
  core/ohacp_dev_ctl.c
  core/ohacp_dev_tx.c
  core/ohacp_dev_queue.c
  core/ohacp_dev_settings.c
  core/ohacp_dev_seg.c
  core/ohacp_dev_seg_cfg.c
  core/ohacp_dev_capture.c
  core/ohacp_dev_clock.c
  core/ohacp_dev_live.c
  core/ohacp_dev_live_seg.c
  core/ohacp_dev_archive.c
  core/ohacp_dev_auto.c
  core/ohacp_dev_archive_mig.c
  core/ohacp_dev_archive_room.c
  core/ohacp_dev_archive_idx.c
  core/ohacp_dev_fetch_arc.c
  core/ohacp_dev_store.c
  core/ohacp_dev_store_cap.c
  core/ohacp_dev_store_req.c
  core/ohacp_dev_store_list.c
  core/ohacp_dev_fetch.c
  core/ohacp_dev_flow.c
  core/ohacp_dev_rec.c
  core/ohacp_dev_rec_id.c
  core/ohacp_dev_rec_state.c
  core/ohacp_dev_noise.c
  core/ohacp_dev_noise_audio.c
  core/ohacp_dev_measure.c
  core/ohacp_dev_anc_load.c
  core/ohacp_dev_audio_path.c
  core/ohacp_dev_number.c
  core/ohacp_dev_notice.c
  core/ohacp_dev_notice_write.c
  core/ohacp_dev_notice_audio.c
  core/ohacp_dev_tws.c
  core/ohacp_dev_tws_sync.c
  core/ohacp_dev_tws_rec.c
  core/ohacp_dev_tws_switch.c
  core/ohacp_dev_tws_part.c
  storage/ohacp_ring.c
  storage/ohacp_spool.c
  storage/ohacp_archive.c
  storage/ohacp_archive_write.c
  storage/ohacp_archive_read.c
  storage/ohacp_archive_io.c
  security/ohacp_dev_bind.c
  security/ohacp_dev_auth.c)
list(TRANSFORM OHACP_FIRMWARE_SOURCES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/)
set(OHACP_FIRMWARE_SOURCES ${OHACP_FIRMWARE_SOURCES} PARENT_SCOPE)
add_library(ohacp_firmware STATIC ${OHACP_FIRMWARE_SOURCES})
target_include_directories(ohacp_firmware PUBLIC include config)
target_link_libraries(ohacp_firmware PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
ohacp_apply_flags(ohacp_firmware)

# Without noise control a vendor project needs nothing of dsp/: every source compiles without its headers.
if(OHACP_BUILD_TESTS)
  add_library(ohacp_firmware_without_dsp OBJECT ${OHACP_FIRMWARE_SOURCES})
  target_include_directories(ohacp_firmware_without_dsp PRIVATE include config)
  target_link_libraries(ohacp_firmware_without_dsp PRIVATE ohacp_proto ohacp_codec)
  ohacp_apply_flags(ohacp_firmware_without_dsp)
endif()

# The Nano profile (ADR-0011) as its own library, so its tests build next to the default one.
# ..._nano_pt: the same, forwarding call-codec frames only (OHACP_CFG_PCM_INPUT=0).
foreach(v nano nano_pt)
  add_library(ohacp_firmware_${v} STATIC ${OHACP_FIRMWARE_SOURCES})
  target_include_directories(ohacp_firmware_${v} PUBLIC include config)
  target_compile_definitions(ohacp_firmware_${v} PUBLIC OHACP_PROFILE_NANO)
  target_link_libraries(ohacp_firmware_${v} PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
  ohacp_apply_flags(ohacp_firmware_${v})
endforeach()
target_compile_definitions(ohacp_firmware_nano_pt PUBLIC OHACP_CFG_PCM_INPUT=0)

# Noise control with uplink noise reduction (spec 3.10), as its own library for its tests.
add_library(ohacp_firmware_noise STATIC ${OHACP_FIRMWARE_SOURCES})
target_include_directories(ohacp_firmware_noise PUBLIC include config)
target_compile_definitions(ohacp_firmware_noise PUBLIC OHACP_CFG_NOISE_CONTROL=1 OHACP_CFG_NR_UPLINK=1
  OHACP_CFG_ANC_ENGINE=1)
target_link_libraries(ohacp_firmware_noise PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
ohacp_apply_flags(ohacp_firmware_noise)

# Development firmware with ANC debugging (spec 3.13), as its own library for its tests.
add_library(ohacp_firmware_anc_debug STATIC ${OHACP_FIRMWARE_SOURCES})
target_include_directories(ohacp_firmware_anc_debug PUBLIC include config)
target_compile_definitions(ohacp_firmware_anc_debug PUBLIC OHACP_CFG_NOISE_CONTROL=1 OHACP_CFG_ANC_ENGINE=1
  OHACP_CFG_DEV_MODE=1 OHACP_CFG_ANC_DEBUG=1 OHACP_CFG_SPOOL_BYTES=32768 OHACP_CFG_TWS=1)
target_link_libraries(ohacp_firmware_anc_debug PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
ohacp_apply_flags(ohacp_firmware_anc_debug)

# Call recording notice (spec 5.11) without noise control, as its own library for its tests.
add_library(ohacp_firmware_notice STATIC ${OHACP_FIRMWARE_SOURCES})
target_include_directories(ohacp_firmware_notice PUBLIC include config)
target_compile_definitions(ohacp_firmware_notice PUBLIC OHACP_CFG_RECORDING_NOTICE=1)
target_link_libraries(ohacp_firmware_notice PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
ohacp_apply_flags(ohacp_firmware_notice)

# Two earbuds (spec 5.8, ADR-0017) with every other feature, as its own library for its tests.
add_library(ohacp_firmware_tws STATIC ${OHACP_FIRMWARE_SOURCES})
target_include_directories(ohacp_firmware_tws PUBLIC include config)
target_compile_definitions(ohacp_firmware_tws PUBLIC OHACP_CFG_TWS=1 OHACP_CFG_NOISE_CONTROL=1
  OHACP_CFG_RECORDING_NOTICE=1)
target_link_libraries(ohacp_firmware_tws PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
ohacp_apply_flags(ohacp_firmware_tws)

# Call number and device settings on a single earphone (no OHACP_CFG_TWS): compiled only; what they do is
# tested with the emulated pair.
add_library(ohacp_firmware_manage STATIC ${OHACP_FIRMWARE_SOURCES})
target_include_directories(ohacp_firmware_manage PUBLIC include config)
target_compile_definitions(ohacp_firmware_manage PUBLIC OHACP_CFG_CALL_NUMBER=1 OHACP_CFG_SETTINGS=1)
target_link_libraries(ohacp_firmware_manage PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
ohacp_apply_flags(ohacp_firmware_manage)

# Every optional feature in one build, for the fuzz target.
if(OHACP_BUILD_TESTS)
  add_library(ohacp_firmware_full STATIC ${OHACP_FIRMWARE_SOURCES})
  target_include_directories(ohacp_firmware_full PUBLIC include config)
  target_compile_definitions(ohacp_firmware_full PUBLIC OHACP_CFG_NOISE_CONTROL=1 OHACP_CFG_NR_UPLINK=1
    OHACP_CFG_RECORDING_NOTICE=1 OHACP_CFG_NOTICE_MAX_MS=1000 OHACP_CFG_SPOOL_BYTES=6144 OHACP_CFG_TWS=1
    OHACP_CFG_CALL_NUMBER=1 OHACP_CFG_SETTINGS=1)
  target_link_libraries(ohacp_firmware_full PUBLIC ohacp_proto ohacp_codec ohacp_dsp)
  ohacp_apply_flags(ohacp_firmware_full)

  add_library(ohacp_dev_harness STATIC tests/dev_harness.c)
  target_include_directories(ohacp_dev_harness PUBLIC tests)
  target_link_libraries(ohacp_dev_harness PUBLIC ohacp_firmware ohacp_test_support)
  ohacp_apply_flags(ohacp_dev_harness)

  foreach(t dev_security spool_store rec_id)
    add_executable(ohacp_firmware_test_${t} tests/test_${t}.c)
    target_link_libraries(ohacp_firmware_test_${t} PRIVATE ohacp_dev_harness)
    ohacp_apply_flags(ohacp_firmware_test_${t})
    ohacp_add_timed_test(firmware_${t} COMMAND ohacp_firmware_test_${t})
  endforeach()
  target_include_directories(ohacp_firmware_test_rec_id PRIVATE core)

  add_executable(ohacp_firmware_test_anc_debug tests/test_anc_debug.c tests/dev_harness.c)
  target_include_directories(ohacp_firmware_test_anc_debug PRIVATE tests core)
  target_link_libraries(ohacp_firmware_test_anc_debug PRIVATE ohacp_firmware_anc_debug ohacp_test_support)
  ohacp_apply_flags(ohacp_firmware_test_anc_debug)
  ohacp_add_timed_test(firmware_anc_debug COMMAND ohacp_firmware_test_anc_debug)

  foreach(t archive archive_power archive_faults)
    add_executable(ohacp_firmware_test_${t} tests/test_${t}.c)
    target_link_libraries(ohacp_firmware_test_${t} PRIVATE ohacp_firmware ohacp_test_support)
    ohacp_apply_flags(ohacp_firmware_test_${t})
    add_test(NAME firmware_${t} COMMAND ohacp_firmware_test_${t})
  endforeach()

  foreach(f dev dev_rec dev_anc) # dev_anc: dev_rec with ANC debugging
    string(REPLACE dev_anc dev_rec source ${f})
    if(OHACP_FUZZ)
      add_executable(ohacp_fuzz_${f} fuzz/fuzz_${source}.c)
      target_compile_options(ohacp_fuzz_${f} PRIVATE -fsanitize=fuzzer)
      target_link_options(ohacp_fuzz_${f} PRIVATE -fsanitize=fuzzer)
    else()
      add_executable(ohacp_fuzz_${f} fuzz/fuzz_${source}.c ${PROJECT_SOURCE_DIR}/tests/support/fuzz_standalone.c)
      set(iterations 200000)
      if(source STREQUAL "dev_rec")
        set(iterations 20000) # every input binds and authenticates first
      endif()
      add_test(NAME firmware_fuzz_${f} COMMAND ohacp_fuzz_${f} ${iterations})
    endif()
    if(f STREQUAL "dev_rec")
      target_link_libraries(ohacp_fuzz_${f} PRIVATE ohacp_firmware_full)
    elseif(f STREQUAL "dev_anc")
      target_link_libraries(ohacp_fuzz_${f} PRIVATE ohacp_firmware_anc_debug)
    else()
      target_link_libraries(ohacp_fuzz_${f} PRIVATE ohacp_firmware)
    endif()
    ohacp_apply_flags(ohacp_fuzz_${f})
  endforeach()
endif()
