A simple project to create a usable wireless microphone.<br>
It is intended for home use, using WiFi to provide a strong reliable range of 335ft/100m.<br>
The 44.1kHz 16 bit audio is recorded to a WAV file on the receiving PC.
<br>
<br>
The working system in development uses an ESP32-CAM, INMP441 microphone and a Linux PC. <br>
Range without packet loss is approximately 335ft/100m line of sight to a router inside the house. <BR>
The mic is suitable for around the house and recordings made outside around the house.<br>
The aim, has been to reduce the footprint and increase the functionality of the original working system that used an ESP32 Audio Kit v2.2. <br>
Next is to incorporate a SSD1306 screen for displaying WiFi strength and other data. <br>
A repurposed ESP32-CAM has brought down the final microcontroller size. <br>
<br>
<br>
Several factors may determine successful running of the project at this stage:<br>
Python3 has been used, which entails you have an up to date Python environment. <br>
You may have to run the receiving code in a virtual environment - which is outside of the scope of this Github repository. Basically, online help will certainly allow the copy and paste of the few commands to get the Python code to run. That situation should resolve issues away from Linux, for Windows and Mac PC's. 
<br>
<br>
<br>
The .ino file should be uploaded to your ESP32
<br>
The descriptively matching .py should be run from the terminal, inside the directory where that file is located.
<br>
<br>
<br>
Specs are - <br>
Quality: 44.1kHz, 16 bit transmission and reception <br>
WAV audio recording on the receiving PC <br>
Range: Approx 335ft/100m (largely dependent on Wifi router power, location, local conditions) <br>
Packet loss: None to very low within the expected WiFi range <br>

