# Changelog

Changes of this fork compared with [FIMTrack 2.1](https://github.com/i-git/FIMTrack).
The format follows [Keep a Changelog](https://keepachangelog.com).

## [Unreleased]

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

### Changed
- Builds with CMake, Qt 6 (or 5.15) and OpenCV 4 or 5. QCustomPlot 2.1 is downloaded automatically.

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

### Known limitations
- For image sequences, set the FPS in the preferences (default 10) to that of your recording. Check it
  also before opening results in the Results Viewer, even if they come from a video: velocity, go phase
  and movement direction are calculated over one second, with the FPS that is set at that moment.
- The *go phase* uses a speed threshold derived from "Max Larvae Area", so compare it only between
  recordings tracked with the same settings.
- FIMTrack does not warn about missing images in a sequence (for videos it does).
