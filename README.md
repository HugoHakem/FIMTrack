# FIMTrack

[![build of 2.2.0](https://github.com/HugoHakem/FIMTrack/actions/workflows/build.yml/badge.svg?branch=v2.2.0)](https://github.com/HugoHakem/FIMTrack/actions/workflows/build.yml?query=branch%3Av2.2.0)
[![release](https://img.shields.io/github/v/release/HugoHakem/FIMTrack)](https://github.com/HugoHakem/FIMTrack/releases/latest)
[![platform](https://img.shields.io/badge/platform-macOS%20%7C%20Linux%20%7C%20Windows-lightgrey)](#installing-fimtrack)
[![conda](https://img.shields.io/badge/conda-prefix.dev%2Fhugohakem-orange)](https://prefix.dev/channels/@hugohakem/hugohakem)
[![license](https://img.shields.io/badge/license-GPL--3.0--or--later-blue)](LICENSE.txt)

## Why this fork?

The [original FIMTrack](https://github.com/i-git/FIMTrack) (version 2.1) was last updated in 2017 and has become hard to
install on current systems. This fork keeps it usable:

- **Easy to install:** apps for macOS, Linux and Windows, with nothing else to install.
- **Up to date:** works with current versions of Qt and OpenCV, and is tested automatically on all three systems.
- **Less manual work:** opens videos directly, and can track many recordings without a window.
- **Corrected errors**, some of which affected results: see the [changelog](CHANGELOG.md).

FIMTrack was created by Benjamin Risse, Dimitri Berh and [colleagues](CREDITS.txt) at the University of Münster. If you use
it, please cite their publications below. This fork is independent of them: please report problems with it here, not to the original authors.

## What is this repository for?

FIMTrack is a larval tracking program to acquire locomotion trajectories
and conformation information of Drosophila melanogaster larvae. It is
optimized for FIM images. FIM is an acronym for FTIR-based Imaging Method,
whereby FTIR is the short form for Frustrated Total Internal Reflection.
Details can be found in

- B. Risse, S. Thomas, N. Otto, T. Löpmeier, D. Valkov, X. Jiang, and
  C. Klämbt, "FIM, a Novel FTIR-Based Imaging Method for High
  Throughput Locomotion Analysis," PLoS ONE, vol. 8, no. 1, p. e53963,
  Jan. 2013.

- Risse, B., Jiang, X., & Klämbt, C. (2013). FIM: Frustrated Total
  Internal Reflection Based Imaging for Biomedical Applications.
  ERCIM News, 95(Image Understanding), 11-12.

- B. Risse, N. Otto, D. Berh, X. Jiang, and C. Klämbt, "FIM Imaging
  and FIMTrack: Two New Tools Allowing High-throughput and Cost
  Effective Locomotion Analysis," Journal of Visualized Experiments:
  JoVE, no. 94, p. e52207, 2014.

- B. Risse, D. Berh, N. Otto, X. Jiang, and C. Klämbt, "Quantifying subtle
  locomotion phenotypes of Drosophila larvae using internal structures
  based on FIM images," Computers in Biology and Medicine, vol. 63,
  pp. 269-276, 2015.

For more information contact fim[AT]uni-muenster[DOT]de

## Installing FIMTrack

### As an app

Download the file for your system from the *Releases* page of this repository. Nothing else needs to
be installed.

- **macOS** (`.dmg`): open it and drag FIMTrack to *Applications*. The app is not signed with an Apple
  developer certificate, so macOS blocks it the first time: open *System Settings > Privacy &
  Security* and click *Open Anyway*.
- **Linux** (`.tar.gz`): extract it and start `FIMTrack` in the extracted folder. Tested on
  Ubuntu 22.04. Needs the graphics libraries of a
  desktop installation. On a server, install them first: `sudo apt install libegl1 libgl1`.
- **Windows** (`.zip`): extract it and start `FIMTrack.exe`. Windows may warn
  that the publisher is unknown: click *More info > Run anyway*.

### With pixi or conda

FIMTrack is a conda package in the channel [hugohakem](https://prefix.dev/channels/@hugohakem/hugohakem) on prefix.dev,
for the same systems. With [pixi](https://pixi.sh), this installs the `FIMTrack` command for your user:

        pixi global install -c https://prefix.dev/hugohakem/hugohakem -c conda-forge fimtrack

Its dependencies, such as Qt and OpenCV, come from conda-forge. With conda, use the same two channels.

### From the source code

Install [pixi](https://pixi.sh), then:

        git clone https://github.com/HugoHakem/FIMTrack.git
        cd FIMTrack
        pixi run start

## Images and videos

*Load* opens image sequences (TIFF, PNG) and videos (AVI, MP4, MKV, MOV, ...). The frames of a video are
saved as PNG images in the folder `<video name>_frames` next to it, because tracking and the Results
Viewer work on images; this needs roughly 0.1 to 1 MB per megapixel and frame. You can delete the folder
when you are done: opening the video again recreates it.

## Tracking without the window

`FIMTrack --track <folder or video>` tracks a recording and writes the usual output folder next to
the images, for example to process many recordings with a script. `FIMTrack --help` lists the options.

        pixi run FIMTrack --track my_images --gray 40 --min-area 200 --max-area 500 --fps 10

**On Windows,** FIMTrack is a window program, so a terminal neither waits for it nor shows what it writes. Started by
another program, such as a Python script with `subprocess`, it works as on macOS and Linux: that is how it is tested.
Typed by hand in PowerShell, sending its output on, as in `FIMTrack.exe --track my_images | Out-Host`, should make
PowerShell wait and show it, but this has not been tried yet.

## Developing

        pixi run -e test test        # automated GUI test, does not open a window
        pixi run -e bundle bundle    # stand-alone app in dist/

To build without pixi you need CMake 3.20, Qt 6 (or 5.15) and OpenCV 4 or 5:

        cmake -S src -B build -DCMAKE_BUILD_TYPE=Release
        cmake --build build

## Other trackers

FIMTrack resolves simple collisions, but a larva often gets a new number after touching another one.
If you need to follow individuals through many collisions, these projects may suit you better. They are
not part of FIMTrack; a connection to one of them could be added if there is a need for it, so please
open an issue if you would use it.

- [IMBA](https://github.com/mthane/IMBA): made for groups of *Drosophila* larvae, keeps identities
  through collisions. Runs in Docker.
- [TRex](https://github.com/mooch443/trex): fast general tracker for many animals.
- [SLEAP](https://github.com/talmolab/sleap) and
  [DeepLabCut](https://github.com/DeepLabCut/DeepLabCut): track body parts with a neural network that you
  train on labelled images. The [LUMAIS version of FIMTrack](https://github.com/LUMAIS/FIMTrack) (2021) can
  use DeepLabCut tracks to set its thresholds and larva numbers.

## Possible additions

Except for conda-forge, none of these is planned. They were left out to keep FIMTrack simple, and could be added if people need
them: please open an issue if you do, or if you would like to contribute one.

- **Connection to another tracker**, see above.
- **Automatic thresholds and larva numbers from DeepLabCut tracks**, as in the
  [LUMAIS version](https://github.com/LUMAIS/FIMTrack). Needs a trained DeepLabCut model.
- **Joining tracks automatically.** A larva gets a new track after touching another one or being lost. Tracks with only one
  possible continuation could be joined, and marked so that they can be checked. For now, use *Unite* in the Results Viewer.
- **Installation from conda-forge**, without downloading the source code. Planned.

Changes and known limitations are listed in [CHANGELOG.md](CHANGELOG.md).
