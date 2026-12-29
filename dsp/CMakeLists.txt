# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# dsp: audio processing, separate from the recording protocol (ADR-0013). Noise suppressor:
# fixed-point C99, used by the earphone firmware (uplink or recording branch) and the phone.
add_library(ohacp_dsp STATIC src/ohacp_nr.c src/ohacp_dsp_fft.c src/ohacp_nr_tables.c src/ohacp_anc.c
  src/ohacp_anc_check.c src/ohacp_anc_block.c src/ohacp_sweep.c)
target_include_directories(ohacp_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
ohacp_apply_flags(ohacp_dsp)

if(OHACP_BUILD_TESTS)
  add_executable(ohacp_dsp_test_nr tests/test_nr.c)
  target_link_libraries(ohacp_dsp_test_nr PRIVATE ohacp_dsp ohacp_test_support)
  if(NOT WIN32)
    target_link_libraries(ohacp_dsp_test_nr PRIVATE m)
  endif()
  ohacp_apply_flags(ohacp_dsp_test_nr)
  add_test(NAME dsp_nr COMMAND ohacp_dsp_test_nr)

  add_executable(ohacp_dsp_test_anc tests/test_anc.c)
  target_link_libraries(ohacp_dsp_test_anc PRIVATE ohacp_dsp ohacp_test_support)
  if(NOT WIN32)
    target_link_libraries(ohacp_dsp_test_anc PRIVATE m)
  endif()
  ohacp_apply_flags(ohacp_dsp_test_anc)
  add_test(NAME dsp_anc COMMAND ohacp_dsp_test_anc)

  add_executable(ohacp_dsp_test_anc_debug tests/test_anc_debug.c)
  target_link_libraries(ohacp_dsp_test_anc_debug PRIVATE ohacp_dsp ohacp_proto ohacp_test_support)
  ohacp_apply_flags(ohacp_dsp_test_anc_debug)
  add_test(NAME dsp_anc_debug COMMAND ohacp_dsp_test_anc_debug)
endif()

if(OHACP_BUILD_TESTS)
  foreach(f nr anc)
    if(OHACP_FUZZ)
      add_executable(ohacp_fuzz_${f} fuzz/fuzz_${f}.c)
      target_compile_options(ohacp_fuzz_${f} PRIVATE -fsanitize=fuzzer)
      target_link_options(ohacp_fuzz_${f} PRIVATE -fsanitize=fuzzer)
    else()
      add_executable(ohacp_fuzz_${f} fuzz/fuzz_${f}.c ${PROJECT_SOURCE_DIR}/tests/support/fuzz_standalone.c)
      add_test(NAME dsp_fuzz_${f} COMMAND ohacp_fuzz_${f} 3000)
    endif()
    target_link_libraries(ohacp_fuzz_${f} PRIVATE ohacp_dsp)
    ohacp_apply_flags(ohacp_fuzz_${f})
  endforeach()
endif()
