# Stream Connectivity Test Suite

## Test Framework Features

### 1. **Automatic Stream Detection**
- Waits up to 5 seconds for first frame from RTSP stream
- Breaks early if connection fails
- Reports frame count and FPS for successful streams

### 2. **Error Classification**
The app now distinguishes between:

- **✓ PASS**: Stream connected and PLAYING
  - Exit code: 0 (success)
  - Message: "Stream connected (PLAYING state reached...)"
  
- **✗ FAIL: 404 Not Found** 
  - Cause: Wrong RTSP endpoint/channel
  - Recovery: Discover correct path via ONVIF or HTTP interface
  
- **✗ FAIL: not-linked**
  - Cause: Camera offline or codec mismatch
  - Recovery: Verify camera is online, check IP/network
  
- **✗ FAIL: Connection refused**
  - Cause: RTSP port closed or firewall blocking
  - Recovery: Check camera firewall, verify port 554 open

### 3. **Test Results Summary**

| Device | IP | RTSP URL | Status | Notes |
|--------|----|---------:|--------|-------|
| Camera 1 | 192.168.2.128 | channel=1&subtype=0 | ✅ PASS | Working, H264, 25fps |
| Camera 2 | 192.168.2.129 | channel=1&subtype=0 | ❌ FAIL | Offline or different path |
| NVR | 192.168.2.103 | channel=1&subtype=0 | ❌ FAIL | 404: Wrong channel path |
| NVR | 192.168.2.103 | channel=0&subtype=0 | ? | Not tested yet |

### 4. **How to Use Tests**

**Single Camera Test:**
```bash
./app --rtsp "rtsp://admin:India123%23@192.168.2.128:554/video/live?channel=1&subtype=0&unicast=true&proto=Onvif" --no-record
```

**Expected Output on PASS:**
```
[TEST] Starting stream connectivity test...
[TEST] Pipeline transitioning to PLAYING...
Pipeline state: NULL -> READY
Pipeline state: READY -> PAUSED  
Pipeline state: PAUSED -> PLAYING
[TEST] ✓ Pipeline reached PLAYING state - waiting for first frame...
[TEST] ✓ PASS: Stream connected (PLAYING state reached in XXXms)
```

**Expected Output on FAIL (404):**
```
[TEST] Starting stream connectivity test...
[TEST] Pipeline transitioning to PLAYING...
Pipeline state: NULL -> READY
Pipeline state: READY -> PAUSED
[TEST] ✗ FAIL: Not found
[TEST]   Cause: RTSP endpoint not found (404)
```

### 5. **Discovering Missing RTSP Paths**

For NVR and Camera 2, use ONVIF discovery:

```bash
# Replace IP with target device
DEVICE_IP="192.168.2.129"

# Get available profiles/channels
for i in {0..3}; do
  echo "Trying channel=$i..."
  timeout 2 ./app --rtsp "rtsp://admin:India123%23@$DEVICE_IP:554/video/live?channel=$i&subtype=0&unicast=true&proto=Onvif" --no-record 2>&1 | grep -E "PASS|FAIL|404"
done
```

### 6. **Implementation Details**

**Files Modified:**
- `pipeline.h` - Added: `_frame_count`, `_stream_ready`, `_stream_start_time`
- `pipeline.cpp` - Enhanced error detection and frame counting:
  - Auto-detects stream PLAYING state
  - Counts frames for FPS calculation
  - Distinguishes display errors from connection errors
  - Reports specific failure reasons

**Test Timeout:** 5 seconds
**Display Errors Ignored:** Yes (ximagesink window close doesn't fail test)
**Frame Counter:** Active when OpenCV is enabled (`--opencv` flag)
