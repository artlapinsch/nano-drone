# nano-drone

An ambient drone synth app for the iPod nano 7th generation, running as a NanoApps homebrew app. Forked from NanoApps' `apps/entrain`, reshaped into a drone instrument.

## Context

- Owner: Art (GitHub: artlapinsch). Public, MIT licensed. Keep NanoApps' copyright notice on any code derived from Entrain.
- Device: iPod nano 7G, **2012 model, firmware 1.0.4**. NanoApps firmware: `NanoApps-2012-Model.ipsw`.
- Host: Art's Mac mini, iPod on Lightning USB.
- Sister repo: `nano-audio-lab` (shared audio core, preview tool, device audio docs). Read its `docs/AUDIO.md` before touching audio code.
- Product spec: `docs/SPEC.md`.

## Repo layout (target)

- `app/` the NanoApps app folder (C source, Info.plist, Makefile, icon).
- `vendor/NanoApps` git submodule, pinned. Build system and SDK.
- `vendor/nano-audio-lab` git submodule, pinned. Shared core.
- `scripts/dev` links `app/` into `vendor/NanoApps/apps/drone` and forwards to `./start` (build, install, package).
- `presets/` preset definitions.

## Commands (once scaffolded)

- `scripts/dev build` build without touching the device
- `scripts/dev install` build and install on the iPod. Avoid for now: NanoApps' installer also creates `/iOS/README.txt` on the iPod, outside the allowed folders. Instead: `scripts/dev package`, unzip, copy `Drone.nanoapp` into `/Volumes/iPod/Apps/`, eject.
- `scripts/dev package` installable zip in `vendor/NanoApps/build/packages/`
- Host build and tests: follow `vendor/NanoApps/apps/entrain/host/` patterns.

## Rules

- No em dashes in docs, UI text or commits.
- Desktop first: every sound change gets rendered and checked on the host before it goes on the device.
- Installing the app on the iPod is fine without asking.
- Ask Art before flashing firmware, running disk repair, restoring the iPod, or writing outside `Apps`, `Data`, `Library` on the iPod disk.
- Never install the iOS port.
- Keep buffers within 768 KiB (see AUDIO.md).
