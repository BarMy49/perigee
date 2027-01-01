# Perigee architecture

This guide describes the upstream Moonlight Qt baseline and the Perigee changes
to identity, Apollo integration, clipboard services, display launch and in-stream
controls. The [baseline manifest](REPOSITORY_ANALYSIS.md#inspected-revisions)
records the source revisions. See [the README](../README.md) for current features
and [decisions](DECISIONS.md) for design tradeoffs.

## Existing Moonlight Qt architecture

### Components and dependencies

| Component | Existing responsibility and entry points |
| --- | --- |
| Startup | `app/main.cpp`, `main()`: application identity, logs/paths, Qt/SDL setup, command-line handling, QML type/singleton registration, and `IdentityManager::get()` |
| QML shell | `app/gui/main.qml`, `PcView.qml`, `AppView.qml`, `SettingsView.qml`, `StreamSegue.qml`; Qt Quick Controls/Material, layouts, navigation, launch/error views |
| Models | `ComputerModel`, `AppModel` expose C++ state to QML; keep network/protocol details out of views |
| Host management | `ComputerManager`, `PcMonitorThread`, `ComputerSeeker`, `NvComputer`, `NvAddress`, `NvApp`; discovery, polling, state, addresses, applications, persistence |
| Pairing/identity | `NvPairingManager` implements pairing; `IdentityManager` loads/generates TLS credentials and unique client ID |
| Host HTTP | `NvHTTP`: server information, apps/assets, launch/resume, cancellation, client TLS configuration, paired-server certificate handling |
| Preferences | `StreamingPreferences` loads/saves `QSettings` and exposes QML properties; `CompatFetcher` and `MappingFetcher` maintain upstream data |
| Session | `Session`: configuration, decoder probing, launch, connection callbacks, SDL window/input event loop, and deferred cleanup |
| Input | `SdlInputHandler` plus keyboard/mouse/touch/gamepad implementations translate SDL events into Common C calls |
| Transport | Pinned Moonlight Common C: RTSP/SDP, control/input, network audio/video reception, depacketization and recovery |
| Video | `FFmpegVideoDecoder`, `IFFmpegRenderer` implementations, and `Pacer`: decoder/renderer negotiation, hardware interop, presentation and pacing |
| Audio | Opus callbacks and audio renderers, including `SdlAudioRenderer` |
| Overlays | `Overlay::OverlayManager` and renderer hooks provide debug/status text surfaces; no existing general interactive toolbar |
| Platform | `app/wm.cpp`, `app/path.cpp`, `SystemProperties`, SDL and platform renderers; desktop environment, standard paths, display/input behavior |

Build: `moonlight-qt.pro` orchestrates the application and dependency qmake projects;
`app/app.pro` selects C++17 and Qt core/quick/network/quickcontrols2/svg. Linux uses
pkg-config for SDL, OpenSSL, Expat, Opus, FFmpeg, and optional platform/rendering libraries.
`globaldefs.pri` provides shared build flags. Preserve this arrangement.

The four top-level submodules are Common C, qmdnsengine, mini-sps-patcher, and
SDL_GameControllerDB. Common C also pins ENet and nanors. mini-sps-patcher carries
a trimmed h264bitstream. Current pins are in
[upstream maintenance](UPSTREAM_MAINTENANCE.md); the original pins and a source catalog are in [repository analysis](REPOSITORY_ANALYSIS.md).

```mermaid
flowchart TD
    UI[Qt Quick/QML interface] --> Models[ComputerModel and AppModel]
    Models --> Hosts[ComputerManager and NvComputer]
    Hosts --> Discovery[qmdnsengine discovery]
    Hosts --> HTTP[NvHTTP and pairing]
    Identity[IdentityManager and QSettings] --> HTTP
    UI --> Session[Session]
    Preferences[StreamingPreferences] --> Session
    Session --> HTTP
    HTTP --> Host[Apollo / Sunshine]
    Session --> Core[Moonlight Common C]
    Input[SDL keyboard / mouse / controllers] --> Core
    Core <--> Host
    Core --> Decoder[FFmpeg video decoder]
    Decoder --> Presentation[Pacer and platform renderers]
    Core --> Audio[Opus and SDL audio]
```

### Discovery, pairing, and persistence

`ComputerManager::startPolling()` starts discovery for `_nvstream._tcp.local.` and
per-host polling. Manual host entry and `ComputerSeeker` resolve known or new hosts.
`NvComputer` stores addresses, identity, applications, a pinned server certificate,
and transient server/codec/display state. Its read/write lock protects shared state.

`NvPairingManager::pair()` exchanges GameStream pairing messages. `IdentityManager`
stores `certificate`, `key`, and `uniqueid`; `NvComputer` stores host `srvcert` and
UUID/address data. These must be considered together for pairing migration.
`ComputerManager` uses `hosts` and `hostsbackup` arrays when saving/recovering hosts.
The backup is part of the persistence behavior, not an independent host database.

Normal `NvHTTP` operations use the selected endpoint, true client UID for non-NVIDIA
hosts, and compatibility placeholder UID for NVIDIA hosts. Do not globally rewrite
UID construction or HTTP behavior to add Apollo features.

### Explicit import and profile ownership

Linux startup selects native/portable identity before opening settings consumers.
`import-moonlight` branches into a short-lived QCoreApplication before Qt GUI,
SDL subsystem setup, preferences, host discovery or identity initialization. It
uses `MoonlightImporter` to read an explicit bounded INI snapshot, validate an
allowlist/host set and optionally validate an existing RSA client tuple. It never
creates a normal identity as an import side effect or contacts a host.

`ProfileLock` lives on the normal startup stack until application teardown; the
importer holds the same settings-file sidecar lock throughout its transaction.
This prevents cooperating Perigee processes from racing first-run identity creation
with import, without introducing a worker or changing streaming synchronization.
`ProfilePublication` stages anonymous Linux files, validates serialized values,
and publishes by atomic no-overwrite hard link. No stream/decoder/input objects
are involved. Schema, filesystem requirements and interruption behavior are in
[the import contract](BRANDING.md#implemented-import-validation-and-storage).

### Session lifecycle and threading

1. The Qt UI selects a host/application and creates/configures `Session`.
2. Initialization and validation probe available formats/decoders and prepare input.
3. `Session::start()` acquires the active-session semaphore and runs connection
   establishment on `AsyncConnectionStartThread`.
4. `Session::startConnectionAsync()` performs host launch/resume and calls
   `LiStartConnection()` with video/audio/connection callbacks.
5. The worker's completion triggers `Session::exec()` on the GUI thread. Qt events
   are pumped once before the SDL window is created, then the SDL event loop runs.
6. Input, window events, and session commands are processed by SDL. Video decode,
   rendering/pacing, audio and transport have their existing callback/thread rules.
7. Teardown releases input/decoder/window resources and schedules
   `DeferredSessionCleanupTask`; it coordinates `LiStopConnection()` and allows the
   Qt shell to resume. The active-session semaphore prevents overlapping streams.

Crucial source: [Session startup and event loop](https://github.com/moonlight-stream/moonlight-qt/blob/ac296864ace96f51ad75f78b90644bdbca76c332/app/streaming/session.cpp#L1762).
The main Qt event loop is not normally serviced during the SDL loop. New timers,
queued GUI slots, or a QML clipboard singleton cannot be assumed to run in-stream.
Do not transplant Artemis's or Vibemis's different session threading architecture.

### Existing productivity and Linux behavior

- Input already supports absolute/direct desktop mouse behavior, relative capture,
  system-key capture modes, local escape/fullscreen/stats/mouse commands, and key
  release handling. Extend these mechanisms rather than duplicate them.
- `KeyComboPasteText` reads SDL clipboard text, normalizes CRLF for text injection,
  and calls `LiSendUtf8TextEvent()`. This types text; it does not synchronize the
  Windows clipboard. Physical key forwarding and IME/composed text are separate.
- Linux decoding/presentation paths include VA-API, VDPAU, EGL/DRM, and
  libplacebo/Vulkan. Vulkan presentation is distinct from Vulkan Video decoding.
  Selectable capabilities depend on build, driver, codec/profile, and GPU.
- Startup coordinates Qt and SDL Wayland/X11 backends. Mixed XWayland/native paths
  may alter hardware decoding. Keep upstream's basic Qt render-loop configuration.
- Qt's clipboard belongs to the Qt GUI connection. The SDL streaming window may
  own a different Wayland connection/focus; GUI-thread ownership alone does not
  make a hidden Qt window's clipboard access sufficient for streaming.
- PipeWire can underlie SDL audio or optional portals. GameStream reception does
  not require a Linux screen-capture pipeline.

## Approved Apollo integration design

### Boundary choice

Use small composed services and immutable capability/session values. Directly
adding all behavior to `NvHTTP`, `NvComputer`, and `Session` would concentrate
network policy, settings, and platform lifetime in upstream-heavy files. A generic
plugin/backend framework would add complexity without an established requirement.

The following names describe new planned types, not APIs already in the tree.

| Proposed component | Responsibility and ownership |
| --- | --- |
| `HostCapabilities` | Value snapshot of optional authenticated permissions, virtual-display state, application extensions, and ordered server commands |
| `ApolloCapabilitiesParser` | Pure parsing of known fields; preserves absent/invalid/denied distinctions; usable in fixture tests |
| `ApolloClient` | Asynchronous paired HTTPS client on one dedicated Qt worker thread; owns its QNetworkAccessManager and timers |
| `SessionServices` | Session-scoped integration owner, immutable startup data, cancellation, and optional-service state |
| `ClipboardSyncController` | Consent, direction/state, content revisions, bounded requests, echo suppression, failure policy |
| Platform clipboard adapter | Uses SDL clipboard APIs on the SDL/window owner thread while streaming; Qt clipboard APIs only during the normal Qt lifecycle |
| Session event bridge | Bounded message ownership and wakeup between SDL and the worker, with generation tags and deterministic cleanup |

```mermaid
flowchart TD
    QML[Existing Qt/QML interface] --> Capabilities[HostCapabilities]
    Metadata[Existing NvHTTP host polling] --> Parser[ApolloCapabilitiesParser]
    Parser --> Capabilities
    Capabilities --> Services[SessionServices]
    Services --> Clipboard[ClipboardSyncController]
    Clipboard --> Worker[ApolloClient on Qt worker thread]
    Worker <--> HTTPS[Apollo paired HTTPS API]
    Clipboard <--> Bridge[Bounded session event bridge]
    Bridge <--> SDL[SDL session loop and clipboard adapter]
    SDL --> Session[Existing Session]
    Session --> Pipeline[Existing Common C / decoder / renderer / audio]
    Settings[Perigee settings and profile snapshot] --> Services
```

### Data flow and contracts

- Parse capabilities during existing host metadata processing, under the existing
  synchronization discipline. Missing fields leave standard Sunshine unchanged.
- Only authenticated paired responses can establish permissions. Do not use the
  unauthenticated `Permission=0` response as an authorization result.
- Present Apollo-compatible capabilities rather than a guaranteed product/version
  claim. No verified `ApolloVersion` field exists in the inspected host.
- Configure a session from a value snapshot: host UUID, resolved endpoint/port,
  paired server certificate, client TLS configuration, consent, and capabilities.
  Workers must not dereference live mutable host/session objects.
- Create and use Qt network objects on their worker event-loop thread. Clipboard
  reads/writes and window actions execute on the SDL owner thread during streaming.
- Worker results enter a bounded session queue and wake SDL using a registered
  event type. Use owned messages, not unmanaged heap pointers in abandoned events.
  When SDL is no longer running, cancel/discard messages through normal teardown.
- Invalidate the session generation before cancellation/cleanup. Late replies from
  an old generation cannot write clipboard contents or invoke a replacement session.
- UI state reaches QML during its normal event processing. Active session actions
  cannot depend on queued GUI slots running while the SDL loop is in control.
- Preserve host certificate trust and client credentials; prohibit insecure
  fallback and redirects for sensitive traffic. Detailed policy is in
  [Apollo protocol](APOLLO_PROTOCOL.md#text-clipboard-contract).

SDL clipboard retrieval can block. Automatic clipboard reads require a measured
platform-adapter gate; use manual actions on a backend where focus restrictions or
stalls prevent safe automation. A worker does not remove compositor restrictions.

### UI, profiles, and controls

Keep the main Qt/QML shell and Qt Quick Controls. Incrementally add desktop
favorites, clear host/application navigation, light/dark themes, keyboard access,
responsive spacing, and settings organization. Keep native decorations. Do not add
Kirigami, libadwaita, or another large UI framework solely for visual refresh.

Milestone 5's first increment handles Home/End and viewport-sized Page Up/Page Down
in the shared `CenteredGridView`, keeping the selected tile visible without
activating it. `NavigableItemDelegate` emits a shared context-menu request for
Menu and Shift+F10; PC and app views open their existing menus through that signal.
Only unmodified grid movement and Shift+F10 are added. Existing arrow, toolbar,
menu/dialog focus and launch actions retain their owners. No network, persistent
state, SDL event-loop or overlay changes are involved. Synthetic Qt Quick checks
are documented in [grid navigation tests](../tests/grid-navigation/README.md).

App favorites add one default-false local field to `NvApp`, serialized within
the existing per-host app array and carried across host-list refresh by numeric
app ID, like hidden/direct-launch settings. Moonlight import excludes this new
Perigee field. The host record retains its alphabetical order; `AppModel` sorts
its visible snapshot into favorites first, then alphabetical order in each group.
It publishes row moves instead of model resets so selection follows the same app.
The setter takes an app ID within the model's host and uses the existing locked
update/save path. Pending box-art results also match by app ID, allowing an older
metadata snapshot to update the correct tile after a favorite change. No host
request or active-session action is added. Favorites are app-record metadata;
removing a host or an app record also removes its favorite state.

Settings keeps its existing controls and preference handlers while changing
between two columns and a stacked layout according to available width. A minimum
column width includes the resolution/FPS controls' measured text widths; narrower
windows scroll horizontally. The second column's vertical offset contributes to
the scroll extent. Existing focus scrolling also runs after resizing, retaining
the focused control and bringing it into view. Group headings use the control
style's colors. This page-only layout increment adds no session work or persisted
layout state.

The appearance preference is an independent `uitheme` value on the existing
preference singleton. Startup selects its Material mode and the QML window binds
to it for live updates; the UI action saves immediately. Dark is the legacy
default and invalid saved values fall back to dark. Light mode uses color-only
variants of existing monochrome SVGs through `ThemedImage`, preserving original
assets. Combo-box popup surfaces track the inherited theme and toolbar foreground
retains contrast against the primary color. This affects only the Qt shell;
automatic system-theme tracking and native-decoration policy remain separate.

Local shortcut matching retains the existing Ctrl+Alt+Shift chord and logical-key
then scancode lookup. The modifier predicate excludes SDL `KMOD_MODE`, allowing
AltGr-marked input to follow ordinary remote-key handling. It runs on the SDL
owner thread without allocation or lifetime changes. This does not detect AltGr
on a backend that omits that flag; real layout/input checks remain required.

Local shortcut overrides are loaded and validated with preferences, then copied
into the SDL command table before streaming. Optional actions accept a lowercase
letter or disabled state; Q/Z/E/O recovery/panel keys and the modifier chord are fixed.
Conflicting or invalid sets fall back as a unit. The original default K overlap
retains clipboard-receive priority; configuration can assign a distinct keyboard
grab key. No settings or allocation is added to per-event matching. The graphical
editor records one letter at a time, alone or with the chord, and saves each change
immediately through the same whole-set validation. A taken letter is offered as a
swap, or as a replacement that turns the other action off when a swap would leave
a duplicate. Non-Latin layouts use the physical letter position, matching the
session's scancode fallback on Linux and Windows. Changes and restored defaults
apply only to subsequent sessions; [the advanced interface](../tests/shortcut-modifiers/README.md)
documents settings and limits.

The implemented in-stream controls use a persistent keyboard-only panel in the
existing status overlay. Ctrl+Alt+Shift+O and Q/Z/E recovery bindings are reserved.
Numbered actions invoke the existing input command implementations and keep their
platform and clipboard-consent gates. Z always releases capture, including repeated activation. Opening raises remote keys; a bounded
scancode bitset consumes local action keys, repeats and releases. Missing releases
are cleared on a fresh press. Focus loss or primary status closes the panel;
primary warnings prevent opening it. Pointer/gamepad routing stays unchanged.

The complete localized panel is drawn by `commandpanel.cpp` into one CPU surface
before the SDL loop starts: a dark card with numbered keys, mirrored for
right-to-left languages, with transparent margins so renderers keep placing the
status slot in the bottom-left corner. Opening duplicates that cached surface.
The panel grows with the output height (up to three times) and shrinks to fit
small windows, so opening it after a size change redraws the cached surface once,
on the main thread and outside the overlay lock that decoder threads take. There
is no Qt event pump, worker/window crossover, per-frame text rendering or new
overlay/DRM plane.
Notifications retain their original deadlines beneath the panel and warnings.
A separate fill pass ensures light glyphs over the black text outline; pixel checks
cover Unicode surfaces. Renderer ownership and the media pipeline stay unchanged.
Disconnect and a later normal launch/resume follow the existing lifecycle. Re-render small overlay surfaces only
when state changes; do not read back video frames or introduce a continuously
rendered QML scene. Mouse interaction is a separate tested increment. Unsupported
live display changes stay unavailable rather than being simulated by an unsafe
disconnect/relaunch. Reconnect means a new controlled session lifecycle, not a
claim that the host display mode changed.

Profiles persist an ordered list of identifiers, a name and an editable twelve-field
map for each, and a selection. Without a stored list there are two profiles:
Programming starts with SDR/60 FPS/automatic codec and the upstream bitrate
calculation; Gaming starts from current preferences. Every profile can be renamed or
deleted. New profiles start from the settings in use, get a random identifier that is
never reused, and are selected when created. Names are at most 40 characters and
unique regardless of case. Creating and deleting change all related keys together and
restore them on failure. Deleting the selected profile keeps its values as Current
settings. Strict schema
validation rejects unknown fields and invalid types/ranges. Saves synchronize and
restore cached values on failure. Selecting a profile first saves pending changes
to the previous profile, then loads the selected profile's fields into the current
settings. While a profile is selected, every preferences save also stores those
fields in it, and editing the selected profile updates the current settings.
Current settings is the state without a profile: selecting it keeps the values in
use and stops saving them to a profile. On load, a valid stored profile wins over
older global values. Session owns a detached StreamingPreferences object: all
writable properties, shortcut bindings and packet size are copied when it starts.
CLI options apply on top of the current settings. Its lifetime follows Session,
including deferred cleanup; no new per-frame settings reads are introduced.

SFTP is an explicit QDesktopServices dispatch of a locally configured, validated
`sftp://` destination. No credentials, provisioning or transfer implementation are
added. Per-host UUID launch is default-off and uses fresh authenticated capabilities,
a pinned HTTPS app list and a unique current numeric/UUID pair on the existing
startup worker path. The launch uses `appid=0&appuuid=...`; numeric launch and resume
keep their existing behavior. No streaming media algorithms are changed.

## Streaming preservation and deferred interfaces

- No changes to packet recovery/jitter handling, decoder probing, hardware interop,
  audio buffering, input ordering, or pacing for initial Apollo services.
- H.264/HEVC/AV1, HDR and 4:4:4 already exist upstream; preserve them. Colored text
  may benefit from full chroma detail, but quantify it on real hardware. Codec-name
  support does not imply all chroma/depth profiles are hardware accelerated.
- Keep one active streaming session per process. Multiple host monitors, simultaneous
  displays, and live topology changes need host evidence beyond stream dimensions.
- Keep fractional host refresh experimental until nominal client FPS, decoder,
  pacing, and actual host mode agree in measurements.
- Native image clipboard/file transfer are not implemented host capabilities in
  this snapshot. Optional SFTP opens a user-managed destination through desktop
  integration; it must not provision a host service.
- Apollo commands are the documented exception: a separately reviewed additive
  Common C control function is required. Keep them disabled until that patch and
  a reproducible distributable dependency revision exist; do not replace the core
  wholesale or invent an HTTP command endpoint.

## Implemented capability foundation

Milestone 2 composes `ApolloCapabilities` with the existing `NvHTTP` serverinfo
and `NvComputer` polling/update path. Reply provenance is captured from the
successful same-origin pinned HTTPS response; the pure parser adds paired-status
and field validation. No extension probe, worker, timer or nested event loop was
added. Each update replaces the ephemeral value; offline transition invalidates
authentication. Persisted state gains only the explicit validated administration
URL, which is not overwritten by network updates or copied by the import allowlist.

`ComputerModel` provides read-only value/detail roles to `PcView.qml` and a UUID
addressed setter for the separate admin link. The capabilities panel displays a
plain-text snapshot; browser launch is explicit. No stream/session behavior or
permission mutation is introduced. This is the metadata part of ADR-002, not an
implementation of the planned asynchronous session services. Test and acceptance
limits are recorded in [Milestone 2](https://github.com/BarMy49/perigee/blob/18c34bf1e44c5fd3c9fa1fe3f735fc96a8a2539b/docs/IMPLEMENTATION_PLAN.md#milestone-2-apollo-foundation).

## Implemented Task 3A bridge

`streaming/services/SessionServices` consumes a const `SessionServiceSnapshot`:
host UUID, resolved HTTPS endpoint, paired pin, client TLS configuration,
capabilities and an explicit enable flag. Owner methods run on the creating SDL/GUI
thread. `SessionServiceWorker` creates Qt networking/timers on its own QThread,
performs only explicitly submitted bounded GETs, and has no mutable host/session
or GUI pointers. One outstanding request also bounds queued worker invocations.
No worker completion depends on the suspended Qt GUI event loop.

`SessionEventBridge` owns payloads separately from SDL events. It bounds count,
individual and total bytes, tags messages with a process-unique session generation,
and coalesces pointer-free wakeups. Registered events avoid upstream's fixed
`SDL_USEREVENT`. The application supports one active session; stop invalidates and
clears the queue/wakeup before worker cancellation/join, so late results cannot
act on a replacement session. Reply abort/deletion, timers and manager destruction
stay on the worker. Stop does not invoke or wait for GUI slots.

`Session::start()` captures immutable values under the host read lock before
connection work. `exec()` starts services only after window setup and provides a
small SDL dispatch hook; failure/exit paths release services before SDL video or
Common C cleanup. At Task 3A delivery services remained disabled, with no worker or wakeup
allocation and no service traffic. Task 3B now conditionally enables the manual
clipboard path described below. No clipboard/window action is attached to the dispatcher yet.
Transport operation policy and owner-thread clipboard adapters remain Task 3B;
there is no change to the approved media loop or renderer ownership.

See [Task 3A evidence](https://github.com/BarMy49/perigee/blob/18c34bf1e44c5fd3c9fa1fe3f735fc96a8a2539b/docs/IMPLEMENTATION_PLAN.md#task-3a-implementation-and-local-evidence-2026-10-25)
for fixture coverage and pending real-stream/performance checks. This implements
the bridge part of ADR-003, not compositor clipboard acceptance.

## Implemented session text clipboard

Task 3B composes `ClipboardSync` and `SdlClipboard` with the existing service
owner. Host consent and authenticated direction/view permissions are snapshotted
before connection work. A worker is started only after successful stream/window
setup, and only for eligible opted-in hosts. SDL shortcuts initiate manual send or
receive; owner-thread validation/revision checks precede local application. No
clipboard work occurs in the Qt GUI event loop or on a worker/window cross-thread
call. Controller ownership is released before service cancellation and video
teardown. Input changes add only consent-gated local shortcuts; the existing
text-injection paste and media algorithms are preserved.

Each operation has one request ID/generation. HTTP status and payload are distinct;
bounded raw UTF-8 reaches the owner through the bridge. Queue bounds are now
1 MiB per payload and 4 MiB aggregate. Pending writes coalesce; stale/focus-lost
reads cannot replace newer local text. No content/hash is persisted or logged.

After user-verified GNOME manual acceptance, automatic synchronization is wired
for native Wayland with an exact GNOME desktop token. Other platforms retain
manual actions. A worker-owned one-second timer publishes coalesced, generation-
tagged ticks through the existing bounded bridge; it never calls a clipboard API.
The SDL owner reads focused local text, establishes baselines, dispatches bounded
requests and applies eligible remote changes. No GUI Qt timer or nested event
loop is introduced. Focus loss invalidates reads, drops queued writes and pauses
dispatch; focus regain resumes observation. Direction grants are checked before
queueing writes, so a receive-only host cannot starve polling behind a forbidden
upload. Denial stops automatic ticks until a new session.

All SDL reads in automatic mode, including reply-time revision checks, use a
4 ms API-read budget. This is a conservative engineering cutoff for fallback,
not a measured worst-case guarantee. A slow call has already blocked once; it
cannot be interrupted safely on another thread. Missing/invalid text or a read
over budget disables automatic mode for this session, clears queued writes and
shows a manual-fallback notice. Manual J/K remains available. Only the first
automatic read duration and fallback diagnostics are logged, without content.
The controller's clock enforces poll/backoff deadlines; worker ticks supply the
previously missing owner wakeup. The integrated GNOME automatic path is accepted
by the user; secondary-platform and controlled latency coverage remain follow-ups.
See [Task 3B](https://github.com/BarMy49/perigee/blob/18c34bf1e44c5fd3c9fa1fe3f735fc96a8a2539b/docs/IMPLEMENTATION_PLAN.md#milestone-0-and-task-3b-closure-2026-10-25).

## Clipboard result notifications

The 3B feedback follow-up layers a timed notice onto the existing status slot.
Primary connection/gamepad status remains authoritative; a notice cannot clear it.
The notice uses a separate cached small font and fixed text storage, with updates
only when rendered content changes. Expiry is checked in the SDL owner loop and
bounds its idle wait. No new overlay type or DRM plane is required, and no renderer
or media-loop architecture is replaced. Controller outcomes reach the display only
on the owner thread, after host acknowledgement/local application respectively.
See [verification](https://github.com/BarMy49/perigee/blob/18c34bf1e44c5fd3c9fa1fe3f735fc96a8a2539b/docs/IMPLEMENTATION_PLAN.md#clipboard-confirmation-follow-up-2026-10-25).

## Virtual-display launch intent

Milestone 4 begins with a per-host default-off request, stored independently from
ordinary stream dimensions/FPS and excluded from Moonlight import. The model
offers host-reported readiness and permission details; changing intent uses the
existing UUID-addressed, locked host update/save path. Only an online, eligible
host can enable it; disabling remains possible after capability loss or offline.
No polling/networking is added to QML.

Session startup snapshots the bool under the host lock before starting the
existing connection worker. An opted-in `NvHTTP::startApp()` refreshes serverinfo
there, validates paired HTTPS provenance and display/launch readiness, and rejects
resume or an already-running application before sending a display request. A
typed local policy error reaches the existing launch-error signal without posing
as a host HTTP error. Default-off startup performs no additional request and
keeps the upstream launch query unchanged. A host race can still produce a normal
launch failure; no client cancel or disruptive recovery is attempted.

The only new wire value is `virtualDisplay=1` for an eligible new launch. Integer
mode/FPS, GFE's existing high-FPS workaround and stream/video/audio/input/pacing
algorithms are preserved. Requested stream dimensions are not confirmation of a
host display mode. Scaling, fractional refresh, monitor selection and live changes
remain deferred. The [historical display launch record](https://github.com/BarMy49/perigee/blob/18c34bf1e44c5fd3c9fa1fe3f735fc96a8a2539b/docs/IMPLEMENTATION_PLAN.md#milestone-4-display-launch-management)
contains the policy and acceptance evidence.

## Validation and navigation

Use [development rules](DEVELOPMENT_RULES.md) for changes and review,
[Fedora build](FEDORA_BUILD.md) for actual test commands and platform caveats,
[branding](BRANDING.md) for identity/authentication separation, and
[upstream maintenance](UPSTREAM_MAINTENANCE.md#verification-and-release-gate) for release checks.
No compile, runtime, or performance result is implied by these diagrams.
