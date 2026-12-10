# nano-drone

An ambient drone synth for the iPod nano 7th generation, built as a [NanoApps](https://github.com/nfzerox/NanoApps) homebrew app.

Pick a drone, shape it with touch and the hardware buttons, and let it play forever through the headphone jack. The sound is synthesized live on the iPod, streamed through NanoApps' audio backend.

Status: milestone 3 of 5. Four presets, a Tune page, and live changes that morph in over a second, running on the iPod. See [docs/SPEC.md](docs/SPEC.md).

## Build and install

```sh
git clone --recursive https://github.com/artlapinsch/nano-drone.git
cd nano-drone
scripts/dev package
```

Unzip `vendor/NanoApps/build/packages/drone.zip` and copy `Drone.nanoapp` into the `Apps` folder on the iPod (NanoApps firmware required), then eject.

Shared audio code lives in [nano-audio-lab](https://github.com/artlapinsch/nano-audio-lab).

## License

MIT. Derived in part from NanoApps' Entrain app (MIT, copyright nfzerox, Merquice, Raphmatt).
