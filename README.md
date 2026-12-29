# SmartCar: WiFi app + NRF remote
1. Arduino IDE: install ESP32 and ESP8266 board packages, and libraries RF24, WebSockets (Markus Sattler), ArduinoJson.
2. Upload car/car.ino (LOLIN D1 mini), camera/camera.ino (AI Thinker ESP32-CAM), remote/remote.ino (ESP32 Dev Module).
3. Join WiFi "SmartCar" (password 12345678) and open http://192.168.4.1
GitHub: create a new repository, choose "Add file > Upload files", drop these folders in.
App code: index.html. The camera serves the same code from camera/app.h, so change both together. GitHub Pages can show index.html as a demo only; to drive, open http://192.168.4.1
