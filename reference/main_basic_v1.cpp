
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <USB.h>
#include <USBHIDKeyboard.h>

// ==========================================
// HACKCABLE - BASIC V2 TEST FIRMWARE
// ESP32-S3-MINI-1-N8
// ==========================================

// WiFi configuration
const char* AP_SSID = "HackCable-Setup";
const char* AP_PASSWORD = ""; // Open AP for bench testing

// Web server
WebServer server(80);

// USB HID keyboard
USBHIDKeyboard Keyboard;

// State
bool hidReady = false;
bool testPending = false;
bool testRunning = false;

unsigned long testCount = 0;
unsigned long lastTestTime = 0;

// ==========================================
// WEBPAGE
// ==========================================

const char webpage[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">

    <title>HackCable</title>

    <style>
        body {
            background: #101010;
            color: #00ff66;
            font-family: monospace;
            text-align: center;
            padding: 25px;
        }

        .container {
            max-width: 450px;
            margin: auto;
        }

        h1 {
            font-size: 28px;
        }

        .card {
            border: 1px solid #00ff66;
            padding: 20px;
            margin-top: 25px;
            border-radius: 8px;
        }

        button {
            background: #00ff66;
            color: black;
            border: none;
            padding: 15px;
            width: 100%;
            font-size: 16px;
            font-weight: bold;
            margin-top: 20px;
            cursor: pointer;
            border-radius: 5px;
        }

        #status {
            margin-top: 20px;
            white-space: pre-wrap;
            text-align: left;
            font-size: 13px;
        }

        .warning {
            color: #ffaa00;
            font-size: 12px;
        }
    </style>
</head>

<body>

<div class="container">

    <h1>HACKCABLE</h1>
    <p>USB HID Test Interface</p>

    <div class="card">

        <h3>Keyboard Test</h3>

        <p>
            Send a harmless test message
            to the connected USB computer.
        </p>

        <p class="warning">
            First open Notepad on your Windows PC
            and click inside the document.
        </p>

        <button onclick="runTest()">
            RUN HID TEST
        </button>

    </div>

    <div class="card">
        <h3>Device Status</h3>
        <div id="status">Connecting...</div>
    </div>

</div>

<script>

async function runTest() {

    const status = document.getElementById("status");

    status.textContent = "Sending request...";

    try {

        const response = await fetch("/test", {
            method: "POST"
        });

        const message = await response.text();

        status.textContent = message;

    } catch (error) {

        status.textContent = "Request failed: " + error;

    }

}

async function refreshStatus() {

    try {

        const response = await fetch("/status");

        const data = await response.json();

        document.getElementById("status").textContent =
            "WiFi AP: " + data.wifi + "\n" +
            "USB HID: " + data.hid + "\n" +
            "Running: " + data.running + "\n" +
            "Tests completed: " + data.test_count + "\n" +
            "Last test: " + data.last_test_ms + " ms";

    } catch (error) {

        document.getElementById("status").textContent =
            "Status unavailable";

    }

}

refreshStatus();

setInterval(refreshStatus, 1000);

</script>

</body>
</html>

)rawliteral";

// ==========================================
// WEB SERVER HANDLERS
// ==========================================

void handleRoot() {

    server.send(
        200,
        "text/html",
        webpage
    );

}

void handleStatus() {

    String json = "{";

    json += "\"wifi\":true,";
    json += "\"hid\":";
    json += hidReady ? "true" : "false";
    json += ",";

    json += "\"running\":";
    json += testRunning ? "true" : "false";
    json += ",";

    json += "\"test_count\":";
    json += String(testCount);
    json += ",";

    json += "\"last_test_ms\":";
    json += String(lastTestTime);

    json += "}";

    server.send(
        200,
        "application/json",
        json
    );

}

void handleTest() {

    if (!hidReady) {

        server.send(
            503,
            "text/plain",
            "USB HID is not ready"
        );

        return;

    }

    if (testPending || testRunning) {

        server.send(
            409,
            "text/plain",
            "A test is already running"
        );

        return;

    }

    testPending = true;

    Serial.println("[HackCable] HID test queued");

    server.send(
        200,
        "text/plain",
        "HID test queued"
    );

}

// ==========================================
// USB HID TEST
// ==========================================

void executeTest() {

    testPending = false;
    testRunning = true;

    Serial.println("[HackCable] Starting HID test");

    // Give the host time to prepare
    delay(700);

    // Fixed, harmless test message
    Keyboard.print("Hello from HackCable!");

    Keyboard.write(KEY_RETURN);

    // Release all keys
    Keyboard.releaseAll();

    testCount++;

    lastTestTime = millis();

    testRunning = false;

    Serial.println("[HackCable] HID test completed");

}

// ==========================================
// SETUP
// ==========================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("==============================");
    Serial.println("      HACKCABLE V2");
    Serial.println("==============================");

    Serial.printf(
        "Chip: %s\n",
        ESP.getChipModel()
    );

    Serial.printf(
        "Flash: %u MB\n",
        ESP.getFlashChipSize() / (1024 * 1024)
    );

    Serial.printf(
        "Free heap: %u bytes\n",
        ESP.getFreeHeap()
    );

    // --------------------------------------
    // USB HID
    // --------------------------------------

    Keyboard.begin();

    USB.begin();

    delay(500);

    hidReady = true;

    Serial.println("[USB] HID initialized");

    // --------------------------------------
    // WiFi Access Point
    // --------------------------------------

    WiFi.mode(WIFI_AP);

    bool apStarted = WiFi.softAP(AP_SSID);

    if (apStarted) {

        Serial.println("[WiFi] Access Point started");

        Serial.print("[WiFi] SSID: ");
        Serial.println(AP_SSID);

        Serial.print("[WiFi] IP: ");
        Serial.println(WiFi.softAPIP());

    } else {

        Serial.println("[WiFi] AP initialization FAILED");

    }

    // --------------------------------------
    // HTTP ROUTES
    // --------------------------------------

    server.on(
        "/",
        HTTP_GET,
        handleRoot
    );

    server.on(
        "/status",
        HTTP_GET,
        handleStatus
    );

    server.on(
        "/test",
        HTTP_POST,
        handleTest
    );

    server.onNotFound([]() {

        server.send(
            404,
            "text/plain",
            "Not found"
        );

    });

    server.begin();

    Serial.println("[HTTP] Web server started");

    Serial.println("==============================");
    Serial.println("      HACKCABLE READY");
    Serial.println("==============================");

}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

    server.handleClient();

    if (testPending && !testRunning) {

        executeTest();

    }

    delay(2);

}
