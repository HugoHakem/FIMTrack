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

For more informations contact fim[AT]uni-muenster[DOT]de


## Installing FIMTrack

### As an app
Download the file for your system from the *Releases* page of this repository. Nothing else needs to
be installed.

- **macOS** (`.dmg`): open it and drag FIMTrack to *Applications*. The app is not signed with an Apple
  developer certificate, so macOS blocks it the first time: open *System Settings > Privacy &
  Security* and click *Open Anyway*.
- **Linux** (`.tar.gz`): extract it and start `FIMTrack` in the extracted folder. Tested on
  Ubuntu 22.04. Needs a graphics driver (`libGL`), which every desktop installation has.
- **Windows** (`.zip`): extract it and start `FIMTrack.exe`. Not tested yet.

### With pixi
Install [pixi](https://pixi.sh), then:

        git clone https://github.com/HugoHakem/FIMTrack.git
        cd FIMTrack
        pixi run start

## Tracking without the window
`FIMTrack --track <folder>` tracks all images of a folder and writes the usual output folder next to
them, for example to process many recordings with a script. `FIMTrack --help` lists the options.

        pixi run FIMTrack --track my_images --gray 40 --min-area 200 --max-area 500 --fps 10

## Developing
        pixi run -e test test        # automated GUI test, does not open a window
        pixi run -e bundle bundle    # stand-alone app in dist/

To build without pixi you need CMake 3.20, Qt 5.15 and OpenCV 4 or 5:

        cmake -S src -B build -DCMAKE_BUILD_TYPE=Release
        cmake --build build

Changes are listed in [CHANGELOG.md](CHANGELOG.md).
