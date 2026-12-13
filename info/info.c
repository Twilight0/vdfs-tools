/**
 * VDFS4 -- Vertically Deliberate improved performance File System
 *
 * Standalone volume-info tool (new in this fork): prints the VDFS4
 * superblock and extended superblock of an image. Upstream shipped
 * the info.vdfs Makefile target but no info/ sources in the
 * opensource drops, so this implementation reads the superblocks
 * directly (no lib objects) and verifies the superblock CRC32 with
 * the same raw (kernel-style) CRC used by lib/crc32.c.
 *
 * Copyright 2013 by Samsung Electronics, Inc. (on-disk formats)
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <endian.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "vdfs_tools.h"

#define INFO_CRC_TABLE_SIZE 256

static uint32_t info_crc_table[INFO_CRC_TABLE_SIZE];
static int info_crc_table_ready;

static void info_crc32_init_table(void)
{
	uint32_t crc;
	int i, j;

	if (info_crc_table_ready)
		return;
	for (i = 0; i < INFO_CRC_TABLE_SIZE; i++) {
		crc = (uint32_t)i;
		for (j = 0; j < 8; j++)
			crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320U : crc >> 1;
		info_crc_table[i] = crc;
	}
	info_crc_table_ready = 1;
}

/* Same convention as lib/crc32.c vdfs4_crc32():
 * crc32_body(0, buf, len) with no initial/final inversion. */
static uint32_t info_crc32(const unsigned char *buf, uint32_t len)
{
	uint32_t crc = 0;
	uint32_t i;

	info_crc32_init_table();
	for (i = 0; i < len; i++)
		crc = info_crc_table[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
	return crc;
}

static void print_uuid(const char *label, const uint8_t *uuid)
{
	int i;

	printf("%-28s: ", label);
	for (i = 0; i < 16; i++)
		printf("%02x%s", uuid[i], i == 15 ? "\n" : "-");
}

static void print_extent(const char *label, const struct vdfs4_extent *ext)
{
	printf("%-28s: begin=%" PRIu64 " length=%" PRIu64 " (blocks)\n",
	       label, (uint64_t)le64toh(ext->begin),
	       (uint64_t)le64toh(ext->length));
}

static void usage(const char *prog)
{
	fprintf(stderr,
		"Utility for printing VDFS4 volume information\n"
		"Usage: %s [options] image_name\n"
		"Possible options are:\n"
		"-h, --help\tPrint this usage information\n",
		prog);
}

int main(int argc, char *argv[])
{
	struct vdfs4_super_block sb;
	struct vdfs4_extended_super_block esb;
	struct stat st;
	uint64_t created;
	uint32_t calc_crc, stored_crc;
	int fd, i;

	if (argc < 2 || (argc == 2 &&
			 (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")))) {
		usage(argv[0]);
		return argc < 2 ? 1 : 0;
	}
	if (argc != 2) {
		usage(argv[0]);
		return 1;
	}

	fd = open(argv[1], O_RDONLY);
	if (fd < 0) {
		fprintf(stderr, "info.vdfs: cannot open %s: %s\n",
			argv[1], strerror(errno));
		return 1;
	}
	if (fstat(fd, &st) < 0) {
		fprintf(stderr, "info.vdfs: cannot stat %s: %s\n",
			argv[1], strerror(errno));
		close(fd);
		return 1;
	}

	if (pread(fd, &sb, sizeof(sb),
		  (off_t)(VDFS4_SB_OFFSET * SECTOR_SIZE)) != (ssize_t)sizeof(sb) ||
	    pread(fd, &esb, sizeof(esb),
		  (off_t)((VDFS4_SB_OFFSET + SB_SIZE_IN_SECTOR) * SECTOR_SIZE))
		    != (ssize_t)sizeof(esb)) {
		fprintf(stderr, "info.vdfs: short read on superblocks\n");
		close(fd);
		return 1;
	}
	close(fd);

	if (memcmp(sb.signature, VDFS4_SB_SIGNATURE,
		   strlen(VDFS4_SB_SIGNATURE))) {
		fprintf(stderr, "info.vdfs: wrong superblock magic\n");
		return 1;
	}

	calc_crc = info_crc32((const unsigned char *)&sb,
			      sizeof(sb) - sizeof(sb.checksum));
	stored_crc = le32toh(sb.checksum);

	printf("VDFS4 volume information: %s\n", argv[1]);
	printf("%-28s: %ld bytes\n", "image file size", (long)st.st_size);
	printf("%-28s: %.4s\n", "signature", sb.signature);
	printf("%-28s: %.4s\n", "layout version", sb.layout_version);
	printf("%-28s: %" PRIu64 "\n", "maximum blocks count",
	       (uint64_t)le64toh(sb.maximum_blocks_count));

	created = (uint64_t)le32toh(sb.creation_timestamp.seconds) |
		  ((uint64_t)le32toh(sb.creation_timestamp.seconds_high) << 32);
	printf("%-28s: %" PRIu64 " (%u ns)\n", "creation timestamp (unix)",
	       created, (unsigned)le32toh(sb.creation_timestamp.nanoseconds));
	if (created > 0 && created < 4102444800ULL) {
		time_t t = (time_t)created;
		char *s = ctime(&t);

		if (s)
			printf("%-28s: %s", "creation time (UTC)",
			       s[0] ? s : "");
	}
	print_uuid("volume uuid", sb.volume_uuid);
	printf("%-28s: %.16s\n", "volume name", sb.volume_name);
	printf("%-28s: %.64s\n", "mkfs version", sb.mkfs_version);
	printf("%-28s: %u (=%u bytes)\n", "log block size",
	       sb.log_block_size, 1U << sb.log_block_size);
	printf("%-28s: %u (=%u bytes)\n", "log super page size",
	       sb.log_super_page_size, 1U << sb.log_super_page_size);
	printf("%-28s: %u\n", "log erase block size", sb.log_erase_block_size);
	printf("%-28s: %u\n", "case insensitive", sb.case_insensitive);
	printf("%-28s: %u\n", "read only", sb.read_only);
	printf("%-28s: %u\n", "image crc32 present", sb.image_crc32_present);
	printf("%-28s: %u\n", "force full decomp decrypt",
	       sb.force_full_decomp_decrypt);
	printf("%-28s: %u\n", "hash type", sb.hash_type);
	printf("%-28s: %u\n", "encryption flags", sb.encryption_flags);
	printf("%-28s: %u\n", "sign type", sb.sign_type);
	printf("%-28s: %" PRIu64 "\n", "image inode count",
	       (uint64_t)le64toh(sb.image_inode_count));
	printf("%-28s: 0x%08x\n", "exsb checksum",
	       (unsigned)le32toh(sb.exsb_checksum));
	printf("%-28s: 0x%08x\n", "basetable checksum",
	       (unsigned)le32toh(sb.basetable_checksum));
	printf("%-28s: 0x%08x\n", "meta hashtable checksum",
	       (unsigned)le32toh(sb.meta_hashtable_checksum));
	printf("%-28s: 0x%08x (computed) vs 0x%08x (stored): %s\n",
	       "superblock checksum", calc_crc, stored_crc,
	       calc_crc == stored_crc ? "OK" : "MISMATCH");

	printf("\nExtended superblock:\n");
	printf("%-28s: %" PRIu64 "\n", "files count",
	       (uint64_t)le64toh(esb.files_count));
	printf("%-28s: %" PRIu64 "\n", "folders count",
	       (uint64_t)le64toh(esb.folders_count));
	print_extent("volume body", &esb.volume_body);
	printf("%-28s: %u\n", "mount counter", (unsigned)le32toh(esb.mount_counter));
	printf("%-28s: %u\n", "sync counter", (unsigned)le32toh(esb.sync_counter));
	printf("%-28s: %u\n", "umount counter", (unsigned)le32toh(esb.umount_counter));
	printf("%-28s: %u\n", "generation", (unsigned)le32toh(esb.generation));
	print_extent("debug area", &esb.debug_area);
	printf("%-28s: %u\n", "meta tbc", (unsigned)le32toh(esb.meta_tbc));
	print_extent("tables", &esb.tables);
	for (i = 0; i < VDFS4_META_BTREE_EXTENTS; i++) {
		char label[32];

		if (!le64toh(esb.meta[i].length) &&
		    !le64toh(esb.meta[i].begin))
			continue;
		snprintf(label, sizeof(label), "meta extent %d", i);
		print_extent(label, &esb.meta[i]);
	}
	printf("%-28s: %" PRIu64 " blocks (%" PRIu64 " bytes)\n",
	       "volume blocks count",
	       (uint64_t)le64toh(esb.volume_blocks_count),
	       (uint64_t)le64toh(esb.volume_blocks_count) <<
		       sb.log_block_size);
	printf("%-28s: %u\n", "crc flag", esb.crc);
	print_uuid("volume uuid (esb)", esb.volume_uuid);
	printf("%-28s: %" PRIu64 " KiB\n", "kbytes written",
	       (uint64_t)le64toh(esb.kbytes_written));
	print_extent("meta hashtable area", &esb.meta_hashtable_area);
	printf("%-28s: 0x%08x\n", "extended sb checksum",
	       (unsigned)le32toh(esb.checksum));

	return calc_crc == stored_crc ? 0 : 2;
}
