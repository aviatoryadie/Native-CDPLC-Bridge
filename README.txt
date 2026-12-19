NATIVE HOPPIE BRIDGE 1.0.4 STABLE RELEASE - WINDOWS x64 / X-PLANE 12

Direct Hoppie / SayIntentions ACARS and CPDLC client with UniversalCDU messaging
client support, separate credentials and provider-isolated durable stores.

CHANGES IN 1.0.4
The bridge window always opens on a screen. If its saved position is off every
monitor X-Plane uses (settings copied from another PC, or a monitor unplugged),
it is moved onto the nearest screen, and shrunk if the screen is too small.
A window whose title bar is still visible stays where you left it.

CHANGES IN 1.0.3
The Service can follow AeroOpsX (AOX). With "Follow AOX network" ticked (the
default), the bridge switches between Hoppie and SayIntentions.AI to match the
ACARS network selected in AOX, and shows "Following AOX (network)" next to the
Service while it does. All AOX Hoppie networks (VATSIM, IVAO, Independent) use
the Hoppie service. Untick it to choose the service yourself. Without AOX, or
before an AOX network is selected, nothing changes.
Needs an AOX build that publishes the DataRef AeroOpsX/acars/network_profile
(int, read-only: 0 none, 1 Hoppie VATSIM, 2 Hoppie IVAO, 3 Hoppie Independent,
4 SayIntentions.AI). Older AOX builds are simply not detected.
Switching service drops an unsent outbound draft, as a manual switch does.
Settings: unticking writes follow_aox=0 to BridgeSettings.ini. Builds before
1.0.3 cannot read that line, so tick it again before going back to an older build.

CHANGES IN 1.0.2
Packaging and build portability. The download is now a single NativeHoppieBridge
folder that goes into Resources/plugins, instead of files for the X-Plane root.
README, licenses and checksums are inside that folder. The build scripts find
Visual Studio (2022 or later, any edition) automatically and honour XPLANE_SDK
everywhere. Plugin code is unchanged from 1.0.1.

CHANGES IN 1.0.1
Portability fixes. The bridge now works when X-Plane is installed in a deep
folder (paths longer than the old 260-character Windows limit), which
previously broke the UniversalCDU client with CLIENT_SCOPE_SAVE_FAILED.
The UniversalCDU client now also works when X-Plane sits in a linked folder
(junction or symbolic link); links inside BridgeData are still refused.
The plugin folder path reported by X-Plane is normalized before use.
No change to settings, stores or message handling.

CHANGES IN 1.0.0
First stable release. Same code as 0.2.15, which passed live use with Hoppie
and SayIntentions in X-Plane 12, including CPDLC logon, message chime and the
hidden key.

CHANGES IN 0.2.15
The key is now always hidden when the bridge window opens, even if "Show code"
was ticked before. Ticking "Show code" reveals it only until X-Plane restarts.
Diagnostics now show how many new message alerts fired this session and how
the code is displayed. Diagnostics never include the code itself.

CHANGES IN 0.2.14
Fixed: the chime Volume slider snapped back while dragging and could not be
changed.
The Hoppie code / SayIntentions key is hidden as soon as it has been typed or
pasted. Tick "Show code" to see it again.

CHANGES IN 0.2.13
"Chime options..." next to the chime checkbox chooses where it plays: Cockpit speaker (default),
Headset, or Speaker and headset. Headset uses X-Plane's radio audio output,
so set your headset as the radio output device in X-Plane's sound settings.
Volume (10-200%, default 100%) and a "Test chime" button are in the same popup.
Stored only when not the default, so older builds still read default settings.

CHANGES IN 0.2.12
Incoming-message chime: when a new ACARS/CPDLC message reaches the aircraft
interface, the bridge plays a short two-tone chime through X-Plane's cockpit
(interior) sound. Turn it off with "Chime on new message" in the bridge window
if the aircraft already has its own bell. Default ON. The DataRef
aoxbridge/message_alert counts new messages for aircraft or scripts.
The chime setting is stored only when OFF, so older builds still read
settings saved with the default.

CHANGES IN 0.2.11
Privacy: the binary no longer embeds the local build folder path, and packaging
refuses untracked files, runtime data (BridgeData, logs, reports) and personal
paths or e-mail addresses. Packages never contain settings, credentials,
histories or logs.

CHANGES IN 0.2.10
First optimized Release build (/O2, static runtime); earlier packages were Debug.
Retired the historical widget-based entrypoints and their test hosts. Added
Build/RunAllTests.cmd to run the full offline suite for both providers.
Bridge behavior is unchanged from 0.2.9.

STATUS
Offline validated using mocked HTTP/SDK and offscreen rendering only.
0.2.9 was installed and received a live Hoppie reply through UniversalCDU.
Live SayIntentions authentication, polling, CPDLC logon and cockpit receipt
remain UNVERIFIED until the stable-release simulator checklist is completed.

INSTALL WHEN AUTHORIZED
Close X-Plane. Back up the installed plugin and BridgeData locally first.
Extract into Resources/plugins inside the X-Plane folder. The package is one
self-contained NativeHoppieBridge folder; nothing goes into the X-Plane root.
Binary path: Resources/plugins/NativeHoppieBridge/win_x64/NativeHoppieBridge.xpl
Upgrading: let the new folder merge into the old one. BridgeData (settings,
credentials, history) lives inside the plugin folder and is kept. Do not delete
the old plugin folder first, or BridgeData is lost.
The package does not install itself. Never copy test SDK/HTTP DLLs from Build.
No Python, helper process, ImGui DLL or separate VC++ runtime is required.

SETUP
Open Plugins > Native Hoppie Bridge. Choose Service; enter the selected service's
credential, then select Bridge ON. Hoppie uses your Hoppie logon code;
SayIntentions.AI uses your SayIntentions ACARS key from its Pilot Portal.
Credentials are separate and never used as each other's fallback.
The last service and ON/OFF preference persist. Aircraft identity comes from
the HoppieBridge interface or the X-Plane flight-ID fallback.
Changing aircraft callsign preserves a draft bound to the new identity and sends it once after reconnection. Switching services stops the previous connection and clears transient drafts
and displayed inbox fields. Durable messages remain in their original store.
Finish or discard aircraft drafts before switching. Recovered sends are held;
uncertain delivery is not silently retried. Runtime directories are created
when needed: Hoppie uses BridgeData; SayIntentions uses BridgeData/SayIntentions.

STORAGE AND DOWNGRADE
Credentials and message state are plain-text/unencrypted portable files.
HTTPS protects requests in transit. No user settings, credentials, histories or
active sessions are included. Fresh installation defaults OFF.
Old NHB_SETTINGS_1 settings load as Hoppie and migrate to NHB_SETTINGS_2. Invalid, unsupported or unreadable settings enter a non-writing recovery state. Close X-Plane and restore a known-good backup or deliberately rename the failed settings file before restarting. Automatic identity, menu and geometry changes do not replace it.
0.2.2 cannot read migrated settings. For downgrade, close X-Plane and restore
your own pre-upgrade settings backup. Preserve original histories.

AIRCRAFT COMPATIBILITY
Aircraft/clients must use the HoppieBridge DataRefs. This plugin does not
intercept private aircraft HTTP connections or add CPDLC cockpit pages.
FlightFactor 777 v2 has its own Hoppie/SayIntentions transport; changing this
plugin's service does not redirect the 777's connection. Use one mailbox
consumer per identity/network. This is a direct client for the selected
service, not a Hoppie-to-SayIntentions cross-network relay.

DIAGNOSTICS
Export from the menu or Diagnostics panel to BridgeData/Reports.
Reports identify selected provider and actual session provider/endpoint, callsign, adapter state, draft
presence, ping/poll/message attempts and accepted-message counts. They omit
credentials. Ping success does not prove an aircraft message was transmitted;
server acceptance does not prove CDU receipt. Counters describe worker sessions;
previous results retain their explicit session-provider label after a switch.

ENDPOINTS
Hoppie: https://www.hoppie.nl/acars/system/connect.html
SayIntentions: https://acars.sayintentions.ai/acars/system/connect.html
HTTPS POST: logon, from, to, type, packet. No redirect following.
Uses the Hoppie-compatible ACARS route, not the distinct SayIntentions SAPI API.
Live service acceptance and polling compatibility require controlled validation.

VALIDATION
5276 checks: core 175; runtime 1900; settings/restart 118; HTTP 51; UI 29;
provider lifecycle/isolation 70; adapter 61; persistent 2494; portable state 26; audit regressions 9; settings recovery 60; packaging 8; failure recovery 25; scheduled recovery 27; actual-module Hoppie 111 and SayIntentions 112.
All passed with mocked HTTP/SDK. Actual-module checks use the packaged binary,
offscreen OpenGL, host selection, replies, editing, restart and redaction.
The unchanged parser previously passed 110000 stress cases under AddressSanitizer in the 0.2.5 recheck. No simulator launch, live requests or installation occurred.

VERIFY / BUILD
Run Verify-Package.ps1 after extraction. CHECKSUMS.csv covers delivered files.
BUILD_IDENTITY.json identifies the binary and source manifest. Matching source
snapshot ZIP is alongside the candidate; BUILD_IDENTITY.json records the verified source commit when backed up to GitHub.
Current entry: Source/PluginImGui.cpp. Build/BuildGuiCandidate.ps1 uses the central
version, Visual Studio C++ and X-Plane SDK. Historical entry files are not the
current build. Dear ImGui MIT license is included.

PACKAGING
Build/PackageCandidate.ps1 verifies both archives before finalization and refuses existing versioned outputs before writing. There is no unsafe resume mode. Keep completed candidates; use a new version for another build.
