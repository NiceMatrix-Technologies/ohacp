# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# OpenANC Designer (ADR-0014): measured paths -> OpenANC engine parameters. Host tool, C99, double
# precision; the desktop app calls the core through FFI, the command line uses it directly.
add_library(oad_core STATIC
  core/src/oad_grid.c core/src/oad_tf.c core/src/oad_cascade.c core/src/oad_fit.c core/src/oad_prob.c
  core/src/oad_loop.c core/src/oad_quant.c core/src/oad_design.c core/src/oad_transparency.c
  core/src/oad_cap.c core/src/oad_chol.c core/src/oad_params.c core/src/oad_sha256.c
  core/src/oad_os.c core/src/oad_wav.c core/src/oad_path.c core/src/oad_howl.c core/src/oad_spectrum.c core/src/oad_ear.c
  core/src/oad_table.c core/src/oad_import.c core/src/oad_ini.c core/src/oad_project.c
  core/src/oad_project_keys.c
  core/src/oad_measure.c core/src/oad_run.c core/src/oad_export.c core/src/oad_report.c core/src/oad_key.c
  core/src/oad_json.c core/src/oad_app.c core/src/oad_app_files.c)
target_include_directories(oad_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core/include)
target_link_libraries(oad_core PUBLIC ohacp_dsp PRIVATE ohacp_proto)
if(NOT WIN32)
  target_link_libraries(oad_core PUBLIC m)
endif()
ohacp_apply_flags(oad_core)
target_compile_options(oad_core PRIVATE -O2) # the fit is slow in debug builds with sanitizers

# Sound cards, for the desktop app only.
find_package(Threads)
add_library(oad_sound STATIC sound/oad_sound.c sound/oad_sound_ear.c sound/oad_sound_speaker.c sound/oad_miniaudio.c)
target_include_directories(oad_sound PUBLIC sound PRIVATE core/src)
target_include_directories(oad_sound SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/miniaudio)
target_link_libraries(oad_sound PUBLIC oad_core PRIVATE ${CMAKE_DL_LIBS} Threads::Threads)
ohacp_apply_flags(oad_sound)
set_source_files_properties(sound/oad_miniaudio.c PROPERTIES COMPILE_OPTIONS "-w;-Wno-error;-fno-sanitize=all")

add_executable(openanc-designer cli/oad_main.c)
target_link_libraries(openanc-designer PRIVATE oad_core)
ohacp_apply_flags(openanc-designer)

if(OHACP_BUILD_TESTS)
  add_library(oad_test_plant STATIC core/tests/plant.c core/tests/loop.c core/tests/write_wav.c)
  target_include_directories(oad_test_plant PUBLIC core/tests)
  target_link_libraries(oad_test_plant PUBLIC oad_core ohacp_test_support)
  ohacp_apply_flags(oad_test_plant)
  target_compile_options(oad_test_plant PRIVATE -O2)
  foreach(t fit design files howl ear import)
    add_executable(oad_test_${t} core/tests/test_${t}.c)
    target_link_libraries(oad_test_${t} PRIVATE oad_test_plant)
    ohacp_apply_flags(oad_test_${t})
    add_test(NAME tools_openanc_designer_${t} COMMAND oad_test_${t})
  endforeach()

  # The command line designs a project of the synthetic earphone; the header it exports is compiled
  # into a test that runs it in the real engine.
  add_executable(oad_test_sound sound/test_sound.c)
  target_link_libraries(oad_test_sound PRIVATE oad_sound ohacp_test_support)
  ohacp_apply_flags(oad_test_sound)
  add_test(NAME tools_openanc_designer_sound COMMAND oad_test_sound)

  add_executable(oad_make_project core/tests/make_project.c)
  target_link_libraries(oad_make_project PRIVATE oad_test_plant)
  ohacp_apply_flags(oad_make_project)
  set(oad_project ${CMAKE_CURRENT_BINARY_DIR}/test-project)
  set(oad_header ${CMAKE_CURRENT_BINARY_DIR}/exported/anc_test_earphone.h)
  add_custom_command(OUTPUT ${oad_header}
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${oad_project}
    COMMAND oad_make_project ${oad_project}
    COMMAND openanc-designer path ${oad_project}/speaker-inner.wav ${oad_project}/S1-recorded.csv
    COMMAND openanc-designer design ${oad_project}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/exported
    COMMAND ${CMAKE_COMMAND} -E copy ${oad_project}/designs/1/anc_test_earphone.h ${oad_header}
    DEPENDS oad_make_project openanc-designer VERBATIM)
  add_executable(oad_test_export core/tests/test_export.c ${oad_header})
  target_include_directories(oad_test_export PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/exported
    ${PROJECT_SOURCE_DIR}/firmware/config)
  target_compile_definitions(oad_test_export PRIVATE OHACP_CFG_DEV_MODE=1)
  target_link_libraries(oad_test_export PRIVATE oad_test_plant)
  ohacp_apply_flags(oad_test_export)
  add_test(NAME tools_openanc_designer_export COMMAND oad_test_export ${oad_project})
  add_executable(oad_test_app core/tests/test_app.c)
  add_dependencies(oad_test_app oad_test_export) # makes the project; listing the header twice would make it twice
  target_include_directories(oad_test_app PRIVATE core/src)
  target_link_libraries(oad_test_app PRIVATE oad_test_plant)
  ohacp_apply_flags(oad_test_app)
  add_test(NAME tools_openanc_designer_app COMMAND oad_test_app ${oad_project})
  add_test(NAME tools_openanc_designer_example COMMAND openanc-designer check ${CMAKE_CURRENT_SOURCE_DIR}/app/assets/example)
  # A measurement is never overwritten.
  add_test(NAME tools_openanc_designer_no_overwrite
    COMMAND openanc-designer path ${oad_project}/speaker-inner.wav ${oad_project}/S1-recorded.csv)
  set_tests_properties(tools_openanc_designer_no_overwrite PROPERTIES WILL_FAIL ON)
  # Production firmware (OHACP_CFG_DEV_MODE=0) refuses the debug export.
  add_test(NAME tools_openanc_designer_export_guard
    COMMAND ${CMAKE_C_COMPILER} -fsyntax-only -I ${PROJECT_SOURCE_DIR}/firmware/config
            -I ${PROJECT_SOURCE_DIR}/dsp/include -x c ${oad_header})
  set_tests_properties(tools_openanc_designer_export_guard PROPERTIES
    PASS_REGULAR_EXPRESSION "debug export of the ANC parameters")
endif()
