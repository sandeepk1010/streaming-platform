#!/bin/bash

echo "========================================"
echo "STREAM CONNECTIVITY TEST CASES"
echo "========================================"

# Test 1: NVR Channel 1 (should fail 404)
echo ""
echo "[TEST 1] NVR Channel 1 (192.168.2.103:554)"
timeout 3 ./app --rtsp "rtsp://admin:India123%23@192.168.2.103:554/video/live?channel=1&subtype=0&unicast=true&proto=Onvif" --no-record 2>&1 | grep -E "TEST|404|Not Found|Pipeline state:" &
wait

# Test 2: NVR Channel 0 (try different path)
echo ""
echo "[TEST 2] NVR Channel 0 (192.168.2.103:554)"
timeout 3 ./app --rtsp "rtsp://admin:India123%23@192.168.2.103:554/video/live?channel=0&subtype=0&unicast=true&proto=Onvif" --no-record 2>&1 | grep -E "TEST|404|Not Found|Pipeline state:|PLAYING" &
wait

# Test 3: Camera 2 (should fail connection)
echo ""
echo "[TEST 3] Camera 2 (192.168.2.129:554)"
timeout 3 ./app --rtsp "rtsp://admin:India123%23@192.168.2.129:554/video/live?channel=1&subtype=0&unicast=true&proto=Onvif" --no-record 2>&1 | grep -E "TEST|not-linked|Pipeline state:" &
wait

# Test 4: Camera 1 (should pass)
echo ""
echo "[TEST 4] Camera 1 (192.168.2.128:554) - SHOULD PASS"
timeout 3 ./app --rtsp "rtsp://admin:India123%23@192.168.2.128:554/video/live?channel=1&subtype=0&unicast=true&proto=Onvif" --no-record 2>&1 | grep -E "TEST|PLAYING" &
wait

echo ""
echo "========================================"
echo "TEST COMPLETE"
echo "========================================"
