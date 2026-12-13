# vdfs-tools — Samsung VDFS4 tools (modern port)

Userspace tools for **VDFS4** (*Vertically Deliberate File System*), the
filesystem Samsung uses for Tizen TV firmware (`platform.img` rootfs
volumes), plus a general POSIX tool suite for creating/inspecting them.

This repository is a maintained fork of
[HinTak/vdfs-tools](https://github.com/HinTak/vdfs-tools) (Hin-Tak Leung's
restoration of Samsung's open-source `vdfs4-tools` releases), based on
upstream `master` at commit `b87531e` (tools version **1.43-191204**).
It adds a port to current toolchains (GCC 16 / glibc / OpenSSL 3) against
**system** zlib/lzo/OpenSSL libraries instead of the bundled historical
tarballs, and fixes `unpack.vdfs` so it works on ordinary,
non-SMACK, unprivileged Linux hosts.

Original sources are copyright Samsung Electronics, Inc. (see file
headers); the tools are GPL-2.0-or-later (see *License*).

## Tool status

| Tool | Binary | Status |
|------|--------|--------|
| Unpack a VDFS4 image to a directory tree | `unpack.vdfs` | ✅ Builds and fully tested (see *Testing*) |
| Create a VDFS4 image | `mkfs.vdfs` | ✅ Builds, smoke-tested |
| Compress/decompress/inspect single files | `tune.vdfs` | ✅ Builds, smoke-tested |
| Filesystem check | `fsck.vdfs` | ❌ Not built — see *Known limitations* |
| Image info | `info.vdfs` | ❌ Not built — no `info/` sources in the pinned upstream tree |

## Requirements

- C compiler (`gcc`) and `make`
- System development libraries/headers:
  - zlib (`zlib.h`, `-lz`)
  - LZO 2 (`lzo/lzoconf.h`, `lzo/lzo1x.h`, `-llzo2`)
  - OpenSSL (`libcrypto`, headers under `/usr/include/openssl`)
- Arch Linux: `base-devel openssl lzo zlib`
- Debian/Ubuntu: `build-essential libssl-dev liblzo2-dev zlib1g-dev`

The bundled historical tarballs (`openssl/openssl-1.0.1g.tar.gz`,
`zlib/*.tar.gz`, `lzolib/*.tar.gz`) are **no longer used** by the build;
OpenSSL 1.0.1g in particular does not compile with current GCC.

## Building

```sh
export CFLAGS="-O2 -std=gnu99 -fcommon -I/usr/include/lzo"
make unpack mkfs tune
```

The extra flags are needed for this codebase:

- `-std=gnu99` — the sources predate C11; `gnu89`-style inline semantics
  were also observed to matter in old snapshots, `gnu99` is the tested mode.
- `-fcommon` — several globals are defined in headers (tentative
  definitions); required since GCC 10 defaults to `-fno-common`.
- `-I/usr/include/lzo` — old sources include `<lzoconf.h>` / `<lzo1x.h>`
  unprefixed. (Newer snapshots of `lib/` include `<lzo/...>`; this tree's
  include layout is what it is, hence the `-I`.)

Produces `unpack.vdfs`, `mkfs.vdfs`, `tune.vdfs` in the repository root.
`make clean` removes objects and binaries.

### Arch packaging

A ready-to-use Arch `PKGBUILD` is in [`packaging/arch/PKGBUILD`](packaging/arch/PKGBUILD):

```sh
cd packaging/arch
makepkg -si        # or: makepkg && sudo pacman -U vdfs-tools-*.pkg.tar.zst
```

It installs the three binaries to `/usr/bin/unpack.vdfs`,
`/usr/bin/mkfs.vdfs`, `/usr/bin/tune.vdfs`.

## Usage

### `unpack.vdfs` — extract a VDFS4 image

```
Usage: unpack.vdfs4 [options] image_name
Possible options are:
-o dir_name or --out_dir name     Output directory name
-v or --verbose                   Verbose mode of execution
-d dump_filename or --dump dump_filename
                                  Dump runtime information into file dump_file
-N or --no-decode                 not decompress tuned files inside of volume
-c or --config file               print list of files inside of volume with type to file
```

Examples:

```sh
# Extract a decrypted platform.img (plain VDFS4 volume)
./unpack.vdfs -o extracted/platform decrypted/platform.img

# List the contents of a volume without extracting files (-c writes the list)
./unpack.vdfs -o /tmp/out -c contents.txt firmware/platform.img
```

Notes:

- The input must be a **plain VDFS4 image file** (or block device).
  Encrypted Samsung firmware containers (`upgrade.msd`, `*.zip`) must be
  decrypted first with an external tool (e.g. SamyGO `msddecrypt`).
- The output tree mirrors the volume root (no extra prefix directory).
- Hardlinks recorded in the volume are recreated at the end of the run.
- Without `-o`, output goes to the default root path (`./unpack` area
  behaviour is unchanged from upstream; always pass `-o` in scripts).

### `mkfs.vdfs` — create a VDFS4 image

```
usage: mkfs.vdfs filename
[-i,--image-creation] [-r,--root-dir directory] [-z,--volume-size size[K|M|G]]
[-c,--compressor gzip|zlib|lzo] [-s,--sign 1024|2048|file] [-h,--hash-type sha256|sha1|md5]
[-v,--verbose] [-j,--jobs jobcount] [-V,--Verbose] [--dry-run] [--help] [--version]
```

Run `mkfs.vdfs --help` for the full (expert) option list. Typical use —
create a read-only compressed image from a directory tree written for a
Samsung TV rootfs — follows upstream examples; signing (`-s`) uses either
Samsung's built-in debug key (`1024`/`2048`) or an RSA private key file.

### `tune.vdfs` — per-file compress/decompress/inspect

```
Usage: tune.vdfs4 <command>[v [verbose_lvl]] [file] < -o [output file] >
--compress [zlib/lzo/gzip/zhw/default] src_file -o dst_file
--decompress src_file -o dst_file
-t [ON/OFF] [file]   set decode (decompression) status for file
-H [rsa private key file]   sign file (only with compress)
-b block_size        chunk block size for compress/decompress
--sha256 / --sha1    hash algorithm when signing (default MD5)
# plain file name argument prints file information
```

## What was changed in this fork

Base: upstream `b87531e` ("Applying 1.32-190226 to 1.43-191204 diff").
`git diff b87531e..HEAD` is the complete delta:

### Build system (`Makefile`)

- Link **system** `-lz`, `-llzo2`, `-lcrypto` instead of building the
  bundled zlib/lzo/OpenSSL-1.0.1g tarballs; dropped the corresponding
  `zlib`/`lzo`/`openssl` sub-build prerequisites from the
  `mkfs`/`unpack`/`tune`/`fsck`/`test`/`btrtst`/`info` targets and
  pointed `OPENSSL_DIR` at `/usr`.

### OpenSSL 3 port (`lib/encrypt.c`, `mkfs/mkfs.c`)

OpenSSL 1.1 made `RSA` opaque and OpenSSL 3 removed several low-level
helpers the original code used directly:

- `create_rsa()` no longer pokes `rsa->n/d/e/p/q/dmp1/dmq1/iqmp`,
  `rsa->meth->init()` or the blinding fields. Key material is now
  installed with `RSA_set0_key()` / `RSA_set0_factors()` /
  `RSA_set0_crt_params()` (which take ownership of the `BIGNUM`s);
  CRT parameters `dmp1`/`dmq1`/`iqmp` are computed from local
  `BIGNUM`s exactly as before.
- `encrypt_chunk()` reimplementes AES-CTR directly on `AES_encrypt()`:
  keystream block = AES(counter), counter = nonce‖offset incremented
  as a 128-bit big-endian integer — bit-identical to the removed
  `AES_ctr128_encrypt()`. (AES-CTR is symmetric, so the same routine
  encrypts on write and decrypts on read.)
- `mkfs/mkfs.c` shared the RSA key with worker threads via
  `malloc(sizeof(RSA))` + `memcpy` of the struct. It now shares via
  `RSA_up_ref()` and releases with `RSA_free()`.

### Unpack on unprivileged / non-SMACK hosts

Samsung's tools were only ever run on SMACK-enabled Tizen hosts (usually
as root). On a generic distro three latent bugs made `unpack.vdfs`
unusable; all are fixed here:

- **`lib/bnode.c` — use-after-free.** `vdfs4_put_bnode()` in
  `VDFS4_TOOLS_GET_BNODE_FROM_VOLUME_PUT` mode freed `bnode->data` and
  `bnode` while the bnode was still linked in `btree->bnode_list`
  (the cache `vdfs4_get_bnode_from_volume()` searches). Later cache
  hits returned freed/reused memory (crashes like
  `free(): invalid pointer` mid-walk). Cached bnodes are owned by the
  list and freed by `vdfs4_release_bnode_list()` at teardown, so
  `put_bnode` is now a no-op in this mode (as it already was in
  `FROM_MEM` mode).
- **`lib/xattr.c` — SMACK xattrs are not fatal.** `unpack_xattr()`
  aborted the whole unpack on the first `setxattr(security.SMACK64)`
  failure (`EPERM` everywhere without SMACK). `EPERM`/`EOPNOTSUPP`
  are now logged as warnings and that attribute is skipped.
- **`unpack/unpack.c` — double-release of catalog records.**
  `make_folder_list()` and `create_all_folders()` take ownership of
  (and release) the record they are passed, but `unpack_files()`
  released it again on its error path. Ownership is now transferred
  explicitly (`cat_rec = NULL` after each helper, guarded release),
  which also removes the crash that the xattr error above triggered.
- **`unpack/unpack.c` — directory modes.** `_mkdir()` created
  directories with the volume's (typically read-only, e.g. `0555`)
  modes; as root that is fine, unprivileged `mkdir` inside them then
  fails with `EACCES`. Created directories now have owner
  `rwx` forced (`mode | 0700`).
- **`unpack/unpack.c` — device nodes.** `create_spec_file()` returned
  `-EPERM` for every non-root invocation, aborting the unpack.
  Device nodes are now skipped with a warning when unprivileged
  (a TV recreates `/dev` via devtmpfs at boot anyway).

### API drift vs. the bundled lib (compile fixes)

`unpack.c`/`tune.c`/`fsck.c` in this tree were restored by upstream
from `vdfs4-tools.0010.tar.gz` while `lib/`+`include/` are the newer
1.32/1.43 sources, so several call sites no longer match:

- `decode_file()` gained an `encryption_key` parameter — pass `NULL`
  (no AES key; encrypted chunks then error out in the lib as before).
- `encode_file()` signature reordered (`log_chunk_size`/`tmp_dir`/
  `block`/`thread_num` … `do_encrypt`/`pfile` added) — `tune.c`
  updated to the current form used by `lib/compress.c` itself.
- `check_file_before_compress()` gained `min_comp_size` — pass `-1`
  (library default `MIN_COMPRESSED_FILE_SIZE`).
- `analyse_existing_file()` gained an optional descriptor out-param —
  pass `NULL`.
- Superblock `mkfs_git_branch`/`mkfs_git_hash` fields were replaced
  by a single `mkfs_version[64]` — the layout-version error message
  updated accordingly (the `old_vdfs4_super_block` path is gone).
- `makedev()` needs `<sys/sysmacros.h>` on glibc ≥ 2.28.
- **Dlink shim:** directory-link records (`VDFS4_CATALOG_DLINK_RECORD`
  `0x04`, `struct vdfs4_dlink_info`, `struct vdfs4_catalog_dlink_record`,
  `SIGNED_DLINK`, `sbi->dl_inf`) were removed from the lib in 1.32.
  `unpack.c` keeps local definitions of those types/constants and a
  file-static `unpack_dl_inf` in place of `sbi->dl_inf`, so the
  original code compiles unchanged. With the current lib no dlink
  records are ever produced (record type `0x04` is unassigned), so
  these paths are unreachable — see *Known limitations*.

## Testing

Verified against a real Samsung TV firmware image:

- **Device/image:** Samsung UE49RU7372UXXH (`19_MUSEL_UHD_BASIC`),
  official firmware **T-MSLDEUC-1510.0**, decrypted `platform.img`
  (VDFS layout **2007**, mkfs `1.31-181206`, SHA-256-authenticated
  compressed files, i.e. descriptor magic `hZip`).
- **Result:** `./unpack.vdfs -o out platform.img` exits 0 in ~33 s:
  **38,318 regular files + 1,854 symlinks** (~2.0 GB), including every
  authenticated binary — e.g. `usr/bin/SWUCoreTV`,
  `usr/lib/libsdbd_plugin.so`, `usr/bin/bash`, `usr/bin/key-manager`,
  `usr/sbin/wpa_supplicant`, `usr/lib/libchromium-ewk.so`,
  `usr/bin/contents-recognition-service` (all valid stripped ARM ELFs).
- **Cross-check:** the Rust tool
  [`gtors/vdfs-unpack`](https://github.com/gtors/vdfs-unpack) extracts
  the same image but fails on exactly 57 files — it treats `hZip`
  regions as a single zlib stream instead of doing the reference
  chunk-table walk with the SHA-256 auth skip
  (`hash_len*(ext_n+1) + sign_len`) that `lib/decompress.c` implements.
  `unpack.vdfs` from this fork recovers all 57 (set difference between
  the two extractions is exactly those 57 files, plus the 7 `/dev/*`
  placeholders the Rust tool fakes as regular files).
- `mkfs.vdfs` / `tune.vdfs`: build and print usage/version correctly
  (`1.43-191204`).

## Known limitations

- **`fsck.vdfs` is not built.** The fsck sources restored from
  `vdfs4-tools.0010` use `struct vdfs4_debug_record` /
  `vdfs4_debug_descriptor` (debug-area types removed from the 1.32+
  headers) and the old `sbi->image_size` member (now
  `get_image_size()` / `sbi->image_file_size`). Porting fsck is
  future work; it is excluded from the Arch package.
- **`info.vdfs` is not built.** There are no `info/` sources in the
  pinned upstream tree at all (the Makefile target exists but the
  directory does not), so there is nothing to compile.
- **Dlink records unsupported.** Record type `0x04` was removed from
  the lib in tools 1.32; volumes containing dlink records need an
  older tools snapshot (the 0010 set in this repo's history, which in
  turn rejects layout-2007 volumes). No dlink records occur in
  layout-2007 images produced by current mkfs.
- **Unprivileged extraction caveats** (by design, see fixes above):
  - `security.SMACK64` xattrs are skipped with a warning on hosts
    without SMACK — extracted files carry no SMACK labels.
  - Device nodes (`/dev/null`, `/dev/zero`, …) are skipped when not
    root; run as root if you need them created.
  - Directory modes get owner `rwx` forced; file modes/ownership are
    only applied when running as root (upstream behaviour), so
    unprivileged extractions have default `0600` files. Timestamps
    may fail (`EPERM` on read-only-mode files) — logged, non-fatal.
  - Volume files with mode `0000` (e.g. `etc/shadow`) need a
    `chmod` before they can be copied/moved by unprivileged tools.
- **Signing:** creating *authenticated* volumes/images requires
  Samsung's RSA private key (or the debug key baked into `mkfs.vdfs`
  for `1024`/`2048`). This fork does not change the crypto trust
  model; it only makes the existing code build and run with
  OpenSSL 3.

## Repository layout

```
Makefile            top-level build (system libs; see above)
unpack/             unpack.vdfs sources
mkfs/               mkfs.vdfs sources
tune/               tune.vdfs sources
fsck/               fsck.vdfs sources (not currently built)
lib/, include/      shared VDFS4 library (btree/catalog/xattr/compress)
key/, vm/, zlib/, lzolib/, openssl/
                    historical bundled deps (openssl-1.0.1g.tar.gz etc.)
                    — retained for reference, unused by the build
packaging/arch/     Arch Linux PKGBUILD (local package)
```

## License

GPL-2.0-or-later, per the license headers in the sources
("either version 2 of the License, or (at your option) any later
version"). Copyrights remain with Samsung Electronics, Inc. (original
sources) and Hin-Tak Leung (restoration/packaging of the historical
releases). The bundled third-party tarballs in `openssl/`, `zlib/`
and `lzolib/` are retained from upstream for historical reference and
are not linked by the current build.
