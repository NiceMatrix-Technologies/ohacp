/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * OHACP protocol version. Independent of the repository version (version.yaml).
 * Major: incompatible wire-format change. Minor: backward-compatible extension.
 */
#ifndef OHACP_PROTO_VERSION_H
#define OHACP_PROTO_VERSION_H

#define OHACP_PROTOCOL_VERSION_MAJOR 1u
#define OHACP_PROTOCOL_VERSION_MINOR 0u

/* Packed as one byte pair on the wire: (major << 8) | minor. */
#define OHACP_PROTOCOL_VERSION \
    ((OHACP_PROTOCOL_VERSION_MAJOR << 8) | OHACP_PROTOCOL_VERSION_MINOR)

#endif /* OHACP_PROTO_VERSION_H */
