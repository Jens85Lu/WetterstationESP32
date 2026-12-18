# ESP32 Weather Station

An ESP32-based weather station for measuring, displaying and storing local weather data. The firmware combines environmental sensors, an OLED user interface, SD-card logging and network interfaces for accessing current and historical measurements.

The project also provides the data source for two independent gateway systems: a C++ application communicating via MQTT and a Node-RED system using HTTP requests.

## Features

- **Environmental measurements**
  - Air temperature and relative humidity using a DHT22
  - Atmospheric pressure using a BMP280
- **Local display**
  - SH1106 OLED display (128 × 64 pixels)
  - Multiple views for current measurements and historical data
  - Graphical presentation of measurement history
  - Display of 12h window with 1h ticks
- **Data acquisition and processing**
  - Periodic sensor sampling
  - Averaging of measured values
  - Calculation and presentation of minimum and maximum values
  - Weather trend information
- **Local data storage**
  - CSV logging to an SD card
  - Daily data files organized in a year/month directory structure
- **Network connectivity**
  - Wi-Fi connection management
  - NTP time synchronization
  - MQTT communication
  - HTTP server for historical data requests
- **Device interaction**
  - Push-button operation
  - Status LED
  - Over-the-air (OTA) firmware updates

## Hardware

| Component | Function | Interface |
|---|---|---|
| ESP32 development board | Main controller | — |
| DHT22 | Air temperature and humidity | Digital |
| BMP280 | Atmospheric pressure | I²C |
| SH1106 OLED | Local display | I²C |
| MicroSD card module | Measurement storage | SPI |
| Push button | User interaction | Digital |
| Status LED | Device status | Digital |

The BMP280 and OLED share the I²C bus.

### Pin assignment

| Component | ESP32 pin |
|---|---:|
| DHT22 | GPIO 4 |
| I²C SDA | GPIO 21 |
| I²C SCL | GPIO 22 |
| SD card CS | GPIO 5 |
| Push button | GPIO 17 |
| Status LED | GPIO 2 |

## Firmware architecture

The firmware is written in C++ using the Arduino framework and is organized into separate modules. This keeps hardware access, data processing, communication and user-interface logic largely independent.

| Module | Responsibility |
|---|---|
| `main.cpp` | System initialization and main application |
| `sensors.cpp` | Coordination of sensor measurements |
| `dht_sensor.cpp` | DHT22 sensor interface |
| `bmp280.cpp` | BMP280 sensor interface and pressure processing |
| `averaging.cpp` | Measurement averaging and derived values |
| `scheduler.cpp` | Coordination of periodic tasks |
| `app_data.cpp` | Central application data |
| `display.cpp` | OLED initialization and display handling |
| `weather_ui.cpp` | Weather information and graphical presentation |
| `ui_manager.cpp` | Display pages and user interaction |
| `button.cpp` | Button input handling |
| `led.cpp` | Status LED |
| `sd_manager.cpp` | SD-card access and data logging |
| `mqtt.cpp` | MQTT communication |
| `wifi_manager.cpp` | Wi-Fi connection management |
| `time_manager.cpp` | Time synchronization and timestamps |

## Measurement processing and data storage

Sensor measurements are acquired periodically and processed before being presented or stored.

Averaging reduces short-term fluctuations in the raw sensor readings. The resulting values are used by the display, historical graphs and data logging.

Measurements are stored as CSV files on the SD card. The storage structure is organized by year and month, with a separate file for each day:

```text
/weather/
└── YYYY/
    └── MM/
        ├── weather_YYYY-MM-DD.csv
        ├── weather_YYYY-MM-DD.csv
        └── ...
```

This daily file structure also supports historical data requests over longer time ranges. The gateways divide synchronization requests into individual daily intervals, allowing the ESP32 to serve the corresponding files separately.

## Communication interfaces

The weather station provides two network interfaces for external systems.

### MQTT

MQTT is used for communication with the C++ weather gateway.

The firmware publishes current weather information and device status. Historical data can be requested by a gateway and transferred via MQTT.

Relevant topics include:

| Topic | Purpose |
|---|---|
| `weather/status` | Device status |
| `weather/live` | Current measurements |
| `weather/history/request` | Request historical measurements |
| `weather/history/data` | Transfer historical measurements |

The MQTT broker is configured separately from the firmware source code.

### HTTP

The ESP32 also runs an HTTP server that provides access to historical measurements.

This interface is used by the Node-RED gateway. It allows the gateway to request data for specific time intervals without relying on MQTT.

The HTTP and MQTT interfaces operate independently.

## Gateway integration

The ESP32 is the central measurement and storage device. Two independent gateway systems access its historical data, each using its own synchronization logic and maintaining a separate database.

```mermaid
flowchart TB
    ESP["ESP32 Weather Station"]
    SD[("SD Card: Daily CSV files")]
    MQTT["MQTT Interface"]
    HTTP["HTTP Interface"]

    ESP --- SD
    ESP --- MQTT
    ESP --- HTTP

    MQTT --> CG["C++ Weather Gateway"]
    CG --> DB1[("SQLite Database")]
    DB1 --> API["FastAPI"]
    API --> WEB["Web Dashboard (HTML, CSS, JavaScript, Chart.js)"]

    HTTP --> NR["Node-RED Gateway"]
    NR --> DB2[("SQLite Database")]
    DB2 --> DASH["Node-RED Dashboard"]
```

### C++ gateway

The C++ gateway communicates with the ESP32 via MQTT.

It synchronizes historical measurements with its own SQLite database. Its synchronization logic identifies missing time ranges, splits them at day boundaries and requests the corresponding daily data from the ESP32.

The stored data is made available through a FastAPI backend and a web dashboard built with HTML, CSS, JavaScript and Chart.js.

### Node-RED gateway

The Node-RED system uses the ESP32 HTTP interface.

It independently determines which historical intervals need to be synchronized and divides requests into daily intervals. The retrieved data is stored in its own SQLite database and presented through a Node-RED dashboard, including charts for mobile access.

Both gateways operate in parallel and maintain separate databases. They do not depend on each other.

## Project images

### Weather station

<img src="docs/MainDisplay.jpg" alt="Weather Station" width="500">

### Display views

| Temperature | Humidity | Pressure |
|---|---|---|
| ![Temperature](docs/Temperature.jpg) | ![Humidity](docs/Humidity.jpg) | ![Pressure](docs/Pressure.jpg) |

### iPhone Dashboard

<p align="center">
  <img src="docs/NodeRED_dashboard_iphone1.jpg" width="250" alt="Dashboard view 1">
  <img src="docs/NodeRED_dashboard_iphone2.jpg" width="250" alt="Dashboard view 2">
</p>

## Software and development environment

- C++
- ESP32
- Arduino framework
- PlatformIO
- Visual Studio Code
- MQTT
- HTTP
- SD-card CSV storage

## Installation and setup

### Requirements

- Visual Studio Code
- PlatformIO IDE extension
- ESP32 development board
- Required sensors and display
- MicroSD card module

### Configuration

1. Clone the repository.
2. Open the project in Visual Studio Code with PlatformIO installed.
3. Create the local configuration file based on `include/secrets_example.h`.
4. Enter the Wi-Fi credentials and network configuration required by the installation.
5. Configure the MQTT broker connection.
6. Connect the hardware according to the pin assignment.
7. Build and upload the firmware using PlatformIO.

**Note:** Network credentials and other private configuration values should remain local and must not be committed to the repository.

## Future development

The project is under continuous development. Further sensor integration and improvements to measurement processing and data presentation are planned.
