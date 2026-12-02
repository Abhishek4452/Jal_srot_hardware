# JALSROT – Solar-Powered Smart Water Resource Monitoring System

<p align="center">
  <strong>Technology for Sustainable Water Management and Rural Development</strong>
</p>

<p align="center">
  An IoT-based water monitoring solution designed to improve water-resource management through real-time monitoring, solar-powered operation, and remote data communication.
</p>

<p align="center">
  <a href="https://jalsrotuk.in">🌐 Project Website</a>
</p>

---

## 🌱 About the Project

**JALSROT** is a technology-driven initiative focused on improving water-resource management in rural and remote communities.

Water resources such as natural springs, storage tanks, and community water distribution systems play an essential role in rural livelihoods. However, the availability, consumption, and condition of these resources are often monitored manually, making it difficult to identify changes in water availability, detect abnormal flow patterns, and make informed decisions.

JALSROT aims to address these challenges by developing a **solar-powered, IoT-enabled water and data monitoring system**.

The system integrates embedded electronics, multiple sensors, wireless communication, and renewable energy to collect water-related parameters and transmit the acquired information to a remote monitoring platform.

Our broader vision is to make water-resource monitoring more accessible, reliable, and data-driven, particularly in rural areas where conventional monitoring infrastructure may be limited.

## 🎯 Problem Statement

Rural communities frequently depend on natural springs, community water tanks, and other local water sources for their daily requirements.

Some of the major challenges include:

- Lack of continuous monitoring of water availability.
- Difficulty in measuring the actual water flow from natural sources.
- Limited information about water consumption and storage.
- Delayed identification of abnormal water-level variations.
- Dependence on manual inspection and record keeping.
- Limited access to monitoring infrastructure in remote locations.

Without reliable monitoring data, it becomes difficult to understand seasonal variations, identify potential water shortages, and plan the sustainable utilization of available resources.

## 💡 Our Proposed Solution

JALSROT proposes an autonomous monitoring unit that can be installed near a water source or storage tank.

The system uses sensors to collect information about water level, water flow, and temperature. An ESP32-based controller processes the sensor readings and communicates with a cellular module to transmit data to a remote platform.

A solar-powered energy subsystem supports operation in locations where a continuous electrical supply may not be available.

### Key Objectives

- Monitor water availability and storage levels.
- Measure water flow and understand water consumption patterns.
- Collect environmental and water-temperature information.
- Transmit monitoring data to a remote platform.
- Reduce dependency on manual monitoring.
- Support informed water-resource management in rural communities.

---

## 🏗️ Hardware Architecture

The hardware is divided into four major subsystems.

### 1. Solar Power Subsystem

The monitoring unit is designed to operate using renewable solar energy.

The power subsystem consists of:

- 12V / 10W Solar Panel
- Solar Charge Controller
- Rechargeable Lithium-ion Battery Pack
- Battery Management System (BMS)

The solar panel generates electrical energy, which is regulated by the solar charge controller and used to charge the battery.

The battery provides energy to the monitoring electronics when sufficient sunlight is unavailable.

This arrangement is intended to support autonomous operation in remote locations.

### 2. Sensors and Data Acquisition

The system uses multiple sensors to collect water-related information.

| Component | Purpose |
|---|---|
| JSN-SR04T | Non-contact water-level measurement |
| YFDN50 (G2) | Water-flow measurement |
| DS18B20 | Water-temperature measurement |

**Water-Level Monitoring – JSN-SR04T**

The waterproof ultrasonic sensor measures the distance between the sensor and the water surface.

By knowing the total height of the tank, the controller can calculate the approximate water level.

Water Level = Tank Height − Measured Distance

**Water-Flow Monitoring – YFDN50 (G2)**

The Hall-effect-based flow sensor generates electrical pulses as water passes through its internal rotor.

The ESP32 counts these pulses to estimate the flow rate and accumulated water consumption.

This information can help identify variations in water supply and usage.

**Water-Temperature Monitoring – DS18B20**

The DS18B20 digital temperature sensor measures water temperature.

Temperature information can help observe seasonal variations and support applications such as fish farming and water-resource management.

### 3. Processing and Communication

**ESP32 Microcontroller**

The ESP32 acts as the central processing unit of the monitoring system.

Its responsibilities include:

- Acquiring sensor readings.
- Processing ultrasonic trigger and echo signals.
- Counting flow-sensor pulses.
- Reading water-temperature data.
- Managing communication with the cellular module.
- Controlling the system's power-saving operations.

The system is designed around periodic monitoring and deep-sleep operation to reduce energy consumption.

**A7670C – 4G LTE Communication Module**

The A7670C provides cellular connectivity for remote data transmission.

The ESP32 communicates with the module through UART using AT commands.

The cellular module enables the monitoring unit to transmit collected information without depending on a nearby Wi-Fi network.

This is particularly useful for remote water sources where conventional internet infrastructure may not be available.

### 4. Power Regulation and Distribution

A DC-DC buck converter regulates the battery voltage to provide suitable power to the electronic subsystems.

The selected XL4015 5A buck converter is intended to provide a regulated supply for the monitoring electronics.

The cellular modem requires a dedicated, stable supply capable of handling short-duration current peaks during network transmission.

Proper voltage regulation, grounding, and power distribution are essential for reliable operation.

---

## 🔌 Hardware Block Diagram

The following diagram illustrates the proposed system architecture.

```text
                 SOLAR POWER SUBSYSTEM
                         |
                    Solar Panel
                         |
                Solar Charge Controller
                         |
                  Battery + BMS
                         |
                         v
                POWER REGULATION
                         |
              DC-DC Buck Converter
                         |
              +----------+----------+
              |                     |
              v                     v
          ESP32 MCU              A7670C
              |                  4G LTE
              |                     |
      +-------+-------+             |
      |       |       |             |
      v       v       v             |
   Ultrasonic Flow  DS18B20         |
   Sensor    Sensor  Temperature    |
      |       |       |             |
      +-------+-------+             |
              |                     |
        Data Processing              |
              |                     |
              +---------------------+
                         |
                         v
                 Remote Data Platform
                         |
                         v
                  Water Monitoring
                    & Analytics
```

---

## 📦 Finalized Hardware Components

The following components were selected after comparing their technical specifications, cost, power requirements, and suitability for the proposed application.

| Component | Selected Hardware |
|---|---|
| Main Controller | ESP32-S3 |
| Water-Level Sensor | JSN-SR04T |
| Water-Flow Sensor | YFDN50 (G2) |
| Temperature Sensor | DS18B20 |
| Cellular Module | A7670C 4G LTE Cat-1 |
| Voltage Regulator | XL4015 5A Buck Converter |
| Display | 0.96-inch OLED (SSD1306) |
| Solar Panel | 12V / 10W |
| Battery | Rechargeable Lithium-ion battery pack |
| Battery Protection | Integrated BMS |
| Solar Charging | CN3791 / PWM charge controller |

### Estimated Hardware Cost

The finalized hardware comparison report estimates the cost of the seven primary electronic components as follows:

| Component | Estimated Cost |
|---|---:|
| JSN-SR04T | ₹400 |
| YFDN50 (G2) | ₹2,019 |
| DS18B20 | ₹149 |
| ESP32-S3 | ₹854 |
| OLED Display | ₹200 |
| A7670C | ₹2,300 |
| XL4015 | ₹235 |
| **Total** | **₹6,157** |

*Note: This is the estimated subtotal from the hardware comparison report, not the complete installation cost. Solar panel, battery, charge controller, enclosure, wiring, and other installation materials are not included.*

---

## 🌍 Applications in Rural Development

JALSROT is not limited to monitoring water tanks. Its broader objective is to support the effective utilization and management of rural water resources.

Potential applications include:

**1. Natural Spring Monitoring**

Monitor the discharge rate of natural springs and observe seasonal variations in water availability.

**2. Community Water Storage**

Monitor water levels in community storage tanks and help identify overflow or unexpected water-level drops.

**3. Agricultural Water Management**

Collect flow information to better understand water distribution and support irrigation planning.

**4. Fish Farming**

Monitor water temperature and storage conditions to support aquaculture activities.

**5. Rural Water Infrastructure**

Provide monitoring information for community water points and other decentralized water-supply systems.

**6. Data-Driven Decision Making**

Historical monitoring data can help communities understand water availability trends and plan resource utilization more effectively.

---

## ⚙️ Working Principle

The proposed monitoring system follows this sequence:

1. The solar panel generates electrical energy.
2. The charge controller manages battery charging.
3. The battery supplies energy to the monitoring unit.
4. The sensors collect water-level, flow-rate, and temperature readings.
5. The ESP32 processes the collected sensor information.
6. The A7670C cellular module establishes network communication.
7. The collected information is transmitted to the remote monitoring platform.
8. The information can be used for monitoring, visualization, and further analysis.

The system is designed to use periodic data acquisition and low-power operating modes to improve energy efficiency.

---

## 🚀 Future Development

JALSROT is envisioned as an expandable platform for smart water-resource management.

Some planned improvements include:

- Integration of additional water-quality sensors such as pH and turbidity sensors.
- Historical data storage and visualization.
- Automated alerts for abnormal water-level variations.
- Water-source health and seasonal trend analysis.
- Improved power management and battery-life optimization.
- GPS-based identification and mapping of water sources.
- Expansion to multiple monitoring locations.
- Data analytics for supporting rural water-resource planning.

---

## 🤝 Social Impact

We believe that technology should solve real-world problems and contribute to sustainable development.

JALSROT aims to bridge the gap between rural water infrastructure and modern monitoring technology.

By combining embedded systems, IoT, renewable energy, and data analytics, the project seeks to support:

- Better awareness of local water availability.
- More efficient utilization of water resources.
- Early identification of abnormal water-system behaviour.
- Improved planning for agricultural and community water needs.
- Sustainable rural development through accessible technology.

**Our vision is simple: Make water resources measurable, accessible, and manageable through technology.**

---

## 🛠️ Project Status

**Current Focus:** Hardware Development and System Integration.

The project is under development, with work focused on hardware selection, sensor integration, power management, embedded programming, and cellular communication.

Further development will focus on reliable field deployment and integration with the remote monitoring platform.

## 🌐 Project Website

Visit our website:

**https://jalsrotuk.in**

---

## 👨‍💻 Contribution

We welcome collaboration, technical suggestions, and contributions that can help improve the project.

If you are interested in embedded systems, IoT, water-resource management, renewable energy, or rural development, your contribution can help us improve this initiative.

---

<p align="center">
  <strong>JALSROT – Engineering Technology for Better Water Management.</strong>
</p>
