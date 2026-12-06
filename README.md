<h1 align="center">🖥️ Desk Buddy</h1>

<p align="center">
  <b>A tiny ESP32 desktop robot with animated eyes, a Wi-Fi clock, server messages and a voice from its own text-to-speech server.</b>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/ESP32-E7352C?style=for-the-badge&logo=espressif&logoColor=white" />
  <img src="https://img.shields.io/badge/OLED-SH1106-333?style=for-the-badge" />
  <img src="https://img.shields.io/badge/Python-Flask-3776AB?style=for-the-badge&logo=flask&logoColor=white" />
  <img src="https://img.shields.io/badge/3D%20Printed-FF6F00?style=for-the-badge" />
</p>

<p align="center">
  <img src="images/desk-buddy.jpg" width="65%" alt="Desk Buddy" />
</p>

---

## 📖 About

Desk Buddy is a small companion that lives on your desk inside a **3D-printed shell**. An ESP32 drives a 1.3" OLED face with animated robot eyes. Touch it to switch modes: eyes, a clock synced over Wi-Fi, messages pushed from a web server, or a motion-sensing mode using a BMI160 IMU.

A companion **Python text-to-speech server** turns text into 16 kHz PCM audio that the ESP32 can stream and play, giving the robot a voice.

## ✨ Features

- 👀 **Animated robot eyes** on an SH1106 OLED (FluxGarage RoboEyes)
- 🕒 **Wi-Fi time sync** (NTP, Bangladesh time)
- 💬 **Server-pushed text messages** fetched as JSON over HTTPS
- 👆 **Touch button** to cycle display modes
- 🧭 **BMI160 motion sensing** — reacts when it is moved or tilted
- 🔊 **Flask + pyttsx3 TTS server** streams 16 kHz mono PCM audio
- 🖨️ Head and base **designed and 3D-printed** (STL + G-code included)

## 🧩 How it works

```mermaid
flowchart LR
    T[👆 Touch] --> E[ESP32]
    I[BMI160 IMU] -- I²C --> E
    E -- I²C --> O[SH1106 OLED<br/>eyes · clock · text]
    N[NTP server] -- time --> E
    W[Web API<br/>/api/settings] -- JSON text --> E
    S[Python TTS server<br/>/tts?text=...] -- 16 kHz PCM --> E
```

### Display modes

| Mode | Shows |
|:-:|---|
| 1 | Animated RoboEyes |
| 2 | Clock |
| 3 | Latest message from the server |
| 4 | Motion sensor (long press) |

## 🔧 Hardware

| Part | Notes |
|---|---|
| ESP32 dev board | Wi-Fi + I²C |
| 1.3" SH1106 OLED (128×64, I²C `0x3C`) | Face |
| BMI160 IMU (I²C `0x68`) | Motion / tilt |
| Touch sensor | GPIO 4 |
| Status LED | GPIO 2 |
| 3D-printed head + base | `3d-models/` |

## 📁 Project structure

```
desk-buddy/
├── firmware/
│   ├── desk_buddy_v2/         # ⭐ Latest: eyes + clock + server text + motion
│   ├── desk_buddy_final/      # Eyes + clock + server text
│   ├── eyes_basic/            # RoboEyes only
│   ├── server_text/           # Fetch & show text from the API
│   ├── display_server_text/   # Typewriter-style server text
│   ├── display_text/          # Simple text demo
│   └── clock_text/            # Clock + text demo
├── server/
│   ├── tts_server.py          # Flask text-to-speech server
│   └── requirements.txt
└── 3d-models/                 # STL files + gcode/
```

## 🚀 Getting started

### 1. Flash the ESP32
Install these libraries in the Arduino IDE:
`Adafruit GFX` · `Adafruit SH110X` · `ArduinoJson` · `FluxGarage RoboEyes`

Open `firmware/desk_buddy_v2/desk_buddy_v2.ino`, set your Wi-Fi:

```cpp
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
```

Select your ESP32 board and upload.

### 2. Run the TTS server
```bash
cd server
pip install -r requirements.txt
python tts_server.py          # listens on http://0.0.0.0:5000
```
Test it: `http://<your-pc-ip>:5000/tts?text=Hello` returns raw `audio/L16` PCM.

### 3. Print the body
Slice the files in `3d-models/` (or use the ready G-code in `3d-models/gcode/`).

---

<p align="center">
  Made with ❤️ by <a href="https://github.com/K-Mahabub"><b>Mahabub Alam</b></a> ·
  <a href="https://mdmahabub.com">Portfolio</a> ·
  <a href="https://www.linkedin.com/in/mdmahabub-alam">LinkedIn</a>
</p>
