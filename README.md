Automated Fruit Sorting Machin

An automated post-harvest grading system built with Arduino that classifies and sorts produce in real time based on **color and ripeness**.

Manual fruit sorting by ripeness is time-consuming and inconsistent. This project uses an Arduino microcontroller and optical color sensing to detect fruit surface color, determine its ripeness stage (e.g., unripe, ripe, overripe), and automatically divert each fruit into its designated bin.

## Key Features
Color & Ripeness Detection: Reads RGB color values to accurately classify fruit ripeness stages.
Conveyor-Fed Inspection:Moves produce smoothly past the color sensor at a steady pace.
Automated Multi-Bin Sorting:Uses servo-controlled diverter gates to guide each fruit into the right collection bin without bruising.
Repeatable Grading:Eliminates human error and speeds up post-harvest sorting.

## Hardware & Tech Stack
Microcontroller:Arduino (Uno)
Sensors:Color Sensor
Actuators:Servo Motors (diverter arms) & DC Gear Motor (conveyor belt)
Programming Language:** C++ (Arduino IDE)

## How It Works
1.Feeding:Fruits are placed onto the conveyor belt and carried toward the inspection zone.
2.Color & Ripeness Analysis:When a fruit reaches the sensor, the color sensor measures its RGB frequency values and sends the data to the Arduino.
3.Classification & Sorting:The Arduino compares the RGB readings against calibrated ripeness thresholds and rotates the corresponding servo motor to guide the fruit into the matching ripeness bin.

## Future Improvements
Adding a weight sensor (load cell) for simultaneous weight-based grading.
Integrating an LCD/OLED display to show live fruit counts per ripeness category.
