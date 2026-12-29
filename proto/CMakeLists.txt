# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# proto: portable C99 wire-format library shared by the earphone firmware and the phone host engine.
add_library(ohacp_proto STATIC
  src/ohacp_wire.c
  src/ohacp_link.c
  src/ohacp_tlv.c
  src/ohacp_control.c
  src/ohacp_audio.c
  src/ohacp_aes.c
  src/ohacp_cmac.c
  src/ohacp_auth.c
  src/ohacp_msg_session.c
  src/ohacp_msg_recording.c
  src/ohacp_msg_sync.c
  src/ohacp_msg_storage.c
  src/ohacp_msg_caps.c
  src/ohacp_msg_noise.c
  src/ohacp_msg_anc.c
  src/ohacp_msg_notice.c
  src/ohacp_msg_settings.c
  src/ohacp_budget.c)
target_include_directories(ohacp_proto PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
ohacp_apply_flags(ohacp_proto)

if(OHACP_BUILD_TESTS)
  foreach(t crypto link control audio messages storage vectors caps budget noise notice settings anc)
    add_executable(ohacp_proto_test_${t} tests/test_${t}.c)
    target_link_libraries(ohacp_proto_test_${t} PRIVATE ohacp_proto ohacp_test_support)
    ohacp_apply_flags(ohacp_proto_test_${t})
    add_test(NAME proto_${t} COMMAND ohacp_proto_test_${t})
  endforeach()

  foreach(f messages link)
    if(OHACP_FUZZ)
      add_executable(ohacp_fuzz_${f} fuzz/fuzz_${f}.c)
      target_compile_options(ohacp_fuzz_${f} PRIVATE -fsanitize=fuzzer)
      target_link_options(ohacp_fuzz_${f} PRIVATE -fsanitize=fuzzer)
    else()
      add_executable(ohacp_fuzz_${f} fuzz/fuzz_${f}.c ${PROJECT_SOURCE_DIR}/tests/support/fuzz_standalone.c)
      add_test(NAME proto_fuzz_${f} COMMAND ohacp_fuzz_${f} 200000)
    endif()
    target_link_libraries(ohacp_fuzz_${f} PRIVATE ohacp_proto)
    ohacp_apply_flags(ohacp_fuzz_${f})
  endforeach()
endif()
