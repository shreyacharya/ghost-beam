# ghost-beam

A camera-free doorway sensor. Two ESP32 boards sit on either side of a doorway and exchange Wi-Fi packets. A person walking through changes the radio channel between them; the receiving board reads the change from Wi-Fi Channel State Information (CSI), flashes an LED and, when armed, sends a phone notification.

Written in Rust (`std` on ESP-IDF) as a learning project. Work in progress.
