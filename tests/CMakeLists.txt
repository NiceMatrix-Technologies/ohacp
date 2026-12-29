# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
add_executable(ohacp_smoke_test smoke/smoke_test.c)
target_link_libraries(ohacp_smoke_test PRIVATE ohacp_proto)
ohacp_apply_flags(ohacp_smoke_test)
add_test(NAME smoke COMMAND ohacp_smoke_test)
