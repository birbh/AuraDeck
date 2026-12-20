#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <FastLED.h>
#include "Audio.h"

// Shared SPI & TFT pins (AuraDeck PCB)
#define SPI_MOSI 23
#define SPI_MISO 19
#define SPI_SCK  18
#define TFT_CS   15
#define TFT_DC   2
#define TFT_RST  4
#define SD_CS    5

// I2S Audio pins (PCM5102A + MAX98357A)
#define I2S_BCLK 26
#define I2S_LRC  25
#define I2S_DOUT 22

// 5x MX Switches (order matches original buttons 3..7)
#define BTN_SELECT 35   // SW2 (external 10k pull-up)
#define BTN_RIGHT  27   // SW3
#define BTN_LEFT   14   // SW4
#define BTN_DOWN   13   // SW6
#define BTN_UP     21   // SW5
const int BTN_PINS[5] = {BTN_SELECT, BTN_RIGHT, BTN_LEFT, BTN_DOWN, BTN_UP};

// EC11 Rotary Encoder (SW7)
#define ENC_A  36       // external 10k pull-up + 10nF
#define ENC_B  39       // external 10k pull-up + 10nF
#define ENC_SW 16       // external 10k pull-up

// 4x WS2812B RGB LEDs
#define LED_PIN  17
#define NUM_LEDS 4

// Wi-Fi credentials for upload mode
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

struct Color {
  int r;
  int g;
  int b;
};

// basic state controllers
int theme = 0;
int inApp = 0; // 0=Start, 1=Main, 2=Settings, 3=Customize, 4=Songs, 5=Wi-Fi
bool isPlaying = true;
bool isShuffle = false;
bool isMuted = false;
int volume = 12; // 0 - 21
int prevVolume = 12;
bool sdReady = false;
bool wifiActive = false;

// playlist
#define MAX_SONGS 100
String songList[MAX_SONGS];
int songCount = 0;
int currentSongIdx = 0;
int songScrollOffset = 0;

// encoder & debounce
volatile int encDelta = 0;
int lastEncState = 0;
unsigned long lastBtnTime = 0;
unsigned long lastUiUpdate = 0;
File uploadFile;

// holds RGB for available themes
Color availableThemes[5][4] = {
  {{40, 40, 40}, {24, 24, 24}, {64, 64, 64}, {255, 255, 255}},
  {{248, 249, 250}, {173, 181, 189}, {222, 226, 230}, {0, 0, 0}},
  {{189, 224, 254}, {205, 180, 219}, {162, 210, 255}, {255, 255, 255}},
  {{58, 90, 64}, {52, 78, 65}, {88, 129, 87}, {218, 215, 205}},
  {{197, 55, 204}, {255, 69, 69}, {170, 42, 170}, {255, 219, 131}}
};

#define BG display.color565(availableThemes[theme][0].r, availableThemes[theme][0].g, availableThemes[theme][0].b)
#define ACCENT_ONE display.color565(availableThemes[theme][1].r, availableThemes[theme][1].g, availableThemes[theme][1].b)
#define ACCENT_TWO display.color565(availableThemes[theme][2].r, availableThemes[theme][2].g, availableThemes[theme][2].b)
#define HIGHLIGHT display.color565(availableThemes[theme][3].r, availableThemes[theme][3].g, availableThemes[theme][3].b)

Adafruit_ILI9341 display = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);
Audio audio;
WebServer server(80);
CRGB leds[NUM_LEDS];

// menu states
int menuPos[2] = {0, 0};
int menuLimits[6][2] = {{0, 0}, {2, 1}, {0, 2}, {1, 3}, {0, 0}, {0, 0}};
int mainMenuIconPos[6][2] = {{40, 100}, {130, 100}, {210, 100}, {40, 180}, {130, 180}, {210, 180}};
int settingsIconPos[3][2] = {{15, 15}, {24, 70}, {24, 130}};
int customizeIconPos[7][2] = {{15, 15}, {24, 53}, {176, 53}, {24, 108}, {176, 108}, {24, 163}, {176, 163}};

void IRAM_ATTR handleEncoderISR() {
  int encoded = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  int sum = (lastEncState << 2) | encoded;
  if (sum == 0b1101 || sum == 0b0100 || sum == 0b0010 || sum == 0b1011) encDelta++;
  if (sum == 0b1110 || sum == 0b0111 || sum == 0b0001 || sum == 0b1000) encDelta--;
  lastEncState = encoded;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(BTN_SELECT, INPUT);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_UP, INPUT_PULLUP);

  pinMode(ENC_A, INPUT);
  pinMode(ENC_B, INPUT);
  pinMode(ENC_SW, INPUT);
  attachInterrupt(digitalPinToInterrupt(ENC_A), handleEncoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_B), handleEncoderISR, CHANGE);

  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(80);
  updateLEDs();

  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);

  display.begin();
  delay(300);
  display.fillScreen(BG);
  display.setFont(&FreeSansBold12pt7b);
  display.setRotation(1);

  sdReady = SD.begin(SD_CS, SPI);
  if (sdReady) scanSongs();

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(volume);

  showStartMenu();

  while (!isButtonPressed()) {
    delay(20);
  }
  delay(200);

  inApp = 1;
  showMainMenu();
  if (sdReady && songCount > 0) playSong(0);
}

void loop() {
  audio.loop();
  if (wifiActive) server.handleClient();

  // EC11 rotary encoder volume control
  if (encDelta != 0) {
    noInterrupts();
    int delta = encDelta;
    encDelta = 0;
    interrupts();
    volume = constrain(volume + (delta > 0 ? 1 : -1), 0, 21);
    isMuted = (volume == 0);
    audio.setVolume(volume);
    if (inApp == 1) updateHeaderStatus();
  }

  // EC11 push switch = mute/unmute
  if (digitalRead(ENC_SW) == LOW && millis() - lastBtnTime > 220) {
    lastBtnTime = millis();
    isMuted = !isMuted;
    if (isMuted) {
      prevVolume = volume;
      audio.setVolume(0);
    } else {
      volume = prevVolume;
      audio.setVolume(volume);
    }
    if (inApp == 1) updateHeaderStatus();
  }

  // MX switches
  if (isButtonPressed() && millis() - lastBtnTime > 180) {
    lastBtnTime = millis();
    int oldPos = getMenuIndex();
    int buttonClicked = determineButtonPressed();
    if (buttonClicked == BTN_SELECT) {
      showCorrectMenu();
      return;
    }
    moveMenuPos(buttonClicked);
    if (inApp == 4) {
      drawSongsList();
    } else if (inApp == 1 || inApp == 2 || inApp == 3) {
      int newPos = getMenuIndex(); // recall so it updates to the new pos
      drawIcon(oldPos, false);
      drawIcon(newPos, true);
    }
  }

  if (inApp == 1 && millis() - lastUiUpdate > 500) {
    lastUiUpdate = millis();
    updateHeaderStatus();
  }
  updateLEDs();
}

void showStartMenu() {
  clear();
  display.setCursor(20, 75);
  display.setTextColor(HIGHLIGHT);
  display.setTextSize(2);
  display.println("AuraDeck");
  display.setTextSize(1);
  display.setCursor(20, 150);
  display.println("Press button to begin");
  delay(100);
}

void showMainMenu() {
  clear();
  resetPos();

  display.fillRect(0, 0, 320, 90, ACCENT_ONE);
  display.setCursor(8, 28);
  display.setTextColor(HIGHLIGHT);
  display.setTextSize(1);
  if (!sdReady) {
    display.println("No SD Card");
  } else if (songCount == 0) {
    display.println("No MP3s Found");
  } else {
    display.println(prettySongName(songList[currentSongIdx]));
  }

  display.setCursor(8, 55);
  display.println(sdReady && songCount > 0 ? "Track " + String(currentSongIdx + 1) + "/" + String(songCount) : "Settings > Wi-Fi");

  updateHeaderStatus();

  for (int i = 0; i < 6; i++) {
    drawIcon(i, i == 0);
  }
}

void updateHeaderStatus() {
  uint32_t sec = audio.getAudioCurrentTime();
  uint32_t dur = audio.getAudioFileDuration();
  char timeBuf[12];
  snprintf(timeBuf, sizeof(timeBuf), "%lu:%02lu", sec / 60, sec % 60);

  display.fillRect(195, 36, 120, 26, ACCENT_ONE);
  display.setCursor(200, 56);
  display.setTextColor(HIGHLIGHT);
  display.setTextSize(1);
  display.print(timeBuf);

  display.fillRect(250, 8, 65, 24, ACCENT_ONE);
  display.setCursor(252, 26);
  display.print(isMuted ? "MUTE" : "V" + String(volume));

  // progress bar
  int fillW = 0;
  if (dur > 0) fillW = map(constrain(sec, 0, dur), 0, dur, 0, 200);
  display.fillRect(60, 80, 200, 5, ACCENT_TWO);
  display.fillRect(60, 80, fillW, 5, HIGHLIGHT);
  display.fillCircle(60 + fillW, 82, 6, HIGHLIGHT);
}

void showSettings() {
  clear();
  resetPos();

  display.setTextSize(2);
  display.setCursor(80, 45);
  display.setTextColor(HIGHLIGHT);
  display.println("Settings");
  display.setTextSize(1);

  for (int i = 0; i < 3; i++) {
    drawIcon(i, i == 0);
  }
}

void showCustomizeMenu() {
  clear();
  resetPos();

  display.setTextSize(1);
  display.setCursor(100, 35);
  display.setTextColor(HIGHLIGHT);
  display.println("Customize");
  for (int i = 0; i < 7; i++) {
    drawIcon(i, i == 0);
  }
}

void showSongsMenu() {
  clear();
  resetPos();
  menuLimits[4][0] = 0;
  menuLimits[4][1] = songCount;
  display.setTextSize(1);
  display.setCursor(80, 35);
  display.setTextColor(HIGHLIGHT);
  display.println("Songs (" + String(songCount) + ")");
  drawSongsList();
}

void drawSongsList() {
  uint16_t bBg = (menuPos[1] == 0) ? HIGHLIGHT : ACCENT_TWO;
  uint16_t bFg = (menuPos[1] == 0) ? ACCENT_TWO : HIGHLIGHT;
  display.fillRoundRect(10, 10, 30, 30, 3, bBg);
  display.fillTriangle(35, 15, 35, 35, 15, 25, bFg);

  int visible = 4;
  int sel = menuPos[1] - 1;
  if (sel >= 0) {
    if (sel < songScrollOffset) songScrollOffset = sel;
    if (sel >= songScrollOffset + visible) songScrollOffset = sel - visible + 1;
  }

  for (int row = 0; row < visible; row++) {
    int y = 55 + (row * 44);
    int idx = songScrollOffset + row;
    if (idx >= songCount) {
      display.fillRect(15, y, 290, 36, BG);
      continue;
    }
    bool selected = (menuPos[1] == idx + 1);
    display.fillRoundRect(15, y, 290, 36, 3, selected ? HIGHLIGHT : ACCENT_TWO);
    display.setTextColor(selected ? ACCENT_TWO : HIGHLIGHT);
    display.setCursor(25, y + 25);
    display.println(prettySongName(songList[idx]));
  }
}

void showWiFiMenu() {
  clear();
  resetPos();
  display.setTextSize(1);
  display.setTextColor(HIGHLIGHT);
  display.setCursor(15, 60);
  display.println("Connecting Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
    delay(300);
  }

  clear();
  display.fillRoundRect(10, 10, 30, 30, 3, HIGHLIGHT);
  display.fillTriangle(35, 15, 35, 35, 15, 25, ACCENT_TWO);

  display.setTextColor(HIGHLIGHT);
  if (WiFi.status() == WL_CONNECTED) {
    wifiActive = true;
    setupWebServer();
    display.setCursor(15, 85);
    display.println("Upload Ready:");
    display.setCursor(15, 125);
    display.println("http://" + WiFi.localIP().toString());
    display.setCursor(15, 175);
    display.println("Press SELECT to exit");
  } else {
    wifiActive = false;
    display.setCursor(15, 100);
    display.println("Wi-Fi Failed");
    display.setCursor(15, 140);
    display.println("Check SSID / PASS");
  }
}

void stopWiFiMenu() {
  if (wifiActive) {
    server.stop();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    wifiActive = false;
  }
}

void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html",
      "<html><body style='font-family:sans-serif;background:#181818;color:#fff;text-align:center;padding:30px'>"
      "<h2>AuraDeck Upload</h2>"
      "<form method='POST' action='/upload' enctype='multipart/form-data'>"
      "<input type='file' name='file' accept='.mp3,.wav,.aac' required><br><br>"
      "<button type='submit' style='padding:10px 20px'>Upload</button></form></body></html>");
  });
  server.on("/upload", HTTP_POST,
    []() {
      server.send(200, "text/plain", "Uploaded!");
      scanSongs();
    },
    []() {
      HTTPUpload& up = server.upload();
      if (up.status == UPLOAD_FILE_START) {
        String fname = up.filename;
        if (!fname.startsWith("/")) fname = "/" + fname;
        if (SD.exists(fname)) SD.remove(fname);
        uploadFile = SD.open(fname, FILE_WRITE);
      } else if (up.status == UPLOAD_FILE_WRITE) {
        if (uploadFile) uploadFile.write(up.buf, up.currentSize);
      } else if (up.status == UPLOAD_FILE_END) {
        if (uploadFile) uploadFile.close();
      }
    }
  );
  server.begin();
}

// takes current position of the user and completes action
void showCorrectMenu() {
  if (inApp == 1) {
    switch (getMenuIndex()) {
      case 0: // Restart / Previous
        playSong(currentSongIdx - 1);
        break;
      case 1: // Pause + Resume
        if (sdReady && songCount > 0) {
          audio.pauseResume();
          isPlaying = !isPlaying;
          drawIcon(1, true);
        }
        break;
      case 2: // Skip
        if (isShuffle && songCount > 1) {
          playSong(random(0, songCount));
        } else {
          playSong(currentSongIdx + 1);
        }
        break;
      case 3: // Songs
        inApp = 4;
        showSongsMenu();
        break;
      case 4: // Shuffle
        isShuffle = !isShuffle;
        showMainMenu();
        break;
      case 5: // Settings
        inApp = 2;
        showSettings();
        break;
    }
  } else if (inApp == 2) {
    switch (getMenuIndex()) {
      case 0:
        inApp = 1;
        showMainMenu();
        break;
      case 1:
        inApp = 3;
        showCustomizeMenu();
        break;
      case 2:
        inApp = 5;
        showWiFiMenu();
        break;
    }
  } else if (inApp == 3) {
    int ind = getMenuIndex();
    if (ind == 0) {
      inApp = 2;
      showSettings();
    } else if (ind == 6) {
      inApp = 1;
      showMainMenu();
    } else {
      theme = ind - 1;
      showCustomizeMenu();
    }
  } else if (inApp == 4) {
    if (menuPos[1] == 0) {
      inApp = 1;
      showMainMenu();
    } else {
      playSong(menuPos[1] - 1);
      inApp = 1;
      showMainMenu();
    }
  } else if (inApp == 5) {
    stopWiFiMenu();
    inApp = 2;
    showSettings();
  }
}

void scanSongs() {
  songCount = 0;
  File root = SD.open("/");
  if (!root || !root.isDirectory()) return;
  File f = root.openNextFile();
  while (f && songCount < MAX_SONGS) {
    if (!f.isDirectory()) {
      String name = f.name();
      String lower = name;
      lower.toLowerCase();
      if (lower.endsWith(".mp3") || lower.endsWith(".wav") || lower.endsWith(".aac")) {
        if (!name.startsWith("/")) name = "/" + name;
        songList[songCount++] = name;
      }
    }
    f = root.openNextFile();
  }
  root.close();
}

String prettySongName(String path) {
  int slash = path.lastIndexOf('/');
  String name = (slash >= 0) ? path.substring(slash + 1) : path;
  int dot = name.lastIndexOf('.');
  if (dot > 0) name = name.substring(0, dot);
  if (name.length() > 14) name = name.substring(0, 13) + "~";
  return name;
}

void playSong(int index) {
  if (!sdReady || songCount == 0) return;
  if (index < 0) index = songCount - 1;
  if (index >= songCount) index = 0;
  currentSongIdx = index;
  audio.stopSong();
  audio.connecttoFS(SD, songList[currentSongIdx].c_str());
  isPlaying = true;
  if (inApp == 1) showMainMenu();
}

void audio_eof_mp3(const char* info) {
  if (isShuffle && songCount > 1) playSong(random(0, songCount));
  else playSong(currentSongIdx + 1);
}

void updateLEDs() {
  Color c = availableThemes[theme][2];
  uint8_t level = (isPlaying && !isMuted) ? map(volume, 0, 21, 20, 100) : 20;
  uint8_t pulse = (millis() / 10) % 255;
  for (int i = 0; i < NUM_LEDS; i++) {
    uint8_t bri = (isPlaying && !isMuted) ? scale8(sin8(pulse + i * 45), level) : level;
    leds[i] = CRGB(scale8(c.r, bri), scale8(c.g, bri), scale8(c.b, bri));
  }
  FastLED.show();
}

void clear() {
  display.fillScreen(BG);
}

void resetPos() {
  menuPos[0] = 0;
  menuPos[1] = 0;
}

int getMenuIndex() {
  if (inApp == 1) {
    return menuPos[1] * 3 + menuPos[0];
  } else if (inApp == 2) {
    return menuPos[1];
  } else if (inApp == 3) {
    if (menuPos[1] == 0) return 0;
    return menuPos[1] * 2 + menuPos[0] - 1;
  }
  return menuPos[1];
}

bool isButtonPressed() {
  for (int i = 0; i < 5; i++) {
    if (digitalRead(BTN_PINS[i]) == LOW) return true;
  }
  return false;
}

int determineButtonPressed() {
  for (int i = 0; i < 5; i++) {
    if (digitalRead(BTN_PINS[i]) == LOW) return BTN_PINS[i];
  }
  return -1;
}

void moveMenuPos(int button) {
  if (inApp == 0) return;

  switch (button) {
    case BTN_SELECT:
      break;
    case BTN_RIGHT:
      menuPos[0]++;
      break;
    case BTN_LEFT:
      menuPos[0]--;
      break;
    case BTN_DOWN:
      menuPos[1]++;
      break;
    case BTN_UP:
      menuPos[1]--;
      break;
  }

  // swapping to other side if going over limits
  if (menuPos[0] < 0) {
    menuPos[0] = menuLimits[inApp][0];
  } else if (menuPos[0] > menuLimits[inApp][0]) {
    menuPos[0] = 0;
  } else if (menuPos[1] < 0) {
    menuPos[1] = menuLimits[inApp][1];
  } else if (menuPos[1] > menuLimits[inApp][1]) {
    menuPos[1] = 0;
  }
  if (inApp == 3 && menuPos[1] == 0) {
    menuPos[0] = 0;
  }
}

void redrawIcons(int prevPos[2], int curPos[2]) {
  display.fillRoundRect(prevPos[0], prevPos[1], 55, 55, 3, ACCENT_TWO);
  display.fillRoundRect(curPos[0], curPos[1], 55, 55, 3, HIGHLIGHT);
}

void drawIcon(int index, bool isSelected) {
  int pos[2] = {0, 0};
  uint16_t bg = isSelected ? HIGHLIGHT : ACCENT_TWO;
  uint16_t fg = isSelected ? ACCENT_TWO : HIGHLIGHT;
  if (inApp == 1) {
    pos[0] = mainMenuIconPos[index][0];
    pos[1] = mainMenuIconPos[index][1];
    display.fillRoundRect(pos[0], pos[1], 55, 55, 3, bg);

    switch (index) {
      case 0: // restart
        display.fillTriangle(pos[0] + 42, pos[1] + 45, pos[0] + 42, pos[1] + 10, pos[0] + 24, pos[1] + 27, fg);
        display.fillTriangle(pos[0] + 24, pos[1] + 45, pos[0] + 24, pos[1] + 10, pos[0] + 6, pos[1] + 27, fg);
        break;
      case 1: // pause + resume
        if (!isPlaying) {
          display.fillTriangle(pos[0] + 8, pos[1] + 9, pos[0] + 8, pos[1] + 46, pos[0] + 46, pos[1] + 27, fg);
        } else {
          display.fillRect(pos[0] + 8, pos[1] + 9, 13, 37, fg);
          display.fillRect(pos[0] + 32, pos[1] + 9, 13, 37, fg);
        }
        break;
      case 2: // skip
        display.fillTriangle(pos[0] + 10, pos[1] + 45, pos[0] + 10, pos[1] + 10, pos[0] + 27, pos[1] + 27, fg);
        display.fillTriangle(pos[0] + 27, pos[1] + 45, pos[0] + 27, pos[1] + 10, pos[0] + 45, pos[1] + 27, fg);
        break;
      case 3: // songs
        display.fillRect(pos[0] + 6, pos[1] + 15, 15, 25, fg);
        display.fillTriangle(pos[0] + 45, pos[1] + 5, pos[0] + 45, pos[1] + 50, pos[0] - 10, pos[1] + 25, fg);
        display.fillRoundRect(40, 180, 6, 55, 3, bg);
        display.fillRect(0, 150, 40, 90, BG);
        break;
      case 4: // shuffle
        display.fillRect(pos[0] + 10, pos[1] + 15, 30, 5, fg);
        display.fillTriangle(pos[0] + 40, pos[1] + 8, pos[0] + 40, pos[1] + 27, pos[0] + 50, pos[1] + 17, fg);
        display.fillRect(pos[0] + 15, pos[1] + 40, 30, 5, fg);
        display.fillTriangle(pos[0] + 15, pos[1] + 33, pos[0] + 15, pos[1] + 52, pos[0] + 5, pos[1] + 40, fg);
        break;
      case 5: // settings
        display.fillRect(pos[0] + 10, pos[1] + 15, 35, 5, fg);
        display.fillCircle(pos[0] + 32, pos[1] + 17, 5, fg);
        display.fillRect(pos[0] + 10, pos[1] + 28, 35, 5, fg);
        display.fillCircle(pos[0] + 17, pos[1] + 30, 5, fg);
        display.fillRect(pos[0] + 10, pos[1] + 40, 35, 5, fg);
        display.fillCircle(pos[0] + 32, pos[1] + 42, 5, fg);
        break;
    }
  } else if (inApp == 2) {
    pos[0] = settingsIconPos[index][0];
    pos[1] = settingsIconPos[index][1];

    switch (index) {
      case 0:
        display.fillRoundRect(10, 10, 30, 30, 3, bg);
        display.fillTriangle(35, 15, 35, 35, 15, 25, fg);
        break;
      case 1:
        display.fillRoundRect(pos[0], pos[1], 272, 42, 3, bg);
        display.setTextColor(fg);
        display.setCursor(32, pos[1] + 28);
        display.println("Customize");
        break;
      case 2:
        display.fillRoundRect(pos[0], pos[1], 272, 42, 3, bg);
        display.setTextColor(fg);
        display.setCursor(32, pos[1] + 28);
        display.println("Wi-Fi Upload");
        break;
    }
  } else if (inApp == 3) {
    pos[0] = customizeIconPos[index][0];
    pos[1] = customizeIconPos[index][1];

    switch (index) {
      case 0:
        display.fillRoundRect(10, 10, 30, 30, 3, bg);
        display.fillTriangle(35, 15, 35, 35, 15, 25, fg);
        break;
      case 1:
      case 2:
      case 3:
      case 4:
      case 5: {
        int t = index - 1;
        display.fillRoundRect(pos[0], pos[1], 120, 45, 3, bg);
        for (int s = 0; s < 4; s++) {
          display.fillRoundRect(
            pos[0] + 15 + (s * 25), pos[1] + 15, 15, 15, 3,
            display.color565(availableThemes[t][s].r, availableThemes[t][s].g, availableThemes[t][s].b)
          );
        }
        break;
      }
      case 6:
        display.fillRoundRect(pos[0], pos[1], 120, 45, 3, bg);
        display.setCursor(pos[0] + 17, pos[1] + 30);
        display.setTextSize(1);
        display.setTextColor(fg);
        display.println("Submit!");
        break;
    }
  }
}