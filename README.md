# AuraDck
A custom,rechargable,mech-switch portable music player which has a cool tft screen and also supports wifi music loading..

## Why i made it?
I always thought that i would be a good singer in the future. But I didn't have a device that i could listen songs from. Although i had a phone due to constant notifications and doomscrolling i couldn't focus in my work and in the music tooo.. Also if i start to listen songs through my phone from providers like YouTube, Spotify etc. the constant ads,monthly subscriptions trapped me and i was even more distracted. Then i thought it would be cool if i had a device that is only made for music. Hmmm, why don't i buy an ipod??  then i thought for a while, why don't i make it myself!!!, thats even better!!  

I was trying to make it and one day while browsing through Hack club-cont'd i found a pre made music player but not fully completed named "Walk-Mini" by "Np3 (nate)". That was a golden project for me. Then i modified it and added more things in it and started making my own project taking it as reference.

## Key Features
- Usb-c fast charging with 2 Li-Po batteries that gives you cool battery backup
- Dual Led indicators for the battery status
- Mechanical controls for the basic functions with 5 mx switches and a rotary encoder for adjusting volume and press to mute
- Supports dual audio output + auto mute(i.e when headphones are plugged in the speaker in the player auto mutes so that it doesnt sound terrible outside
- features a 2.3 in tft display with cool themes inside it, progress bar,volume info and song info too.
- features rgb visualizer with 4 ws2812b leds that match active theme and pulse according to the track sound properties
- Bluetooth, Headphone Jack, and Speaker support!
- Unlimited Song Storage!( Depends on SD size.😁)
- Wifi sync: i.e you can drag and drop any music files from you mobile/computer into the device from a webserver thats connected to esp through wifi.

## What changed from Walk-mini?
- Replaced the 4 AA batteries with 2x rechargeable Lithium-ion battery and a IP2312 charging module that supports c-c charging
- added headphone auto mute feature i.e when a headphone is connected to it then the chip detects it and turns off the built-in speaker so to maintain privacy
- added rgb Leds which matches the sound properties and flashes accordingly.
- added new mx switches rather than the boring push button switches.
- added wifi drag and drop feature for songs
- features a cool pcb with AURA word written in the top of pcb for aura farming...𐏈
  

## How to Use?

### 1. First time setup::
1. Insert the lithium ion batteries into the holder and insert in the enclosure.
2. Fully charge it until indicator turns green
3. It should start up automatically!
4. Then format a sd-card as FAT32 and copy your all music files into root folder and inset it into sd card reader in the pcb
5. Press any Mx-switch to launch the main player

### 2.Controls:
- Mx switch: use UP/DOWN/LEFT/RIGHT to highlight icons or find songs and press SELECT(middle sw) to confirm.
- Rotary encoder: Rotate clockwise/counterclockwise: adjust volume
                  Press knob: Instant mute/unmute
- Plug headphone in 3.5mm  headphone jack then inbuilt speaker stops automatically

### 3.Menus:
Main screen shows active song name,volume,elapsed time and track number with these icons:
1. Previous/restart
2. Pause/resume
3. skip/next
4. Songs list
5. Shuffle
6. settings:
  - Customize: switch between 5 color themes
  - wifi upload: connects to your local wifi network and displays local ip address from esp32. Open that url on your pc/mobile on the same network to upload new audio files directly into sd card. and press select to exit wifi mode



## How to Build
1. Buy all parts listed + pcb.
2. Print the case bottom, top, and battery cover listed in `/CAD/3d-print enclosure` in the repo (I would recommend either TPU or PLA).
3. Once the PCB arrives, solder all components onto it, following the PCB layout.
4. Connect a USB-C cable to the USB-header from your computer, and use the Arduino editor to flash the firmware onto the ESP.(make sure you install required libraries from library manager in arduino ide)
5. Dont forget to put your Wifi details in `YOUR_WIFI_NAME` and `YOUR_WIFI_PASSWORD` in the firmware.
6. Put the assembled PCB inside of the case, and make sure you connect the pins from your speaker and your batteries to the respective headers in pcb.
7. Make sure you have songs loaded into the SD Card.
8. Enjoy!!

## Photos
### PCB:
<img width="900" height="462" alt="Screenshot 2026-12-21 at 12 58 20 AM" src="https://github.com/user-attachments/assets/c11b0f92-eefb-4469-9a7f-00bf1c019b4e" />
<img width="962" height="517" alt="Screenshot 2026-12-21 at 12 58 34 AM" src="https://github.com/user-attachments/assets/f5d3592d-c9ae-4985-ba2c-78825523a056" />
<img width="655" height="350" alt="Screenshot 2026-12-21 at 12 58 47 AM" src="https://github.com/user-attachments/assets/224de33d-38df-4421-ba21-ba93711ea591" />
<img width="651" height="348" alt="Screenshot 2026-12-21 at 12 59 05 AM" src="https://github.com/user-attachments/assets/5f0cf381-9c90-4d74-b0e7-dc7273541888" />


### CAD: 
Link:  [Fusion360](https://a360.co/4B1rhYc))

Img:
<img width="442" height="649" alt="Screenshot 2026-12-21 at 1 07 15 AM" src="https://github.com/user-attachments/assets/100e5881-d62d-483d-92e7-43d5adbc4045" />
<img width="486" height="648" alt="Screenshot 2026-12-21 at 1 07 36 AM" src="https://github.com/user-attachments/assets/821feba0-7fde-4d0b-bb32-7dd7d7918730" />
<img width="436" height="638" alt="Screenshot 2026-12-21 at 1 07 54 AM" src="https://github.com/user-attachments/assets/73424409-fde7-48e9-b2c9-3a47f0b410ca" />
<img width="462" height="560" alt="Screenshot 2026-12-21 at 1 08 21 AM" src="https://github.com/user-attachments/assets/703feffa-3817-4179-8a43-387af50518ce" />





## Enjoy!

Made with love by biraj, 18, NPL

### Credits:
"Walk-Mini" by "Np3 (nate)" 
Github: [Link](https://github.com/Np3-0/walkmini)


