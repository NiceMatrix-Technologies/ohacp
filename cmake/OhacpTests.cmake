# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
#
# ohacp_add_timed_test(<name> COMMAND <command>... [WORKING_DIRECTORY <dir>])
# A test on a simulated 32-bit millisecond clock (ohacp_test_clock() in tests/support): run as it
# is, and again with the clock crossing 2^31 ms (24.8 days) and 2^32 ms (49.7 days) shortly after
# the start. Devices and phones run that long; a time compared the wrong way stops working there.
function(ohacp_add_timed_test name)
  add_test(NAME ${name} ${ARGN})
  foreach(c 31:0x7FFFF000 31b:0xA0000000 32:0xFFFFF000)
    string(REPLACE ":" ";" c ${c})
    list(GET c 0 suffix)
    list(GET c 1 start)
    add_test(NAME ${name}_clock${suffix} ${ARGN})
    set_tests_properties(${name}_clock${suffix} PROPERTIES ENVIRONMENT "OHACP_TEST_CLOCK=${start}"
                                                           RESOURCE_LOCK ${name})
  endforeach()
  set_tests_properties(${name} PROPERTIES RESOURCE_LOCK ${name}) # they may share files
endfunction()
