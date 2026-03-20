# Streaming Platform - Full Project Explanation

## 1. Project Purpose
This project is a C++ RTSP streaming application built on GStreamer.

Main goals:
- Connect to RTSP camera or NVR streams.
- Decode stream for local processing/display.
- Optionally record video to segmented MP4 files.
- Optionally run OpenCV-based motion detection.
- Validate stream health with built-in runtime test output.

## 2. Project Structure
- `main.cpp`: Entry point, config parsing, pipeline lifecycle.
- `config.h`: `AppConfig` structure (all runtime options).
- `config.cpp`: CLI argument parser and config printer.
- `rtsp_client.h/.cpp`: Lightweight RTSP URL wrapper class.
- `pipeline.h`: Pipeline class interface and state fields.
- `pipeline.cpp`: Full GStreamer graph creation, runtime loop, message handling, stream tests, optional OpenCV motion logic.
- `.vscode/settings.json`: Integrated terminal environment sanitization for Snap-related library conflicts.
- `TEST_REPORT.md`: Stream test scenarios and results notes.

## 3. Runtime Data Flow
### 3.1 Common ingest path
`rtspsrc -> rtph264depay|rtph265depay -> decodebin -> videoconvert -> queue_proc`

### 3.2 Processing/display path
- With OpenCV build and `--opencv`:
  - `queue_proc -> appsink -> on_new_sample()`
  - Frames are pulled and processed in C++ callback.
- Without OpenCV:
  - `queue_proc -> ximagesink` (fallback `xvimagesink`, then `fakesink`).

### 3.3 Recording path (when recording is enabled)
`videoconvert -> tee`
- Branch A (recording):
  - `tee -> queue_file -> valve -> encoder(x264/x265 or Jetson nvv4l2) -> parser -> splitmuxsink`
- Branch B (processing):
  - `tee -> queue_proc -> appsink/videosink`

## 4. Command-Line Options
Supported options from `config.cpp`:
- `--rtsp <url>`: Required RTSP URL.
- `--out <prefix>`: Output file prefix (default `output`).
- `--codec h264|h265`: Depay/encode codec selection (default `h264`).
- `--bitrate <kbps>`: Encoder bitrate for software encoding (default `4000`).
- `--segment-sec <n>`: MP4 segment length in seconds (default `300`).
- `--jetson`: Use Jetson hardware path (`nvvidconv` + `nvv4l2h264enc/h265enc`).
- `--opencv`: Enable appsink OpenCV processing path.
- `--motion`: Enable motion-based valve control (requires `--opencv`).
- `--no-record`: Disable file recording branch.
- `--verbose`: Increase verbosity counter.

## 5. Stream Health Test Logic
`Pipeline::run()` includes connectivity checks:
- Prints test start and transition status.
- Starts pipeline and tracks elapsed time.
- Uses a 5-second timeout waiting for first frame.
- Reports pass/fail messages.
- Classifies common failures:
  - RTSP 404 not found.
  - not-linked (often codec/path mismatch or stream negotiation issue).
  - connection refused.
- Treats display-window close as non-stream failure where applicable.

Important note:
- Frame counting is performed in `on_new_sample()` (OpenCV path). If using display sink only, PLAYING-state evidence may be used to infer partial success.

## 6. OpenCV Motion Detection Path
Inside `on_new_sample()`:
- Pull frame from appsink.
- Convert to grayscale.
- Gaussian blur.
- Difference against previous frame.
- Threshold and compute motion amount.
- Compare to area-scaled threshold.
- If motion is detected and recording valve exists, open valve (`drop=FALSE`).
- If motion ends and motion mode is enabled, close valve (`drop=TRUE`).

## 7. Recording Implementation
Recording is done with `splitmuxsink`:
- File pattern: `<prefix>_%05d.mp4`
- Segment size controlled by `max-size-time = segment_seconds * GST_SECOND`.
- MP4 muxing via `mp4mux`.

Software encoding mode:
- H264: `x264enc + h264parse`
- H265: `x265enc + h265parse`

Jetson mode:
- `nvvidconv + nvv4l2h264enc/h265enc + parser`

## 8. Dependencies and What They Do
## 8.1 Core build/runtime
- C++17 compiler (`g++`).
- GStreamer core libraries.
- GStreamer app library (`appsink`).
- GStreamer video library (video caps/info handling).

## 8.2 GStreamer plugins used by code
- `rtspsrc`
- `rtph264depay`, `rtph265depay`
- `decodebin`
- `videoconvert`
- `tee`, `queue`, `valve`
- `x264enc`, `x265enc`
- `h264parse`, `h265parse`
- `splitmuxsink`, `mp4mux`
- `appsink`
- `ximagesink` / `xvimagesink` / `fakesink`

## 8.3 Optional OpenCV
- Required only when compiled with `USE_OPENCV` and using `--opencv` / `--motion`.

## 8.4 Optional Jetson/NVIDIA path
- Requires NVIDIA Jetson multimedia stack and drivers providing:
  - `nvvidconv`
  - `nvv4l2h264enc`
  - `nvv4l2h265enc`

## 8.5 Environment sanitization (important on Snap-based VS Code)
From `.vscode/settings.json`:
- Unsets `GTK_PATH`, `GIO_MODULE_DIR`, `LD_PRELOAD`, `LD_LIBRARY_PATH` in integrated terminal.
- Pins `GST_PLUGIN_SCANNER` to system path.

Reason:
- Prevents Snap/runtime mixed-library symbol issues during GStreamer execution.

## 9. Drivers and System Components
This project does not include custom kernel drivers.
It depends on system-provided components:
- Network stack (for RTSP/TCP/UDP transport).
- Camera/NVR RTSP server implementation.
- GStreamer plugin shared libraries.
- X11/GUI stack for `ximagesink`/`xvimagesink` display.
- NVIDIA multimedia driver stack on Jetson if `--jetson` is used.

## 10. Build Guidance
Example basic build:
```bash
g++ -std=c++17 -O2 main.cpp config.cpp pipeline.cpp rtsp_client.cpp \
  $(pkg-config --cflags --libs gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) \
  -o app
```

If OpenCV code path is required, compile with `USE_OPENCV` and OpenCV libs, for example:
```bash
g++ -std=c++17 -O2 -DUSE_OPENCV main.cpp config.cpp pipeline.cpp rtsp_client.cpp \
  $(pkg-config --cflags --libs gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0 opencv4) \
  -o app
```

## 11. Run Examples
Camera direct stream (no record):
```bash
./app --rtsp "rtsp://admin:India123%23@192.168.2.128:554/video/live?channel=1&subtype=0&unicast=true&proto=Onvif" --no-record
```

NVR channel 1 H264:
```bash
./app --rtsp "rtsp://admin:India123%23@192.168.2.103:554/cam/realmonitor?channel=1&subtype=0" --codec h264 --no-record
```

NVR channel 2 H265:
```bash
./app --rtsp "rtsp://admin:India123%23@192.168.2.103:554/cam/realmonitor?channel=2&subtype=0" --codec h265 --no-record
```

OpenCV processing mode:
```bash
./app --rtsp "<url>" --opencv --no-record
```

Record mode with segmentation:
```bash
./app --rtsp "<url>" --out recording --codec h264 --segment-sec 300
```

## 12. Current Known Stream Mapping
- Camera `192.168.2.128`:
  - `.../video/live?channel=1&subtype=0&unicast=true&proto=Onvif` (working)
- NVR `192.168.2.103`:
  - `.../cam/realmonitor?channel=1&subtype=0` works (H264)
  - `.../cam/realmonitor?channel=2&subtype=0` works (H265)
- Camera `192.168.2.129`:
  - Previous tested path failed; endpoint or codec may differ.

## 13. Troubleshooting Quick Reference
- Error `Not Found (404)`:
  - RTSP path/channel is wrong.
- Error `not-linked`:
  - Often codec mismatch (`--codec h264` vs actual H265) or pad/caps mismatch.
- Error `Output window was closed`:
  - GUI sink window closed; stream may still be valid.
- No display on server/headless machine:
  - Use OpenCV/appsink mode or fakesink; avoid X11 sinks.
- Snap libc/symbol issues:
  - Use sanitized terminal environment from `.vscode/settings.json`.

## 14. Possible Future Improvements
- Auto-detect H264/H265 from incoming RTP caps and switch depayloader automatically.
- Add reconnect/backoff logic for unstable networks.
- Add health endpoint/log export for monitoring.
- Add multi-camera ingest in one process.
- Add unit/integration tests around config parsing and RTSP URL validation.

./app --rtsp "rtsp://admin:India123%23@192.168.2.128:554/video/live?channel=1&subtype=0&unicast=true&proto=Onvif" --opencv --no-record

./app --rtsp "rtsp://admin:India123%23@192.168.2.103:554/cam/realmonitor?channel=2&subtype=0" --codec h265 --opencv --no-record