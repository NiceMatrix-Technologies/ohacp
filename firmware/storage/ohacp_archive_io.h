/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Private helpers shared by ohacp_archive.c: port call wrappers, CRC-16, record (de)coding. */
#ifndef OHACP_ARCHIVE_IO_H
#define OHACP_ARCHIVE_IO_H

#include "ohacp/ohacp_archive.h"

#define OHACP_ARCH_SB_ENT 17u /* magic+gen(u16)+next_id(u32)+next_order(u32)+lost(u32)+crc16 */
#define REC_MAGIC 0xC3u

uint32_t ohacp_arch_round_up(uint32_t n, uint8_t unit);
#define OHACP_ARCH_CRC_INIT 0xFFFFu
uint16_t ohacp_arch_crc16(uint16_t seed, const uint8_t *data, uint32_t len);
int ohacp_arch_is_erased(const uint8_t *buf, uint32_t len);
uint32_t ohacp_arch_le32(const uint8_t *p);
void ohacp_arch_put_le32(uint8_t *p, uint32_t v);

/* Finds the lowest-order USED sector owned by recording_id, or 0xFFFF if none. */
uint16_t ohacp_arch_head_sector(const ohacp_archive_t *a, uint32_t recording_id);
/* Finds the USED sector of recording_id with the lowest order greater than after_order, or
 * 0xFFFF if none. */
uint16_t ohacp_arch_next_sector(const ohacp_archive_t *a, uint32_t recording_id,
                               uint32_t after_order);

/* All three return 0 only if the flash really holds the result: failed reads are repeated,
 * programmed bytes are read back, an erased sector is checked to be blank. */
int ohacp_arch_read(ohacp_archive_t *a, uint32_t addr, uint8_t *buf, uint16_t n);
int ohacp_arch_prog(ohacp_archive_t *a, uint32_t addr, const uint8_t *data, uint32_t n);
int ohacp_arch_erase(ohacp_archive_t *a, uint16_t sector);
/* 1 if the sector can be allocated: erased, checked or not yet. */
int ohacp_arch_is_free(const ohacp_archive_t *a, uint16_t sector);
/* 1 if every byte of the sector is erased. */
int ohacp_arch_sector_blank(ohacp_archive_t *a, uint16_t sector);
/* Persists the counters, switching superblock sectors when the active one is full. */
int ohacp_arch_sb_persist(ohacp_archive_t *a);

/* Decodes the record header+payload at addr (the header must fit in the sector). Returns the
 * total encoded size (>0) on a valid record, 0 if the slot holds no record (erased), <0 on a
 * corrupt record (power cut mid-write) or I/O error; *size is then the encoded size the header
 * claims if that is possible in this sector, else 0. Payload copied into payload_buf if given
 * and it fits. */
int ohacp_arch_read_record(ohacp_archive_t *a, uint32_t addr, ohacp_arec_t *rec,
                           uint8_t *payload_buf, uint32_t payload_cap, uint32_t *size);
/* Encodes and programs one record at addr. Returns 0 on success, <0 on I/O error. */
int ohacp_arch_write_record(uint32_t addr, ohacp_archive_t *a, const ohacp_arec_t *rec,
                            const uint8_t *payload);

#endif /* OHACP_ARCHIVE_IO_H */
