# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
# ohacp-caps-page: build-time generator of the GET_CAPABILITIES page (OHACP_CFG_CAPS_PAGE).
add_executable(ohacp-caps-page caps_page.c caps_example.c)
target_link_libraries(ohacp-caps-page PRIVATE ohacp_proto)
ohacp_apply_flags(ohacp-caps-page)
if(OHACP_BUILD_TESTS)
  add_test(NAME tools_caps_page COMMAND ohacp-caps-page)
endif()
