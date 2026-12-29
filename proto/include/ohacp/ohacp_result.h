/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Result codes shared by all proto/ functions. 0 is success, negative values are errors. */
#ifndef OHACP_RESULT_H
#define OHACP_RESULT_H

#define OHACP_OK            0
#define OHACP_E_MALFORMED   (-1) /* input is truncated or violates the wire format */
#define OHACP_E_NOSPACE     (-2) /* output buffer too small */
#define OHACP_E_UNSUPPORTED (-3) /* unknown critical TLV or unsupported value */
#define OHACP_E_RANGE       (-4) /* value outside the range the spec allows */
#define OHACP_E_AUTH        (-5) /* authentication tag or counter check failed */

#endif /* OHACP_RESULT_H */
