# Upstream update procedure

This is the Milestone 7 maintenance workflow. The first upstream merge (PR #11,
released in 7.0.2) brought in Moonlight Qt `master` up to
`a85f933ed0bcdefd47e70719a3b8d2f98b840897`, and the second one (PR #16,
released in 7.1.0) up to `f84445e54f40c090cd431bed7506d64ad581fadd`; start the
next update from there.
Choose a specific reviewed upstream revision before an update; do not silently track a moving branch or replace Common C with a fork.

## Baseline and isolation

Perigee forked Moonlight Qt at `ac296864ace96f51ad75f78b90644bdbca76c332`, and
the current upstream baseline is `f84445e54f40c090cd431bed7506d64ad581fadd`.
Preserve the recorded dependency pins:

| Component | Revision |
| --- | --- |
| Moonlight Common C | `b9260364ceec3cdf41cd617aab11a7a0bdbdbc6c` |
| qmdnsengine | `920c097ffa742e2968290f15d4dde6693aec02e5` |
| SDL_GameControllerDB | `3fcd764d7663159540146fc2840e044938581c1e` |
| mini-sps-patcher | `722bb7527fa4a6307c664f34af8befb804851e6e` |

Start by recording git status, the actual Perigee HEAD and recursive submodule
status. Preserve unrelated changes and untracked implementation files; a bare HEAD
archive may omit required sources in a development worktree. Use the explicit
[source snapshot workflow](../packaging/rpm/README.md) when validating that tree.
Reference repositories, SDKs and compilation caches belong outside the IDE project.

Branch creation, commits, pushes, publication and installing services need the
user's authorization. Once an update target and working-copy arrangement are
authorized, use an isolated checkout for integration. Never merge into or clean
the user's dirty working tree merely to make an update easier. Keep dependency
updates and Perigee features separately reviewable. Commands remain deferred under
[ADR-005](DECISIONS.md#adr-005-preserve-common-c-initially-narrow-exception-for-commands).
The [Common C proposal](../patches/common-c/README.md) is not an applied dependency.

## Conflict review

| Source boundary | Perigee behavior that must survive |
| --- | --- |
| app/main.cpp, app/path.cpp, deployment metadata | Identity before settings/credentials, native/portable isolation, independent launchers, no upstream release feed |
| app/settings and importer/profile store | Allowlisted explicit import, anonymous no-overwrite credential publication, theme/shortcuts/profiles, detached session values |
| app/backend/nvhttp, nvcomputer and capability parsing | Paired certificate trust, authenticated optional permissions, numeric Sunshine path, fresh launch gates and stable local host fields |
| app/streaming/session and services | SDL/Qt thread ownership, cancellation/generations, consent/focus rules and cleanup order |
| app/streaming/video/overlaymanager | One non-recursive lock for upstream overlays, notifications and the command panel; never call a locking getter while it is held |
| Upstream build workflows, AppImage script, README | Keep Perigee's own; port useful fixes by hand |
| app/streaming/input and overlay | AltGr handling, reserved recovery keys, remote release ordering, clipboard/panel dispatch |
| app/gui and translation resources | Grid selection/favorites, responsive settings, opaque theme dialogs, localized errors and exact placeholders |
| qmake and packaging/CI scripts | Existing probes and compiler flags, feature availability, Perigee-only manifests, all notices and corresponding source |

Resolve conflicts against the intended behavior, not by selecting a whole upstream
or downstream file. Separately analyze any change affecting decoder selection,
hardware interop/zero-copy, audio, recovery, input ordering or pacing. Document an
unexpected architecture problem and proposed decision before substituting a new
architecture. Preserve protocol strings, certificate algorithms, imported bytes,
server pins and GFE unique-ID behavior.

## Verification and release gate

1. Build native debug/release in separate directories. Run the
   [focused Linux checks](../tests/README.md), translations, stage/metadata checks
   and relevant packaging checks. Record actual commands and results.
2. Compare enabled and disabled optional features on the same workload/settings.
   Real acceptance includes identity/restart, Apollo and ordinary Sunshine launch/
   resume, clipboard/input recovery, actual GPU decoder/render path, audible audio,
   reconnect/resource use and controlled performance. Preserve the user's pairing
   skip and other permission limits; arrange separately authorized live checks.
3. Test RPM install/upgrade/remove and coexistence, AppImage relocation/backends,
   and Flatpak sandbox/portals/permissions. A previous package's acceptance does
   not automatically cover an updated binary or dependency set.
4. Review changed dependency/source/asset licenses, notices, build flags, full
   corresponding-source availability and update metadata before release. Do not
   publish an unsigned development artifact as an accepted release.
5. Update the relevant documentation and release notes with the upstream
   revision, conflict decisions, dependency pins, verification and unavailable
   checks. Record executed checks and explicit user acceptance.

A clean compile, container check or manifest review does not establish compositor,
GPU, host authentication or streaming success. Retain pending secondary-platform,
host and performance coverage explicitly.


For performance comparisons, use the same release build, host workload, codec,
resolution, FPS, bitrate and network. Alternate repeated runs with the feature
enabled and disabled. Record received FPS, drops, decode/render timing and
CPU/GPU/RAM when available. Check video, audible audio, input and capture after
repeated disconnect/reconnect cycles. Compare resource use across cycles.
Use synthetic text for clipboard workloads.
