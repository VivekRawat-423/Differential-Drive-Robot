# ESP32 AS5600 Dual-Wheel Tester

A web-based testing and diagnostics platform for **AS5600 magnetic rotary encoders** and dual DC motor systems using an ESP32 and DRV8833 motor driver.

This project provides independent wheel control, real-time rotational speed measurement, encoder angle monitoring, and magnetic field diagnostics through a browser-based dashboard hosted directly on the ESP32.

## Features

- **Independent motor control:** Control left and right DC motors independently.
- **Bidirectional operation:** Forward and reverse speed control.
- **Real-time RPM measurement:** Calculate individual wheel rotational speeds using AS5600 encoder readings.
- **Encoder angle monitoring:** Display raw 12-bit angular position and degrees.
- **Magnet diagnostics:** Monitor magnet detection, weak/strong magnetic field flags, AGC, and magnitude.
- **Dual I2C interfaces:** Connect two AS5600 sensors using independent ESP32 I2C buses.
- **Web dashboard:** Control and monitor the hardware through a browser.
- **Wireless operation:** ESP32 operates as a standalone Wi-Fi access point.

## Hardware

| Component | Quantity |
|---|---:|
| ESP32 Development Board | 1 |
| AS5600 Magnetic Encoder | 2 |
| Diametrically Magnetized Magnet | 2 |
| N20 DC Geared Motor | 2 |
| DRV8833 Motor Driver | 1 |
| Motor Power Supply | 1 |

## System Architecture

The system consists of two independent encoder channels and two motor control channels.

- Left AS5600 communicates through I2C Bus 0.
- Right AS5600 communicates through I2C Bus 1.
- Both encoders use the default I2C address `0x36`.
- DRV8833 controls both N20 motors through independent PWM outputs.

## Pin Configuration

### Motor Driver – DRV8833

| Signal | ESP32 GPIO |
|---|---:|
| AIN1 | 25 |
| AIN2 | 26 |
| BIN1 | 27 |
| BIN2 | 14 |

### AS5600 – Left Encoder

| Signal | ESP32 GPIO |
|---|---:|
| SDA | 21 |
| SCL | 22 |

### AS5600 – Right Encoder

| Signal | ESP32 GPIO |
|---|---:|
| SDA | 18 |
| SCL | 19 |

*GPIO assignments can be modified in the source code.*

## Software

- Arduino Framework
- ESP32 Arduino Core 3.x
- Wire Library
- WiFi Library
- WebServer Library
- HTML, CSS and JavaScript

No external AS5600 library is required. Sensor registers are accessed directly over I2C.

## Getting Started

1. Clone this repository.
2. Open the project in PlatformIO or Arduino IDE.
3. Configure the GPIO assignments in `main.cpp`.
4. Select the appropriate ESP32 board.
5. Upload the firmware.
6. Connect to the ESP32 Wi-Fi access point.

### Wi-Fi Credentials

| Parameter | Value |
|---|---|
| SSID | `Robot-Tester` |
| Password | `12345678` |
| Dashboard | `http://192.168.4.1` |

## Dashboard

The browser-based dashboard provides:

- Individual left and right wheel RPM.
- Encoder angular position.
- Rotation direction (CW/CCW).
- Magnet detection status.
- AGC and magnetic magnitude readings.
- Independent bidirectional motor speed sliders.
- Emergency motor stop.

## AS5600 Diagnostics

The firmware reads the following AS5600 registers:

| Register | Address | Description |
|---|---|---|
| STATUS | 0x0B | Magnet detection and field strength flags |
| RAW ANGLE | 0x0C | 12-bit angular position |
| AGC | 0x1A | Automatic gain control |
| MAGNITUDE | 0x1B | Magnetic field magnitude |

The AS5600 provides 4096 angular positions per revolution.

RPM is calculated using:

\[
RPM = \frac{\Delta N \times 60}{4096 \times \Delta t}
\]

where:

- \(\Delta N\) = accumulated encoder counts
- \(\Delta t\) = elapsed time in seconds

The implementation uses signed angular differences with wraparound correction to determine rotation direction.

## Testing Procedure

1. Verify I2C communication with both encoders.
2. Check magnet detection and magnetic field strength.
3. Rotate each wheel manually and observe angular position.
4. Test each motor independently at low PWM values.
5. Verify forward and reverse encoder readings.
6. Compare left and right wheel RPM.

## Applications

- Differential-drive mobile robots.
- Wheel encoder calibration.
- Magnetic encoder alignment.
- DC motor testing.
- Wheel velocity measurement.
- Robotics odometry development.

## Future Improvements

- Live RPM versus time graphs.
- Encoder angle visualization.
- Wheel velocity PID controller.
- Encoder calibration utilities.
- Wheel odometry integration.
- Data logging and CSV export.

## License

MIT License.
