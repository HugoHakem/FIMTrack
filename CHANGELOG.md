# Changelog

Changes of this fork compared with [FIMTrack 2.1](https://github.com/i-git/FIMTrack).
The format follows [Keep a Changelog](https://keepachangelog.com).

## [Unreleased]

### Fixed

- Builds with OpenCV 5.0, which has the contour functions in a module of its own.

## [2.2.0] - 2026-12-20

### Added

- Installation with [pixi](https://pixi.sh) on macOS, Linux and Windows.
- Stand-alone app that needs no installation of Qt, OpenCV or pixi: `pixi run bundle` creates a
  disk image (macOS), a folder to extract (Linux) or a zip file (Windows).
- Application icon.
- Videos can be opened directly (*Load*, or `--track video.avi`), without exporting images first. The
  frames are saved in a folder next to the video, the FPS is taken from the video, and a warning
  appears if frames are missing. Gray values are kept as recorded.
- Tracking without opening a window: `FIMTrack --track <folder> --gray 20 --fps 30`
  (all options: `FIMTrack --help`). `--no-background` skips the background subtraction for
  images that are already corrected.
- Automated test that clicks through the main window and the Results Viewer: `pixi run test`.
- A warning in the log when no larvae are found.
- A warning when images seem to be missing in a sequence, judged by the numbers in the file names.
- Total brightness of each larva (`brightness`): the sum of the original gray values inside its contour,
  in the table (last rows, all others stay where they were), the Results Viewer and the plots. Compare
  it only between recordings with the same lighting and camera settings. It is empty for results of
  earlier versions, and for time steps copied in the Results Viewer until the larva is edited there.

### Changed

- *Results Viewer, "Load Results":* select only the output file (`.yml`). The images are found with the list in that
  file, also if the folder was moved together with its results. Before, all images had to be selected by hand first.
- Builds with CMake, Qt 6 (or 5.15) and OpenCV 4 or 5. QCustomPlot 2.1 is downloaded automatically.
- *Preview* marks the larvae that tracking will detect. It used to ignore the background and the regions
  of interest, so motionless larvae or the edge of the plate looked detected although tracking ignores
  them. It can also show the background, and the image after the subtraction. Until the background is
  calculated (the first *Preview* of a job), images are shown without marks.
- The background is calculated on several processor cores, and reused as long as the images stay the same.
- *Results Viewer:* loads much faster with many tracks (6 instead of 50 seconds for 3,000 tracks on a Mac).

### Fixed

**These affected results.** Data from FIMTrack 2.1 may be worth checking if it applies to you:

- *Results Viewer, "Unite":* velocity and acceleration were recalculated for the wrong larva
  (or FIMTrack crashed) whenever a larva's number differed from its position in the list,
  for example after deleting another larva.
- *Results Viewer, "Copy to previous/next time step":* go phase and movement direction were
  updated for the wrong larva, or FIMTrack crashed, in the same situation.
- *Results Viewer, image order:* images with un-padded names ("2.00 s.tif", "10.00 s.tif") were
  sorted alphabetically and did not match their tracks. All image lists now use the same
  ordering, which no longer depends on the system language.
- *Results Viewer, undistortion:* results recorded with a camera calibration were drawn on the
  uncorrected images, because the calibration file was never asked for.
- The acceleration of the last frame of a track was random, so repeated runs differed slightly.

**Crashes and other problems:**

- Windows: images in folders with accents or other special characters could not be opened.
- Crash when no larva was detected, or when tracking was stopped before the first detection.
- Crash when clicking *Preview* without a loaded image; wrong path when a job or the first column
  was selected.
- A late click on *Stop* also stopped the next tracking run.
- The frame rate (FPS) could not be changed after loading a camera calibration.
- Cancelling *Load Camera Setting* discarded the current calibration.
- macOS: Cmd+A did not work in the file windows. It may still select only a part of a long list, so FIMTrack now
  asks whether to load the whole sequence if only a part of it was selected.

### Known limitations

- For image sequences, set the FPS in the preferences (default 10) to that of your recording. Check it
  also before opening results in the Results Viewer, even if they come from a video: velocity, go phase
  and movement direction are calculated over one second, with the FPS that is set at that moment.
- The *go phase* uses a speed threshold derived from "Max Larvae Area", so compare it only between
  recordings tracked with the same settings.
- Images missing at the start or the end of a sequence can't be noticed, nor those in files without a
  running number.
- With a camera calibration, tracking corrects the background but not the images, so the two don't match
  exactly, and *Preview* (which corrects both) may differ from the tracking. The same happens in
  FIMTrack 2.1. Recordings without a calibration are not affected.
