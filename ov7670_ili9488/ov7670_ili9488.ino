#include <SPI.h>
#include "esp_camera.h"

static const int PIN_SCK  = 10;
static const int PIN_MOSI = 11;
static const int PIN_MISO = 9;
static const int PIN_DC   = 12;
static const int PIN_RST  = 13;
static const int PIN_CS   = 14;

static const int LCD_W = 320;
static const int LCD_H = 480;

SPIClass lcdSpi(FSPI);

#define PWDN_GPIO_NUM     -1
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM     41
#define SIOD_GPIO_NUM      2
#define SIOC_GPIO_NUM      1

#define Y9_GPIO_NUM       42
#define Y8_GPIO_NUM       47
#define Y7_GPIO_NUM       48
#define Y6_GPIO_NUM       21
#define Y5_GPIO_NUM       18
#define Y4_GPIO_NUM       17
#define Y3_GPIO_NUM       16
#define Y2_GPIO_NUM        8

#define VSYNC_GPIO_NUM    38
#define HREF_GPIO_NUM     39
#define PCLK_GPIO_NUM     40

static void lcdCmd(uint8_t c) {
  digitalWrite(PIN_CS, LOW);
  digitalWrite(PIN_DC, LOW);
  lcdSpi.transfer(c);
  digitalWrite(PIN_CS, HIGH);
}

static void lcdData(uint8_t d) {
  digitalWrite(PIN_CS, LOW);
  digitalWrite(PIN_DC, HIGH);
  lcdSpi.transfer(d);
  digitalWrite(PIN_CS, HIGH);
}

static void lcdInit() {
  pinMode(PIN_DC, OUTPUT);
  pinMode(PIN_RST, OUTPUT);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);

  digitalWrite(PIN_RST, LOW);
  delay(50);
  digitalWrite(PIN_RST, HIGH);
  delay(150);

  lcdSpi.begin(PIN_SCK, PIN_MISO, PIN_MOSI, PIN_CS);
  lcdSpi.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));

  lcdCmd(0x01); delay(150);
  lcdCmd(0x11); delay(150);
  lcdCmd(0x3A); lcdData(0x66);
  lcdCmd(0x36); lcdData(0x48);
  lcdCmd(0x20);
  lcdCmd(0x29); delay(100);
}

static void lcdSetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  lcdCmd(0x2A);
  lcdData(x0 >> 8); lcdData(x0 & 0xFF);
  lcdData(x1 >> 8); lcdData(x1 & 0xFF);

  lcdCmd(0x2B);
  lcdData(y0 >> 8); lcdData(y0 & 0xFF);
  lcdData(y1 >> 8); lcdData(y1 & 0xFF);

  lcdCmd(0x2C);
}

static bool cameraInit() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;

  config.xclk_freq_hz = 12000000;
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size   = FRAMESIZE_QQVGA;
  config.fb_count     = 2;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.grab_mode    = CAMERA_GRAB_LATEST;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed: 0x%x\n", err);
    return false;
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  lcdInit();
  if (!cameraInit()) {
    while (true) delay(1000);
  }
}

void loop() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return;

  int copyW = (fb->width  < LCD_W) ? fb->width  : LCD_W;
  int copyH = (fb->height < LCD_H) ? fb->height : LCD_H;

  lcdSetWindow(0, 0, copyW - 1, copyH - 1);

  static uint8_t lineBuf[LCD_W * 3];
  for (int y = 0; y < copyH; y++) {
    for (int x = 0; x < copyW; x++) {
      int idx = (y * fb->width + x) * 2;
      uint16_t px = (fb->buf[idx] << 8) | fb->buf[idx + 1];
      uint8_t r = ((px >> 11) & 0x1F) << 3;
      uint8_t g = ((px >> 5)  & 0x3F) << 2;
      uint8_t b = (px & 0x1F) << 3;

      lineBuf[x * 3 + 0] = r & 0xFC;
      lineBuf[x * 3 + 1] = g & 0xFC;
      lineBuf[x * 3 + 2] = b & 0xFC;
    }
    digitalWrite(PIN_CS, LOW);
    digitalWrite(PIN_DC, HIGH);
    lcdSpi.writeBytes(lineBuf, copyW * 3);
    digitalWrite(PIN_CS, HIGH);
  }

  esp_camera_fb_return(fb);
}
