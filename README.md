# Native CPDLC Bridge (Native Hoppie Bridge)

A native X-Plane 12 plugin for Windows x64 that connects your aircraft directly
to an online ACARS/CPDLC network. It supports two services:

- **Hoppie ACARS** (hoppie.nl)
- **SayIntentions.AI ACARS**

Aircraft and CDU clients talk to the bridge through the HoppieBridge DataRefs,
including UniversalCDU messaging clients. The bridge runs inside X-Plane: no
Python, helper process, ImGui DLL or separate VC++ runtime is needed.

> Status: pre-stable. The offline test suite passes for both services, and live
> Hoppie messages have been received in the sim. Live SayIntentions use is still
> being verified. See `Requirements/StableAcceptance.txt` for the stable-release
> checklist.

## Features

- Direct HTTPS client for Hoppie or SayIntentions, chosen in the bridge window
- Separate credentials and separate message stores per service
- Durable inbox and drafts that survive restarts, with safe recovery of uncertain sends
- Optional chime on new messages, plus the `aoxbridge/message_alert` DataRef
- Diagnostics export that never includes credentials

## Install

1. Close X-Plane. Back up your existing plugin folder and `BridgeData` if you have them.
2. Extract the release package into the X-Plane root folder, merging `Resources`.
   The plugin ends up at `Resources/plugins/NativeHoppieBridge/win_x64/NativeHoppieBridge.xpl`.
3. Start X-Plane, open **Plugins > Native Hoppie Bridge**, choose a service,
   enter that service's credential (Hoppie logon code, or SayIntentions ACARS key
   from its Pilot Portal), then turn the bridge **ON**.

Full notes on setup, storage, downgrade and aircraft compatibility are in
[README.txt](README.txt).

## Privacy

Credentials and message history are stored only on your PC, in the plugin's
`BridgeData` folder, as plain-text files. HTTPS protects them in transit. Release
packages never contain settings, credentials, histories or logs. Please don't
post your logon code, ACARS key or `BridgeData` files in issues.

## Building from source

Windows only. Requirements:

- Visual Studio 2026 (v18) with the C++ desktop workload
- X-Plane SDK 4.3, expected at `C:\XP12\XPSDK430\SDK` (edit the path in the `Build/*.cmd` scripts if yours differs)

Run `Build\RunAllTests.cmd` for the full offline suite (mock HTTP and SDK only;
it never launches X-Plane or sends live requests) and `Build\BuildGuiCandidate.cmd`
to build the plugin. Build notes for each version are in `BuildHistory/`.

## Third-party code

- [Dear ImGui](https://github.com/ocornut/imgui), MIT License, in `ThirdParty/imgui`
  (see its `LICENSE.txt` and `NATIVE_PATCH.txt`).

This project is not affiliated with Hoppie's ACARS, SayIntentions.AI or
Laminar Research.

## License

[MIT](LICENSE)
