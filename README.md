
# STM32 Face Recognition System

![Python](https://img.shields.io/badge/Python-3776AB?style=for-the-badge&logo=python&logoColor=white)
![C](https://img.shields.io/badge/C-A8B9CC?style=for-the-badge&logo=c&logoColor=black)
![STM32](https://img.shields.io/badge/STM32-03234B?style=for-the-badge&logo=stmicroelectronics&logoColor=white)
![OpenCV](https://img.shields.io/badge/OpenCV-5C3EE8?style=for-the-badge&logo=opencv&logoColor=white)

## About the Project

This project is a real-time face recognition-based access control prototype that combines computer vision and embedded systems.

I developed this project to explore how artificial intelligence applications can communicate with microcontrollers and interact with physical hardware.

Face recognition is performed on a computer using Python, OpenCV, and dlib. The recognition results are transmitted to an STM32F407 microcontroller through a custom UART communication protocol. Based on the received data, the STM32 controls the onboard LEDs and displays the recognition status on an SSD1306 OLED screen.

In addition to face recognition, I focused on reliable communication by implementing CRC-8 error detection, ACK/NACK responses, and a packet retransmission mechanism.

<p align="center">
  <img src="docs/hardware_setup.jpeg" width="650">
</p>

## Project Demo

[Watch the system demonstration](docs/face_recognition_demo.mp4)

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

## System Architecture

```mermaid
flowchart TD
    A[Webcam] --> B[Python / OpenCV]
    B --> C[Face Detection and Recognition]
    C --> D[UART Packet Generation]
    D --> E[Waveshare FT232RL]
    E --> F[STM32F407]
    F --> G[Packet Validation / CRC-8]
    G --> H[GPIO / LEDs]
    G --> I[I2C / SSD1306 OLED]
    G --> J[ACK / NACK]
    J --> E
    E --> D
```

The computer performs the face recognition process, while the STM32 is responsible for packet validation, communication management, and hardware control.

## Hardware Components

| Component | Description |
|---|---|
| STM32F407G Discovery | ARM Cortex-M4 microcontroller |
| Waveshare FT232RL | USB-to-TTL serial converter |
| SSD1306 OLED | 128x64 I2C display |
| Breadboard | Hardware prototyping |
| Jumper wires | Electrical connections |
| Webcam | Image acquisition |

<p align="center">
  <img src="docs/waveshare_ft232rl.jpeg" width="280">
  <br>
  <em>Waveshare FT232RL USB-to-TTL Converter</em>
</p>

## Hardware Connections

### UART — USART2

| USB-to-TTL | STM32F407 |
|---|---|
| TXD | PA3 (RX) |
| RXD | PA2 (TX) |
| GND | GND |

The USB-to-TTL converter is configured in 3.3V mode. Its VCC and 5V pins are not connected.

### I2C — SSD1306 OLED

| OLED | STM32F407 |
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

## UART Communication Protocol

Instead of sending only the recognition result as a single character, I implemented a custom packet structure to validate received data and manage communication errors.

### UART Configuration

| Parameter | Value |
|---|---|
| Interface | USART2 |
| Baud rate | 9600 |
| Data bits | 8 |
| Parity | None |
| Stop bits | 1 |
| Flow control | None |

### Packet Structure

Each packet consists of three bytes.

```
+------------+------------+------------+
|   HEADER   |    DATA    |    CRC-8   |
+------------+------------+------------+
|    0xAA    |  1 byte    |  1 byte    |
+------------+------------+------------+
```

- **Header:** Indicates the beginning of a packet.
- **Data:** Contains the face recognition result.
- **CRC-8:** Used to detect errors in the data byte.

### Recognition States

| Status | Description | Example Packet |
|---|---|---|
| `'1'` | Known face detected | `AA 31 97` |
| `'0'` | Unknown face detected | `AA 30 90` |
| `'2'` | No face detected | `AA 32 9E` |

## CRC-8 Error Detection

CRC-8 is implemented on both the Python and STM32 sides using the same calculation parameters.

| Parameter | Value |
|---|---|
| Polynomial | 0x07 |
| Initial value | 0x00 |
| CRC length | 8 bits |
| Final XOR | 0x00 |

When a packet arrives, the STM32 calculates the CRC of the received data byte and compares it with the CRC included in the packet.

If the CRC values match and the status is valid, the packet is accepted. Otherwise, it is rejected.

## ACK/NACK and Retransmission

After validating a packet, the STM32 sends a one-byte response to the Python application.

| Response | Value | Description |
|---|---|---|
| ACK | `0x00` | Packet accepted |
| NACK | `0x01` | Packet rejected |

```mermaid
sequenceDiagram
    participant PC as Python Application
    participant MCU as STM32F407

    PC->>MCU: Header + Data + CRC-8
    MCU->>MCU: Validate packet

    alt Valid packet
        MCU-->>PC: ACK (0x00)
        MCU->>MCU: Update LEDs and OLED
    else Invalid packet
        MCU-->>PC: NACK (0x01)
        PC->>MCU: Retransmit packet
    end
```

The Python application waits for a response for one second. If a NACK, an unexpected response, or a timeout occurs, the packet is retransmitted.

A maximum of three transmission attempts is allowed.

## Firmware Design

### Interrupt-Driven Reception

UART reception is handled using interrupts rather than continuously polling the UART peripheral.

A finite state machine processes incoming bytes in three stages:

```mermaid
stateDiagram-v2
    [*] --> Wait_Header
    Wait_Header --> Receive_Data: Header 0xAA
    Receive_Data --> Verify_CRC: Data received
    Verify_CRC --> Wait_Header: Prepare ACK or NACK
```

### Critical Sections

The main loop and UART interrupt callback share variables such as the recognition status, response flag, and last reception timestamp.

Critical sections are used to prevent inconsistent access to these shared variables.

### Communication Timeout

If the STM32 does not receive a valid packet for five seconds, the system returns to its idle state and turns off both LEDs.

The OLED and LEDs are updated only when the recognition status changes to avoid unnecessary display updates.

## System States

### Access Granted

When a registered face is recognized, the green LED turns on and the OLED displays an access granted message.

<p align="center">
  <img src="docs/access_granted_oled.jpeg" width="45%">
  <img src="docs/access_granted_stm.jpeg" width="45%">
</p>

### Access Denied

When an unknown face is detected, the red LED turns on and the OLED displays an access denied message.

<p align="center">
  <img src="docs/access_denied_oled.jpeg" width="45%">
  <img src="docs/access_denied_stm.jpeg" width="45%">
</p>

### No Face Detected

When no face is detected, both LEDs remain off and the OLED displays a waiting message.

<p align="center">
  <img src="docs/no_face_detected_oled.jpeg" width="45%">
  <img src="docs/no_face_detected_stm.jpeg" width="45%">
</p>

## Project Structure

```
stm32-face-recognition-system/
├── python/
│   ├── main.py
│   └── requirements.txt
│
├── stm32/
│   ├── Core/
│   │   ├── Inc/
│   │   ├── Src/
│   │   └── Startup/
│   ├── Drivers/
│   ├── Face-Recognition-Project.ioc
│   └── STM32CubeIDE project files
│
├── docs/
│   ├── hardware_setup.jpeg
│   ├── waveshare_ft232rl.jpeg
│   ├── access_granted_oled.jpeg
│   ├── access_granted_stm.jpeg
│   ├── access_denied_oled.jpeg
│   ├── access_denied_stm.jpeg
│   ├── no_face_detected_oled.jpeg
│   ├── no_face_detected_stm.jpeg
│   └── face_recognition_demo.mp4
│
├── .gitignore
└── README.md
```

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

Add your own reference image to the `python` directory and update the image filename in `main.py`.

```python
ozlem = face_recognition.load_image_file("ozlem.jpg")
```

Personal reference images are not included in this repository for privacy reasons.

### 4. Configure the Serial Port

Change the COM port according to your USB-to-TTL converter.

```python
stm = serial.Serial("COM7", 9600, timeout=1)
```

### 5. Configure the STM32

- Import the `stm32` directory into STM32CubeIDE.
- Check the peripheral configuration using the `.ioc` file.
- Connect the hardware according to the connection tables.
- Build and flash the firmware.

### 6. Run the Application

From the `python` directory:

```bash
python main.py
```

Press `q` to close the application.

## Future Improvements

- Support for multiple registered users
- EEPROM-based access event logging
- Buzzer integration
- UART packet sequence numbers
- Improved UART error recovery
- Face liveness detection
- On-device AI inference

## What I Learned

Through this project, I gained hands-on experience in integrating computer vision with embedded software.

Developing the communication protocol helped me better understand UART, CRC calculations, interrupt handling, finite state machines, and communication error management.

This project also allowed me to explore my interest in combining artificial intelligence with embedded systems and hardware-level software development.

---

*This project was developed for educational purposes. It is a prototype and is not intended for production security applications.*
