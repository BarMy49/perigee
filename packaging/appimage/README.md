# Perigee development AppImage

`scripts/build-appimage.sh` adapts the inherited qmake/linuxdeploy flow. It uses
`perigee`, the independent Linux desktop/icon/AppStream identity and explicit
`Perigee-<version>-<arch>.AppImage` artifact names. The upstream artifact update
feed remains disabled; no Perigee update service or public release is configured.

The first increment deliberately retains upstream's disabled native Wayland/DRM
build flags and libva probe/fallback strategy. This is an X11/XWayland artifact,
not primary-target native Wayland acceptance. The fallback wrapper delegates to
linuxdeploy's generated AppRun so Qt plugin hooks and library setup are preserved.
A supported host libva is preferred; fallback libraries are isolated under opt/
and enter the loader path only when the probe fails. No streaming source or core
pin is changed. The explicit SDL3 dependency is located using the loader cache
instead of assuming /usr/local/lib.

## Local build

Build dependencies remain those of the inherited AppImage workflow, plus ImageMagick
for PNG rendering of the approved SVG, excluding volatile date/time chunks. The qmake
Linux stage is validated before bundling. Source/static dependency/font notices
are copied into the AppDir. A complete inventory and corresponding source for
bundled dynamic libraries/runtime are still required before distribution.

```bash
python3 scripts/fetch-appimage-tools.py /tmp/perigee-appimage-tools
PATH=/tmp/perigee-appimage-tools:$PATH \
  APPIMAGE_EXTRACT_AND_RUN=1 CCACHE_DISABLE=1 \
  PERIGEE_APPIMAGE_BUILD_ROOT=/tmp/perigee-appimage-build \
PERIGEE_BUILD_JOBS=1 scripts/build-appimage.sh
```

The build root must be absolute. The script refuses existing build-release,
deploy-release, installer-release or packaging-tools outputs and never deletes prior build trees.
Choose a fresh root for each attempt. `CI_VERSION` may override the inherited
version with a filename-safe label. Arguments and paths with spaces are preserved.
`INSTALL_ROOT` stages /usr payloads without system installation.
The default compiler/LTO job count is now one. PERIGEE_BUILD_JOBS controls both;
invalid values fail before build outputs are created. This job-control adjustment
does not change optimization or rebuild the already accepted development image.

`tools.json` records official linuxdeploy/plugin/runtime release revisions and SHA256
digests. linuxdeploy uses a fixed release (checked on 2027-01-01), because its
continuous release is rebuilt often, even without source changes. The Qt plugin and
runtime use their upstream continuous releases, with asset IDs checked on 2026-11-10;
if upstream replaces an asset, download verification fails closed. Cache the
reviewed tools for reproducible use, or explicitly review new tools and update
this manifest. Digest pinning does not guarantee future asset availability.
The downloader requires curl, reuses only matching tools and refuses overwrites.
No credentials are needed. CI now uses this same downloader and Perigee artifact
names; its existing dependency revisions have not been changed. No workflow was
run remotely, committed or published.

## Acceptance limits

Shell syntax and launcher fixtures verify argument preservation, host-libva choice
and fallback behavior. Downloader checks cover matching files, digest mismatches
and symlink refusal. These fixtures do not prove GPU decoding, artifact startup,
portable relocation, Qt plugin availability or compatibility with older Fedora.
Record build and runtime outcomes in the package documentation and release notes.


## Executed local checks, 2026-11-10

Fresh release compilation and native staging pass. Bundling on Fedora 45 initially
failed because the tools' bundled strip cannot parse newer RELR sections. Retrying
only bundling/output with `NO_STRIP=1` passes; use that supported environment override
on this machine. The reviewed runtime is passed with `LDAI_RUNTIME_FILE`, avoiding
an implicit unrecorded network download. A PNG rendering and .DirIcon are generated
from the attributed SVG; no artwork was redesigned. Appimagetool still emits an
older .appdata.xml naming hint even though the installed .metainfo.xml passes
AppStream validation. No fake release entry or duplicate component is added.

Artifact: `/tmp/perigee-m7-appimage1/installer-release/Perigee-6.2.0-x86_64.AppImage`.
SHA256: `dc84dd8ce9767e958eaa428f19c739fe7f97448877a1bf969820dc1baa8e1dd6`.
Its extracted runtime `--help` passes with QT_QPA_PLATFORM=xcb; offscreen is not
bundled and an offscreen attempt fails as expected. Native Wayland is intentionally
not bundled. Actual GUI launch on XWayland maps the independent WM_CLASS, renders
the Computers view, and leaves both production profiles unchanged. Screenshot and
result JSON are in `/tmp/perigee-appimage-gui-78sleawp`; the check script is
`/tmp/perigee-m7-appimage-gui.py`. Initial capture was taken before painting; later
rendering inspection passes after a bounded settling wait. Failed retries during
temporary quota exhaustion are not passes. Completed extraction caches and the
intermediate object tree were removed to reclaim space; artifact/AppDir/logs remain.

These are development startup checks on Fedora 45, not codec/streaming, audible
audio, input, portable marker, relocation across distributions, or performance
acceptance. A live host test and Fedora 44 build/runtime matrix still need evidence.
No install, update-channel publication or AppImage release was performed.


The user subsequently confirms video, audible audio and keyboard/mouse input work
against Apollo with this development image. This closes that primary-host live
check for XWayland. Native Wayland, Fedora 44/older systems, Sunshine, portable and
controlled performance acceptance remain separate pending coverage.

Portable-mode acceptance now passes on this exact development artifact: explicit
preferences import, startup/restart, relocation through paths with spaces, identity
persistence, and ignoring Moonlight's portable.dat. Moonlight sentinel fixtures
and all three production profiles remain unchanged. Only marked test processes
are closed. The one-job resource guard records a 683802624-byte combined sample
peak (about 652 MiB), with about 8 MiB maximum sampled swap. Results/logs are in
/home/barmy/.cache/perigee-build/appimage-portable-20261110; the check is
/tmp/perigee-appimage-portable-check.py. This uses a selected working directory
containing perigee-portable.dat; merely placing a marker beside a binary does not
select portable mode from another working directory. It does not establish older
distribution or portable streaming compatibility.

The installed-tree inventory in /tmp/perigee-appimage-inventory-20261110.json
records 1873 files/symlinks and 10 notice/source records, plus the application's
direct ELF requirements. It confirms the existing app/static/font notices;
complete bundled dynamic-library/runtime notices and corresponding source remain
a release gate. Generate comparable reports with scripts/package-inventory.py;
the tool reads ELF metadata without running packaged binaries and does not certify
license clearance or discover every dynamically loaded dependency.


## Approved orbit refresh, 2026-11-11

The user approved the original orbit SVG; ASSET_NOTICES.md records its provenance.
A fresh build of review commit dfbf6689 uses the same pinned tools/dependencies,
one compiler/LTO job, CPU 0, NO_STRIP=1 and the existing 1 GiB guard. Output root:
/home/barmy/.cache/perigee-build/appimage-branding-20261111. Highest sampled
RAM-plus-swap is 725852160 bytes (about 692 MiB), with no guard interruption.
Artifact: build/installer-release/Perigee-6.2.0-x86_64.AppImage beneath that root.
SHA256: 593d0ec74fe7d3919108af066b8f6795864cd215de7e8c750a139b1fe3d23539.

Approved SVG/notices, compiled window-icon colors, help/QML/XWayland startup,
portable import/restart/relocation through spaces, identity persistence and
legacy-marker isolation pass. Three production profiles stay unchanged; marked
test processes close. Results are smoke-gflc9y0g/result.json; the retained harness
is smoke-check.py. A first harness attempt used the wrong notice path and failed
before launch; its corrected retry passes. Inventory records 1848 entries/294 ELFs;
the older AppDir contained 23 additional SQL/print/folder-model plugin/library
ELFs. This new artifact needs its own live acceptance; the earlier Apollo report
is not transferred. Native Wayland/older-distribution coverage and full bundled
notice/corresponding-source clearance remain open. No release is published.

The user now explicitly accepts Apollo video, audible audio and keyboard/mouse
input in this refreshed image. Its capped launcher exits zero with a 604344320-byte
combined sample peak (about 576 MiB). This closes primary-host live acceptance for
this exact hash; it does not establish codec/GPU paths or controlled performance.


## Embedded runtime source and notices

The pinned AppImage runtime is independently mapped to its upstream build log,
exact source revision and six static libraries. The default recipe now installs
12 original notice/provenance files; see [runtime provenance](RUNTIME_NOTICES.md).
A separate repack adds only those files, preserving all 1848 existing payload
entries and all 294 ELFs byte for byte. Its runtime differs only in the standard
16-byte .digest_md5 packaging field. New artifact SHA256:
d7e403523d6d841fe2ecb9dfa971037c5741b7d07df88318940cb50978a0c264.
Output: /home/barmy/.cache/perigee-build/appimage-notice-refresh-20261111/Perigee-6.2.0-notices-x86_64.AppImage.

The repack passes fresh XWayland/icon/portable import/restart/relocation/identity/
legacy-marker checks, with unchanged production profiles and closed test processes.
No new live streaming run is claimed. The unchanged executable/resource payload is
explicitly compared with the user-accepted image. Source RPM/library notices are
still separately retained review material; complete release/source hosting and
notice clearance remain open. No media code, runtime pin or protocol pin changes.

The finalized notice image uses the exact complete source copyright comment
without its following separator blank line. Final SHA256:
a98823a05e0bab56ae127b022880c193e3304bd60dc4ba503c378c2998d69bb1.
Filename: Perigee-6.2.0-notices-final-x86_64.AppImage in the same output root.
All original entries/ELFs and runtime code are again verified unchanged; packaged
help passes. final-payload-comparison.json binds that comparison to this hash.
The earlier full GUI/portable result remains separately recorded.


## Controlled Ubuntu 22.04 build, 2026-11-11

The manual workflow now runs in a digest-pinned Ubuntu 22.04 container with
1792 MiB RAM/256 MiB swap/one CPU and a kernel preflight. All dependency and
application compiler/LTO jobs are one; existing version refs are unchanged and
checked against exact commits. Required bootstrap tools are explicit. The LunarG
repository key is scoped to that repository. SDK-local sdl2.pc compatibility
aliasing supports Ubuntu pkg-config 0.29.2 without replacing SDL. The CMake
[IPO hook](serial-lto.cmake) retains optimization while limiting LTO workers.

The [notice collector](../../scripts/collect-appimage-notices.py) records exact
Git source bytes, origins, revisions and SHA256 digests for all 16 custom
repositories, including nested sources and full LICENSES directory texts. It
refuses modified notices, symlinks, unrecorded files, digest mismatches, oversize
input and output replacement. PERIGEE_APPIMAGE_NOTICE_BUNDLE enables verified
installation into the AppDir; the workflow supplies it explicitly. The retained
29 files are source notice candidates and attribution, not complete legal or
binary ownership classification. Corresponding custom sources/build patches and
the SDK package list are retained separately; Ubuntu system-library source/notice
review and release/source hosting remain required.

Local execution completes the dependency builds, followed by verified application
and packaging retries with that installed SDK. It is not a single clean run of
the final manual GitHub workflow. Qt 6.2.4 application-linked checks pass 47/0/0,
including malformed XML and all 30 locales. A valid UUID parser regression on old
Qt was corrected using normal bounded token iteration. Staging now validates
with AppStream 0.15.2 and current 1.1: an unsupported duplicate repository URL
and an obsolete temporary-icon claim were removed. No new visible wording or
translation changes, streaming changes or dependency pin changes are introduced.

Final image: appimage-controlled-20261111/release-candidate-final/
Perigee-6.2.0-ubuntu22-x86_64.AppImage under the private build cache. SHA256:
02e6b1c82758751f1a37844feb469a81cdd28c05aca53b1ca171b606791f1c77.
The GUI-tested corrected image passes XWayland/compiled icon/portable import/
restart/relocation/identity/legacy marker checks with three production profiles
unchanged. The final notice-only repack preserves all 112 ELF files and original
payload bytes except the notice manifest, and passes packaged help/runtime-byte
checks. Inventory: 693 entries/52 notice records. Highest observed ELF version
names: GLIBC_2.35, GLIBCXX_3.4.29, CXXABI_1.3.13; this does not certify a minimum
OS or real hardware streaming. Maximum build-phase RAM peak is about 1281 MiB,
zero swap/OOM kills under the verified 2 GiB ceiling. Native Wayland stays disabled.

The Fedora 44 GNOME Wayland AppImage hardware check remains pending. Accepted
RPM/Flatpak runs and the older Fedora development AppImage are distinct artifacts.
See the [implementation history](https://github.com/BarMy49/perigee/blob/18c34bf1e44c5fd3c9fa1fe3f735fc96a8a2539b/docs/IMPLEMENTATION_PLAN.md#milestone-7-distribution-and-maintenance) for the retained build reports.


## System notices and serialized final packaging

PERIGEE_APPIMAGE_SYSTEM_NOTICES=deb enables the controlled Ubuntu SDK's
[system collector](../../scripts/collect-appimage-system-notices.py). It requires
the verified custom-source bundle, matches the actual staged ELF build IDs to
dpkg ownership (including merged-/usr aliases), and includes original copyright
files/common licenses with source-package/version/hash metadata. Unattributed
ELFs, missing notices, unsafe symlinks and replacement outputs fail closed.
Default development builds on other SDKs retain their existing behavior; this
mode requires dpkg and does not certify complete license classification.

linuxdeploy still performs library/Qt staging and creates AppRun hooks. The final
image is built by its same embedded appimagetool with --mksquashfs-opt -processors
and the selected job count, using the pinned runtime. The old plugin wrapper did
not expose this option and used four compression workers under the one-CPU quota.
No tool update or media optimization change occurs. Its extracted packaging-tools
directory is protected by the same fresh-output rule as build/stage/installer.
Compiler, install and compression jobs default to one. PNG date/time metadata is
excluded; actual SDK renders are byte-stable and preserve all approved pixels.

The real SDK collector passes a full 73-package/43-source/112-ELF audit, exact
bundle round-trip and seven rejection cases. Actual packaging-tail execution
passes with one compression worker and a highest kernel RAM peak about 699 MiB,
zero swap/OOM kills. Final source/notice-refresh image SHA256:
c2402b88e0a3f596d199b5f8fbf3cde4ebebf089fee417a1fae6b667fcdece1e.
Output: appimage-controlled-20261111/finish/work/system-notice-package/final
under the private build cache. Its 784 entries include 143 notice records and
112 ELFs. All accepted ELF/runtime code is unchanged; only PNG timestamps change
among prior entries, with exact pixel/color data preserved. Fresh GUI/portable/
identity/profile checks pass. The user accepts the original 02e6b1c...1f1c77 kit
on Fedora 44 GNOME Wayland against Apollo. Standard Sunshine AppImage coverage
is now requested using that unchanged kit and existing native pairing.

All 16 custom Git sources and all 43 exact system source groups are retained
locally, including tracked build patches and verified source identities/digests.
Five repository release signatures verify against retained SDK public keyrings.
Full license/source distribution review and hosting remain required before a
release; individual source uploader signatures and binary reproducibility are
not inferred from these records.


## Test-host correction, 2026-11-11

The user clarifies Fedora 45 is installed. Previous Fedora 44-labelled hardware
reports are not verified Fedora 44 coverage; the original strict-44 kit would
refuse this host. Actual container/CI results remain separate and valid. A local
Fedora 45 launcher is appimage-controlled-20261111/run-fedora45-appimage-check.sh
under the build cache. It checks the exact c2402b88...dece1e artifact checksum and
uses the existing native Perigee profile under the original stricter memory cap.
The user confirms the Fedora 45 Sunshine launch/resume, video/audio/keyboard/mouse
and reconnect check passes for this exact final artifact. Target logs and memory
counters were not inspected. Actual Fedora 44 hardware coverage remains pending.


The local matching source review bundle is
appimage-controlled-20261111/Perigee-c2402b88-source-review.tar under the build cache.
Its README maps application, custom Git, system and runtime sources to the final
notice tree. All 376 entries pass hash verification; SHA256SUMS is included.
Bundle SHA256: 7d7527258ccd8ab167a9a1358e23c7ff2ca0c6591eb0cb5cf32a6acbcf258199.
This is local review material; source hosting and final distribution review remain
open. Fedora 44 GNOME and KDE hardware checks are unavailable per the user.


On 2026-11-11 the user authorizes skipping Fedora 44 hardware confirmation and
using the local Fedora 45 machine for this Milestone 7 continuation. Fedora 44
container results remain valid; no Fedora 44 hardware pass is claimed. KDE
coverage remains unavailable. Clean final AppImage reproduction and the
[source distribution review](SOURCE_DISTRIBUTION.md) are the current work.
