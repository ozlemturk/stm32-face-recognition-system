
# STM32 Face Recognition System

![Python](https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white)
![C](https://img.shields.io/badge/C-A8B9CC?style=for-the-badge&logo=c&logoColor=black)
![STM32](https://img.shields.io/badge/STM32-03234E?style=for-the-badge&logo=stmicroelectronics&logoColor=white)
![OpenCV](https://img.shields.io/badge/OpenCV-5C3EE8?style=for-the-badge&logo=opencv&logoColor=white)

## About the Project

This project is a real-time face recognition-based access control prototype that combines computer vision and embedded systems.

I developed this project to explore how artificial intelligence applications can communicate with microcontrollers and interact with physical hardware.

Face detection and recognition are performed on a computer using Python, OpenCV, dlib, and the face_recognition library. The recognition results are transmitted to an STM32F407 microcontroller through a custom UART communication protocol.

Based on the received data, the STM32 controls the onboard LEDs and displays the recognition status on an SSD1306 OLED screen.

In addition to face recognition, I focused on communication reliability by implementing CRC-8 error detection, ACK/NACK responses, and an automatic packet retransmission mechanism.

<p align="center">
  <img src="docs/hardware_setup.jpeg" width="650" alt="Hardware Setup">
</p>

---

## Project Demo

[Watch the system demonstration](docs/face_recognition_demo.mp4)

---

## Features

### Computer Vision

- Real-time face detection using dlib
- Face encoding and recognition
- Comparison with a registered reference face
- Live camera processing using OpenCV

### Embedded Software

- STM32F407 firmware development using C and HAL
- Interrupt-driven UART reception
- Finite State Machine (FSM) for packet processing
- Critical sections for shared variables
- GPIO-based LED control
- SSD1306 OLED control through I2C
- Communication timeout handling

### Communication Protocol

- Custom three-byte UART packet structure
- CRC-8 error detection
- ACK/NACK mechanism
- Automatic packet retransmission
- Invalid packet detection

---

## System Architecture

The system consists of two main parts: a computer vision application running on a computer and embedded firmware running on the STM32F407.

```text
             +---------------------------+
             |          Webcam           |
             +-------------+-------------+
                           |
                           v
             +---------------------------+
             |   Python / OpenCV / dlib  |
             +-------------+-------------+
                           |
                           v
             +---------------------------+
             |     Face Recognition      |
             +-------------+-------------+
                           |
                           v
             +---------------------------+
             |    UART Packet + CRC-8    |
             +-------------+-------------+
                           |
                           v
             +---------------------------+
             |    Waveshare FT232RL      |
             +-------------+-------------+
                           |
                      UART 9600
                           |
                           v
             +---------------------------+
             |         STM32F407         |
             |     Packet Validation     |
             +-------------+-------------+
                           |
                +----------+----------+
                |                     |
                v                     v
          +-----------+         +-----------+
          |   GPIO    |         |    I2C    |
          +-----+-----+         +-----+-----+
                |                     |
                v                     v
          LED Indicators        SSD1306 OLED
```

**Feedback channel:** STM32 → ACK/NACK → Python

The computer performs face recognition, while the STM32 is responsible for packet validation, communication management, and hardware control.

---

## Hardware Components

| Component | Description |
|---|---|
| STM32F407G Discovery | ARM Cortex-M4 microcontroller board |
| Waveshare FT232RL | USB-to-TTL serial converter |
| SSD1306 OLED | 128x64 I2C display |
| Breadboard | Hardware prototyping |
| Jumper wires | Electrical connections |
| Webcam | Real-time image acquisition |

<p align="center">
  <img src="docs/waveshare_ft232rl.jpeg" width="280" alt="Waveshare FT232RL">
  <br>
  <em>Waveshare FT232RL USB-to-TTL Converter</em>
</p>

---

## Hardware Connections

### UART — USART2

| Waveshare FT232RL | STM32F407 |
|---|---|
| TXD | PA3 (USART2_RX) |
| RXD | PA2 (USART2_TX) |
| GND | GND |

The USB-to-TTL converter operates in 3.3V mode. Its VCC and 5V pins are not connected.

### I2C — SSD1306 OLED

| SSD1306 OLED | STM32F407 |
|---|---|
| VCC | 3.3V |
| GND | GND |
| SCL | PB6 |
| SDA | PB7 |

### Onboard LEDs

| LED | GPIO Pin | Function |
|---|---|---|
| Green | PD12 | Access granted |
| Red | PD14 | Access denied |

---

## UART Communication Protocol

Instead of transmitting only the recognition result as a single character, I implemented a custom packet structure to validate received data and handle communication errors.

### UART Configuration

| Parameter | Value |
|---|---|
| Interface | USART2 |
| Baud rate | 9600 |
| Data bits | 8 |
| Parity | None |
| Stop bits | 1 |
| Flow control | None |
| Communication mode | Asynchronous |

### Packet Structure

Each packet consists of three bytes (24 bits).

```text
+----------------+----------------+----------------+
|     HEADER     |      DATA      |     CRC-8      |
+----------------+----------------+----------------+
|      0xAA      | Recognition    |   Calculated   |
|                |    Status      |      CRC       |
+----------------+----------------+----------------+
|     1 Byte     |     1 Byte     |     1 Byte     |
+----------------+----------------+----------------+
```

- **Header:** Indicates the beginning of a packet.
- **Data:** Contains the face recognition result as an ASCII character.
- **CRC-8:** Used to detect errors in the data byte.

### Recognition States

| Status | ASCII (Hex) | Description | Example Packet |
|---|---|---|---|
| '1' | 0x31 | Known face detected | AA 31 97 |
| '0' | 0x30 | Unknown face detected | AA 30 90 |
| '2' | 0x32 | No face detected | AA 32 9E |

---

## CRC-8 Error Detection

CRC-8 is implemented on both the Python and STM32 sides using the same calculation parameters.

| Parameter | Value |
|---|---|
| Polynomial | 0x07 |
| Initial value | 0x00 |
| CRC length | 8 bits |
| Final XOR | 0x00 |
| Protected field | Data byte |

When a packet arrives, the STM32 calculates the CRC of the received data byte and compares it with the CRC included in the packet.

If the CRC values match and the recognition status is valid, the packet is accepted. Otherwise, it is rejected.

```text
             Received Packet
                    |
                    v
           Calculate CRC-8
                    |
                    v
        Compare with Received CRC
                    |
           +--------+--------+
           |                 |
         Match            Mismatch
           |                 |
           v                 v
     Validate Status     Reject Packet
           |                 |
       Valid Status          |
           |                 |
           v                 v
          ACK               NACK
```

CRC-8 provides error detection rather than error correction or cryptographic security.

---

## ACK/NACK and Retransmission

After validating a packet, the STM32 sends a one-byte response to the Python application.

| Response | Value | Description |
|---|---|---|
| ACK | 0x00 | Packet accepted |
| NACK | 0x01 | Packet rejected |

### Successful Communication

```text
Python Application                     STM32F407
       |                                   |
       |------ Header + Data + CRC-8 ----->|
       |                                   |
       |                            Validate Packet
       |                                   |
       |<------------ ACK (0x00) ----------|
       |                                   |
       |                            Update LED/OLED
       |                                   |
       v                                   v
```

### Communication with an Invalid Packet

```text
Python Application                     STM32F407
       |                                   |
       |---------- Invalid Packet -------->|
       |                                   |
       |                             Packet Rejected
       |                                   |
       |<----------- NACK (0x01) ----------|
       |                                   |
       |---------- Retransmission -------->|
       |                                   |
```

### Retransmission Mechanism

| Response | Python Action |
|---|---|
| ACK | Continue normal operation |
| NACK | Retransmit packet |
| Timeout | Retransmit packet |
| Unexpected response | Retransmit packet |

The Python application waits for a response for up to one second.

If a NACK, an unexpected response, or a timeout occurs, the packet is retransmitted.

A maximum of three transmission attempts is allowed.

---

## Firmware Design

### Interrupt-Driven UART Reception

UART reception is handled using interrupts instead of continuously polling the UART peripheral.

The firmware uses the STM32 HAL interrupt-based reception function:

```c
HAL_UART_Receive_IT(&huart2, &rxByte, 1);
```

Incoming bytes are processed using a Finite State Machine (FSM).

### Finite State Machine (FSM)

```text
      +-----------------------+
      |      WAIT_HEADER      |<---------+
      +-----------+-----------+          |
                  |                      |
             Header 0xAA                 |
                  |                      |
                  v                      |
      +-----------------------+          |
      |      RECEIVE_DATA     |          |
      +-----------+-----------+          |
                  |                      |
             Data Received               |
                  |                      |
                  v                      |
      +-----------------------+          |
      |       VERIFY_CRC      |          |
      +-----------+-----------+          |
                  |                      |
                  v                      |
      +-----------------------+          |
      |   Prepare ACK/NACK    |----------+
      +-----------------------+
```

The state machine processes the packet in three main stages:

1. Wait for the packet header.
2. Receive the recognition status byte.
3. Receive and validate the CRC byte.

After packet validation, an ACK or NACK response is prepared, and the state machine returns to its initial state.

### Critical Sections

The main loop and UART interrupt callback share variables such as:

- Face recognition status
- Response flag
- Last reception timestamp

Critical sections are used to prevent inconsistent access to these shared variables between the interrupt callback and the main loop.

### Communication Timeout

If the STM32 does not receive a valid packet for five seconds, the system returns to its idle state.

Both LEDs are turned off, and the OLED displays a waiting message.

The OLED and LEDs are updated only when the recognition status changes, reducing unnecessary hardware operations.

---

## System States

| Recognition Status | Green LED | Red LED | OLED Message |
|---|---|---|---|
| Known face | ON | OFF | ACCESS GRANTED |
| Unknown face | OFF | ON | ACCESS DENIED |
| No face detected | OFF | OFF | NO FACE DETECTED |

### Access Granted

When a registered face is recognized, the green LED turns on and the OLED displays an access granted message.

<p align="center">
  <img src="docs/access_granted_oled.jpeg" width="45%" alt="Access Granted OLED">
  <img src="docs/access_granted_stm.jpeg" width="45%" alt="Green LED">
</p>

### Access Denied

When an unknown face is detected, the red LED turns on and the OLED displays an access denied message.

<p align="center">
  <img src="docs/access_denied_oled.jpeg" width="45%" alt="Access Denied OLED">
  <img src="docs/access_denied_stm.jpeg" width="45%" alt="Red LED">
</p>

### No Face Detected

When no face is detected, both LEDs remain off and the system waits for a new face.

<p align="center">
  <img src="docs/no_face_detected_oled.jpeg" width="45%" alt="No Face Detected OLED">
  <img src="docs/no_face_detected_stm.jpeg" width="45%" alt="Idle LED State">
</p>

---

## Technologies and Tools

| Category | Technologies |
|---|---|
| Programming Languages | Python, C |
| Computer Vision | OpenCV, dlib, face_recognition |
| Microcontroller | STM32F407 |
| Embedded Framework | STM32 HAL |
| Development Tools | STM32CubeIDE, STM32CubeMX, PyCharm |
| Communication | UART, I2C |
| Error Detection | CRC-8 |
| Firmware Design | Interrupts, FSM, Critical Sections |
| Version Control | Git, GitHub |

---

## Project Structure

```text
stm32-face-recognition-system/
|
+-- python/
|   +-- main.py
|   +-- requirements.txt
|
+-- stm32/
|   +-- Core/
|   |   +-- Inc/
|   |   +-- Src/
|   |   +-- Startup/
|   +-- Drivers/
|   +-- Face-Recognition-Project.ioc
|   +-- STM32CubeIDE project files
|
+-- docs/
|   +-- hardware_setup.jpeg
|   +-- waveshare_ft232rl.jpeg
|   +-- access_granted_oled.jpeg
|   +-- access_granted_stm.jpeg
|   +-- access_denied_oled.jpeg
|   +-- access_denied_stm.jpeg
|   +-- no_face_detected_oled.jpeg
|   +-- no_face_detected_stm.jpeg
|   +-- face_recognition_demo.mp4
|
+-- .gitignore
+-- README.md
```

---

## Installation and Usage

### 1. Clone the Repository

```bash
git clone https://github.com/ozlemturk/stm32-face-recognition-system.git
cd stm32-face-recognition-system
```

### 2. Install Python Dependencies

```bash
cd python
python -m pip install -r requirements.txt
```

Installing dlib on Windows may require CMake and Microsoft C++ Build Tools.

### 3. Add a Reference Image

Add your own reference face image to the `python` directory and update the image filename in `main.py` if necessary.

```python
ozlem = face_recognition.load_image_file("ozlem.jpg")
```

Personal reference images are not included in this repository for privacy reasons.

### 4. Configure the Serial Port

Update the COM port according to your USB-to-TTL converter.

```python
stm = serial.Serial("COM7", 9600, timeout=1)
```

### 5. Configure the STM32

1. Import the `stm32` directory into STM32CubeIDE.
2. Check the peripheral configuration using the `.ioc` file.
3. Connect the hardware according to the connection tables.
4. Build the firmware.
5. Flash the firmware to the STM32F407.

### 6. Run the Application

From the `python` directory, run:

```bash
python main.py
```

Press `q` to close the application.

---

## Future Improvements

- [ ] Support for multiple registered users
- [ ] EEPROM-based access event logging
- [ ] Buzzer integration
- [ ] UART packet sequence numbers
- [ ] Improved UART error recovery
- [ ] Face liveness detection
- [ ] On-device AI inference

---

## What I Learned

Through this project, I gained practical experience in integrating computer vision applications with embedded systems.

Developing a custom communication protocol helped me better understand UART communication, CRC calculations, interrupt handling, finite state machines, and communication error management.

I also gained experience in controlling external peripherals through I2C and managing hardware behavior based on real-time face recognition results.

This project represents my interest in combining artificial intelligence with embedded systems and developing applications that connect intelligent software with physical hardware.

---

## Limitations

- Face recognition is performed on the host computer rather than directly on the STM32.
- The current implementation requires a registered reference image.
- The system does not implement face liveness detection.
- The UART protocol provides error detection but does not provide encryption or authentication.
- The project is an educational prototype and is not intended for production security applications.
