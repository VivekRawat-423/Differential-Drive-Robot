
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>

// =============================================
// WIFI ACCESS POINT
// =============================================

const char* AP_SSID = "Robot-Tester";
const char* AP_PASSWORD = "12345678";

WebServer server(80);

// =============================================
// PIN CONFIGURATION
// Change according to your wiring
// =============================================

// DRV8833
#define LEFT_IN1   25
#define LEFT_IN2   26
#define RIGHT_IN1  27
#define RIGHT_IN2  14

// Left AS5600
#define SDA_LEFT   21
#define SCL_LEFT   22

// Right AS5600
#define SDA_RIGHT  18
#define SCL_RIGHT  19

// =============================================
// MOTOR SETTINGS
// =============================================

#define PWM_FREQ 20000
#define PWM_BITS 8
#define MAX_SPEED 255

// =============================================
// AS5600 REGISTERS
// =============================================

#define AS5600_ADDR   0x36
#define REG_STATUS    0x0B
#define REG_RAW_ANGLE 0x0C
#define REG_AGC       0x1A
#define REG_MAGNITUDE 0x1B

TwoWire I2C_LEFT = TwoWire(0);
TwoWire I2C_RIGHT = TwoWire(1);

// =============================================
// ENCODER DATA
// =============================================

struct Encoder {
  int angle = 0;
  int previousAngle = 0;

  long ticks = 0;

  float rpm = 0;

  uint8_t status = 0;
  uint8_t agc = 0;
  uint16_t magnitude = 0;

  bool connected = false;
  bool initialized = false;
};

Encoder leftEnc;
Encoder rightEnc;

// =============================================
// MOTOR COMMANDS
// =============================================

int leftSpeed = 0;
int rightSpeed = 0;

// =============================================
// TIMING
// =============================================

unsigned long lastEncoderTime = 0;
unsigned long lastRPMTime = 0;

const unsigned long ENCODER_INTERVAL = 10;
const unsigned long RPM_INTERVAL = 200;

// =============================================
// AS5600 READ FUNCTIONS
// =============================================

uint16_t read16(TwoWire &bus, uint8_t reg) {

  bus.beginTransmission(AS5600_ADDR);
  bus.write(reg);

  if (bus.endTransmission(false) != 0)
    return 0xFFFF;

  if (bus.requestFrom(AS5600_ADDR, (uint8_t)2) != 2)
    return 0xFFFF;

  return ((uint16_t)bus.read() << 8) | bus.read();
}

uint8_t read8(TwoWire &bus, uint8_t reg) {

  bus.beginTransmission(AS5600_ADDR);
  bus.write(reg);

  if (bus.endTransmission(false) != 0)
    return 0xFF;

  if (bus.requestFrom(AS5600_ADDR, (uint8_t)1) != 1)
    return 0xFF;

  return bus.read();
}

// =============================================
// MOTOR CONTROL
// =============================================

void setMotor(int pin1, int pin2, int speed) {

  speed = constrain(speed, -255, 255);

  if (speed > 0) {
    ledcWrite(pin1, speed);
    ledcWrite(pin2, 0);
  }
  else if (speed < 0) {
    ledcWrite(pin1, 0);
    ledcWrite(pin2, -speed);
  }
  else {
    ledcWrite(pin1, 0);
    ledcWrite(pin2, 0);
  }
}

void updateMotors() {

  setMotor(LEFT_IN1, LEFT_IN2, leftSpeed);
  setMotor(RIGHT_IN1, RIGHT_IN2, rightSpeed);
}

void stopMotors() {

  leftSpeed = 0;
  rightSpeed = 0;

  updateMotors();
}

// =============================================
// ENCODER INITIALIZATION
// =============================================

void initEncoder(
  TwoWire &bus,
  Encoder &enc
) {

  uint16_t value = read16(bus, REG_RAW_ANGLE);

  if (value == 0xFFFF) {
    enc.connected = false;
    return;
  }

  enc.angle = value & 0x0FFF;
  enc.previousAngle = enc.angle;

  enc.connected = true;
  enc.initialized = true;
}

// =============================================
// ENCODER UPDATE
// =============================================

void updateEncoder(
  TwoWire &bus,
  Encoder &enc
) {

  uint16_t value = read16(bus, REG_RAW_ANGLE);

  if (value == 0xFFFF) {
    enc.connected = false;
    return;
  }

  enc.connected = true;

  int angle = value & 0x0FFF;
  enc.angle = angle;

  if (!enc.initialized) {
    enc.previousAngle = angle;
    enc.initialized = true;
    return;
  }

  int delta = angle - enc.previousAngle;

  // Handle angle wraparound

  if (delta > 2047) delta -= 4096;
  if (delta < -2048) delta += 4096;

  enc.ticks += delta;

  enc.previousAngle = angle;
}

// =============================================
// RPM CALCULATION
// =============================================

void calculateRPM(
  Encoder &enc,
  unsigned long elapsed
) {

  if (!enc.connected || elapsed == 0) {
    enc.rpm = 0;
    enc.ticks = 0;
    return;
  }

  enc.rpm =
    (enc.ticks * 60000.0) /
    (4096.0 * elapsed);

  enc.ticks = 0;
}

// =============================================
// MAGNET DIAGNOSTICS
// =============================================

void updateMagnet(
  TwoWire &bus,
  Encoder &enc
) {

  enc.status = read8(bus, REG_STATUS);
  enc.agc = read8(bus, REG_AGC);

  uint16_t mag = read16(bus, REG_MAGNITUDE);

  enc.magnitude = (mag == 0xFFFF) ? 0 : mag;
}

// =============================================
// WEB DASHBOARD HTML
// =============================================

const char PAGE[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">

<title>Robot Wheel Tester</title>

<style>

* {
  box-sizing: border-box;
}

body {
  margin: 0;
  padding: 20px;
  background: #10131a;
  color: #e9edf5;
  font-family: Arial, sans-serif;
}

.container {
  max-width: 850px;
  margin: auto;
}

h1 {
  font-size: 25px;
  margin-bottom: 5px;
}

.subtitle {
  color: #8993a5;
  margin-bottom: 25px;
}

.grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 15px;
}

.card {
  background: #1a202c;
  border: 1px solid #30394a;
  border-radius: 14px;
  padding: 18px;
  margin-bottom: 15px;
}

.card h2 {
  margin-top: 0;
  font-size: 17px;
}

.rpm {
  font-size: 38px;
  font-weight: bold;
  color: #62d99a;
  margin: 12px 0;
}

.unit {
  color: #8993a5;
  font-size: 13px;
}

.stats {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 12px;
  margin-top: 15px;
}

.stat {
  background: #252d3b;
  padding: 10px;
  border-radius: 9px;
}

.stat span {
  display: block;
  color: #8993a5;
  font-size: 12px;
  margin-bottom: 6px;
}

.stat strong {
  font-size: 16px;
}

.ok {
  color: #62d99a;
}

.bad {
  color: #ff7070;
}

label {
  display: block;
  margin: 18px 0 8px;
}

.speed {
  text-align: center;
  font-size: 28px;
  font-weight: bold;
  margin: 12px;
}

input[type=range] {
  width: 100%;
  height: 8px;
  accent-color: #62d99a;
  cursor: pointer;
}

.range-labels {
  display: flex;
  justify-content: space-between;
  color: #8993a5;
  font-size: 12px;
}

button {
  width: 100%;
  padding: 14px;
  border: none;
  border-radius: 10px;
  font-size: 15px;
  font-weight: bold;
  cursor: pointer;
  margin-top: 12px;
}

.stop {
  background: #e74c4c;
  color: white;
}

.center {
  text-align: center;
}

.footer {
  color: #8993a5;
  text-align: center;
  font-size: 12px;
  margin-top: 20px;
}

@media(max-width:550px) {
  body { padding: 12px; }
  .grid { grid-template-columns: 1fr; }
}

</style>
</head>

<body>

<div class="container">

<h1>Dual Wheel Tester</h1>
<div class="subtitle">ESP32 + DRV8833 + AS5600</div>

<div class="grid">

<!-- LEFT ENCODER -->

<div class="card">

<h2>LEFT WHEEL</h2>

<div class="rpm" id="lrpm">0.0</div>
<div class="unit">REVOLUTIONS PER MINUTE</div>

<div class="stats">

<div class="stat">
<span>Angle</span>
<strong id="la">0°</strong>
</div>

<div class="stat">
<span>Direction</span>
<strong id="ld">STOP</strong>
</div>

<div class="stat">
<span>Magnet</span>
<strong id="lm">--</strong>
</div>

<div class="stat">
<span>I2C</span>
<strong id="lc">--</strong>
</div>

<div class="stat">
<span>AGC</span>
<strong id="lagc">--</strong>
</div>

<div class="stat">
<span>Magnitude</span>
<strong id="lmag">--</strong>
</div>

</div>

</div>

<!-- RIGHT ENCODER -->

<div class="card">

<h2>RIGHT WHEEL</h2>

<div class="rpm" id="rrpm">0.0</div>
<div class="unit">REVOLUTIONS PER MINUTE</div>

<div class="stats">

<div class="stat">
<span>Angle</span>
<strong id="ra">0°</strong>
</div>

<div class="stat">
<span>Direction</span>
<strong id="rd">STOP</strong>
</div>

<div class="stat">
<span>Magnet</span>
<strong id="rm">--</strong>
</div>

<div class="stat">
<span>I2C</span>
<strong id="rc">--</strong>
</div>

<div class="stat">
<span>AGC</span>
<strong id="ragc">--</strong>
</div>

<div class="stat">
<span>Magnitude</span>
<strong id="rmag">--</strong>
</div>

</div>

</div>

</div>

<!-- MOTOR CONTROLS -->

<div class="card">

<h2>Left Motor Control</h2>

<div class="speed" id="lv">0</div>

<input
type="range"
min="-255"
max="255"
value="0"
id="left"
oninput="setSpeed('left')">

<div class="range-labels">
<span>Reverse -255</span>
<span>STOP</span>
<span>Forward +255</span>
</div>

</div>

<div class="card">

<h2>Right Motor Control</h2>

<div class="speed" id="rv">0</div>

<input
type="range"
min="-255"
max="255"
value="0"
id="right"
oninput="setSpeed('right')">

<div class="range-labels">
<span>Reverse -255</span>
<span>STOP</span>
<span>Forward +255</span>
</div>

</div>

<button class="stop" onclick="stopAll()">
STOP BOTH MOTORS
</button>

<div class="footer">
Live sensor updates | ESP32 local Wi-Fi
</div>

</div>

<script>

let leftValue = 0;
let rightValue = 0;

let requestPending = false;

function setSpeed(side) {

  let slider = document.getElementById(side);
  let value = Number(slider.value);

  if(side === 'left') {
    leftValue = value;
    document.getElementById('lv').innerText = value;
  }
  else {
    rightValue = value;
    document.getElementById('rv').innerText = value;
  }

  sendMotor();
}

async function sendMotor() {

  try {

    await fetch(
      `/set?left=${leftValue}&right=${rightValue}`
    );

  } catch(e) {
    console.log("Motor command failed", e);
  }

}

async function stopAll() {

  leftValue = 0;
  rightValue = 0;

  document.getElementById('left').value = 0;
  document.getElementById('right').value = 0;

  document.getElementById('lv').innerText = 0;
  document.getElementById('rv').innerText = 0;

  try {
    await fetch('/stop');
  } catch(e) {}

}

function direction(rpm) {

  if(rpm > 0.5) return "CW";
  if(rpm < -0.5) return "CCW";

  return "STOP";
}

function magnet(status) {

  if(status < 0) return "ERROR";

  if(status & 0x20) {
    if(status & 0x10) return "WEAK";
    if(status & 0x08) return "STRONG";
    return "DETECTED";
  }

  return "NOT FOUND";
}

function setText(id, value, good) {

  let el = document.getElementById(id);

  el.innerText = value;

  el.className = good ? "ok" : "bad";
}

async function refresh() {

  if(requestPending) return;

  requestPending = true;

  try {

    let response = await fetch('/api');
    let d = await response.json();

    document.getElementById('lrpm').innerText =
      d.left.rpm.toFixed(2);

    document.getElementById('rrpm').innerText =
      d.right.rpm.toFixed(2);

    document.getElementById('la').innerText =
      d.left.angle.toFixed(2) + "°";

    document.getElementById('ra').innerText =
      d.right.angle.toFixed(2) + "°";

    document.getElementById('ld').innerText =
      direction(d.left.rpm);

    document.getElementById('rd').innerText =
      direction(d.right.rpm);

    setText('lc', d.left.connected ? 'ONLINE' : 'OFFLINE',
      d.left.connected);

    setText('rc', d.right.connected ? 'ONLINE' : 'OFFLINE',
      d.right.connected);

    setText('lm', magnet(d.left.status),
      d.left.status >= 0 && (d.left.status & 0x20) &&
      !(d.left.status & 0x18));

    setText('rm', magnet(d.right.status),
      d.right.status >= 0 && (d.right.status & 0x20) &&
      !(d.right.status & 0x18));

    document.getElementById('lagc').innerText = d.left.agc;
    document.getElementById('ragc').innerText = d.right.agc;

    document.getElementById('lmag').innerText =
      d.left.magnitude;

    document.getElementById('rmag').innerText =
      d.right.magnitude;

  } catch(e) {
    console.log("Sensor connection lost", e);
  }

  requestPending = false;
}

setInterval(refresh, 200);
refresh();

</script>

</body>
</html>

)rawliteral";

// =============================================
// JSON API
// =============================================

void sendEncoderJSON(
  Encoder &enc,
  String &json
) {

  json += "{";

  json += "\"rpm\":" + String(enc.rpm, 2) + ",";
  json += "\"angle\":" +
          String(enc.angle * 360.0 / 4096.0, 2) + ",";

  json += "\"status\":" +
          String(enc.connected ? enc.status : -1) + ",";

  json += "\"agc\":" + String(enc.agc) + ",";
  json += "\"magnitude\":" + String(enc.magnitude) + ",";

  json += "\"connected\":";
  json += enc.connected ? "true" : "false";

  json += "}";
}

void handleAPI() {

  String json = "{";

  json += "\"left\":";
  sendEncoderJSON(leftEnc, json);

  json += ",\"right\":";
  sendEncoderJSON(rightEnc, json);

  json += "}";

  server.send(200, "application/json", json);
}

// =============================================
// WEB ROUTES
// =============================================

void setupWebServer() {

  server.on("/", HTTP_GET, []() {

    server.send_P(200, "text/html", PAGE);

  });

  server.on("/api", HTTP_GET, handleAPI);

  server.on("/set", HTTP_GET, []() {

    if(server.hasArg("left")) {
      leftSpeed = constrain(
        server.arg("left").toInt(), -255, 255
      );
    }

    if(server.hasArg("right")) {
      rightSpeed = constrain(
        server.arg("right").toInt(), -255, 255
      );
    }

    updateMotors();

    server.send(200, "text/plain", "OK");

  });

  server.on("/stop", HTTP_GET, []() {

    stopMotors();

    server.send(200, "text/plain", "STOPPED");

  });

  server.begin();
}

// =============================================
// SETUP
// =============================================

void setup() {

  Serial.begin(115200);

  // Start independent I2C buses

  I2C_LEFT.begin(SDA_LEFT, SCL_LEFT, 400000);
  I2C_RIGHT.begin(SDA_RIGHT, SCL_RIGHT, 400000);

  // Attach PWM

  ledcAttach(LEFT_IN1, PWM_FREQ, PWM_BITS);
  ledcAttach(LEFT_IN2, PWM_FREQ, PWM_BITS);

  ledcAttach(RIGHT_IN1, PWM_FREQ, PWM_BITS);
  ledcAttach(RIGHT_IN2, PWM_FREQ, PWM_BITS);

  stopMotors();

  delay(300);

  // Initialize encoders

  initEncoder(I2C_LEFT, leftEnc);
  initEncoder(I2C_RIGHT, rightEnc);

  // Start Wi-Fi AP

  WiFi.mode(WIFI_AP);

  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println("\nRobot Wheel Tester");

  Serial.print("WiFi: ");
  Serial.println(AP_SSID);

  Serial.print("Password: ");
  Serial.println(AP_PASSWORD);

  Serial.print("Dashboard: http://");
  Serial.println(WiFi.softAPIP());

  // Start web server

  setupWebServer();

  lastEncoderTime = millis();
  lastRPMTime = millis();

  Serial.println("Dashboard ready!");
}

// =============================================
// MAIN LOOP
// =============================================

void loop() {

  server.handleClient();

  unsigned long now = millis();

  // Encoder sampling

  if(now - lastEncoderTime >= ENCODER_INTERVAL) {

    lastEncoderTime = now;

    updateEncoder(I2C_LEFT, leftEnc);
    updateEncoder(I2C_RIGHT, rightEnc);

  }

  // RPM calculation and magnet diagnostics

  if(now - lastRPMTime >= RPM_INTERVAL) {

    unsigned long elapsed = now - lastRPMTime;

    lastRPMTime = now;

    calculateRPM(leftEnc, elapsed);
    calculateRPM(rightEnc, elapsed);

    updateMagnet(I2C_LEFT, leftEnc);
    updateMagnet(I2C_RIGHT, rightEnc);

  }

}
