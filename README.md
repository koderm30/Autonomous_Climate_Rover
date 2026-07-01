# Autonomous Sensing Rover

> A 4-wheel drive autonomous robot built on Arduino Uno that navigates
> independently while monitoring environmental conditions in real time.

---

##  Features

-  Autonomous obstacle avoidance using ultrasonic sensor + servo scanning
-  Live OLED display — status, distance, temperature, humidity, air quality
-  Non-blocking state machine for smooth simultaneous navigation and sensing
-  Separate power domains for stable operation under motor load

---

##  Hardware

| Component | Details |
|---|---|
| Microcontroller | Arduino Uno |
| Motor Driver | L298N |
| Motors | 4x DC motors (4WD chassis) |
| Distance Sensor | HC-SR04 ultrasonic |
| Servo | SG90 (sensor scanning) |
| Display | 0.96" OLED I2C (SSD1306) |
| Temperature/Humidity | DHT22 |
| Air Quality | MQ-135 |
| Motor Power | 2x LiPo (series) |
| Logic Power | 9V battery |
| Servo Power | 4x AA pack |

---
##  How It Works

On power-on the rover drives forward until the ultrasonic sensor detects
an obstacle within 25cm. It then stops, reverses slightly, and sweeps the
servo left, front, and right to measure clearance in each direction.
It turns toward whichever direction has the most space and continues forward.
This loop runs continuously with no human input required.

---
##  Known Limitations

- No memory of visited areas — can loop in symmetrical spaces
- Weight of three battery packs limits motor performance on inclines
- MQ-135 requires a warm-up period on first power-on for accurate readings
