#include "esp_camera.h"
#include "img_converters.h"

#include <HardwareSerial.h>
#include <Wire.h>
#include <DHT.h>
#include <math.h>

// =======================================================
// OPCIONES
// =======================================================
#define USE_DHT11      1
#define USE_HMC5883L   1

// =======================================================
// XBEE
// =======================================================
HardwareSerial xbee(1);
#define XBEE_RX 41
#define XBEE_TX 42

// =======================================================
// CÁMARA - ESP32S3_EYE
// =======================================================
#define PWDN_GPIO_NUM  -1
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM  15
#define SIOD_GPIO_NUM  4
#define SIOC_GPIO_NUM  5

#define Y2_GPIO_NUM 11
#define Y3_GPIO_NUM 9
#define Y4_GPIO_NUM 8
#define Y5_GPIO_NUM 10
#define Y6_GPIO_NUM 12
#define Y7_GPIO_NUM 18
#define Y8_GPIO_NUM 17
#define Y9_GPIO_NUM 16

#define VSYNC_GPIO_NUM 6
#define HREF_GPIO_NUM  7
#define PCLK_GPIO_NUM  13

// =======================================================
// I2C PARA GY-91 / HMC5883L
// =======================================================
#define I2C_SDA_GY91 21
#define I2C_SCL_GY91 47

// =======================================================
// DHT11
// =======================================================
#define DHTPIN 14
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// =======================================================
// DIRECCIONES I2C
// =======================================================
#define MPU_ADDR 0x68
#define MAG_ADDR 0x1E

// =======================================================
// VARIABLES DE CAPTURA
// =======================================================
#define MAX_FOTOS 2

struct Foto {
  uint8_t *data;
  size_t len;
  uint16_t width;
  uint16_t height;
};

Foto fotos[MAX_FOTOS];
int numFotos = 0;

bool capturarSecuencia = false;
bool radioTransmitiendoImagen = false;
unsigned long tFoto1 = 0;

uint8_t *jpgBuf = NULL;
size_t jpgLen = 0;

// =======================================================
// TELEMETRÍA
// =======================================================
const unsigned long INTERVALO_TELEMETRIA_MS = 100;
unsigned long ultimaTelemetria = 0;

// =======================================================
// PROTOTIPOS
// =======================================================
void liberarFotos();
void liberarAnaglifo();
bool inicializarCamara();
void inicializarSensores();
void escribirRegistro(uint8_t disp, uint8_t reg, uint8_t val);
bool leerMPU6050(float &accel_x, float &accel_y, float &accel_z,
                 float &gyro_x, float &gyro_y, float &gyro_z);
void leerMagnetometro(int16_t &raw_mx, int16_t &raw_my, int16_t &raw_mz, float &heading);
void enviarTelemetriaJSON();
void printJsonFloat(Stream &s, float value, uint8_t decimales);
void capturar();
void generarYEnviarAnaglifo();
void enviarBufferEnBloques(Stream &puerto, const uint8_t *buffer, size_t len, size_t bloque, uint16_t pausa_ms);

// =======================================================
// UTILIDADES
// =======================================================
void liberarFotos() {
  for (int i = 0; i < numFotos; i++) {
    if (fotos[i].data) {
      free(fotos[i].data);
      fotos[i].data = NULL;
    }
  }
  numFotos = 0;
}

void liberarAnaglifo() {
  if (jpgBuf) {
    free(jpgBuf);
    jpgBuf = NULL;
    jpgLen = 0;
  }
}

void escribirRegistro(uint8_t disp, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(disp);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

void printJsonFloat(Stream &s, float value, uint8_t decimales) {
  if (isnan(value) || isinf(value)) {
    s.print("null");
  } else {
    s.print(value, decimales);
  }
}

void enviarBufferEnBloques(Stream &puerto, const uint8_t *buffer, size_t len, size_t bloque, uint16_t pausa_ms) {
  size_t offset = 0;
  while (offset < len) {
    size_t n = (len - offset > bloque) ? bloque : (len - offset);
    puerto.write(buffer + offset, n);
    offset += n;
    if (pausa_ms > 0) delay(pausa_ms);
  }
}

// =======================================================
// INICIALIZACIÓN CÁMARA
// =======================================================
bool inicializarCamara() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;

  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;

  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;

  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;

  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;

  config.xclk_freq_hz = 20000000;
  config.frame_size = FRAMESIZE_QVGA;
  config.pixel_format = PIXFORMAT_RGB565;

  config.fb_count = 1;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("[ERROR] La camara no inicio. Codigo: 0x%X\n", err);
    return false;
  }

  return true;
}

// =======================================================
// INICIALIZACIÓN SENSORES
// =======================================================
void inicializarSensores() {
  Wire.begin(I2C_SDA_GY91, I2C_SCL_GY91);
  Wire.setClock(400000);

#if USE_DHT11
  dht.begin();
#endif

  // MPU6050 / IMU
  escribirRegistro(MPU_ADDR, 0x6B, 0x00);
  escribirRegistro(MPU_ADDR, 0x1A, 0x03);
  escribirRegistro(MPU_ADDR, 0x1C, 0x00);
  escribirRegistro(MPU_ADDR, 0x1B, 0x00);

#if USE_HMC5883L
  // HMC5883L
  escribirRegistro(MAG_ADDR, 0x00, 0x70);
  escribirRegistro(MAG_ADDR, 0x01, 0x20);
  escribirRegistro(MAG_ADDR, 0x02, 0x00);
  Serial.println("[OK] HMC5883L configurado.");
#endif

  Serial.println("[OK] Sensores inicializados.");
}

// =======================================================
// LECTURA IMU
// =======================================================
bool leerMPU6050(float &accel_x, float &accel_y, float &accel_z,
                 float &gyro_x, float &gyro_y, float &gyro_z) {
  int16_t raw_ax = 0, raw_ay = 0, raw_az = 0;
  int16_t raw_gx = 0, raw_gy = 0, raw_gz = 0;

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  uint8_t n = Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)14, (uint8_t)true);
  if (n != 14) {
    return false;
  }

  raw_ax = (Wire.read() << 8) | Wire.read();
  raw_ay = (Wire.read() << 8) | Wire.read();
  raw_az = (Wire.read() << 8) | Wire.read();
  Wire.read(); Wire.read();
  raw_gx = (Wire.read() << 8) | Wire.read();
  raw_gy = (Wire.read() << 8) | Wire.read();
  raw_gz = (Wire.read() << 8) | Wire.read();

  accel_x = (raw_ax / 16384.0f) * 9.80665f;
  accel_y = (raw_ay / 16384.0f) * 9.80665f;
  accel_z = (raw_az / 16384.0f) * 9.80665f;

  gyro_x = raw_gx / 131.0f;
  gyro_y = raw_gy / 131.0f;
  gyro_z = raw_gz / 131.0f;

  return true;
}

// =======================================================
// LECTURA MAGNETÓMETRO
// =======================================================
void leerMagnetometro(int16_t &raw_mx, int16_t &raw_my, int16_t &raw_mz, float &heading) {
  raw_mx = 0;
  raw_my = 0;
  raw_mz = 0;
  heading = NAN;

#if USE_HMC5883L
  Wire.beginTransmission(MAG_ADDR);
  Wire.write(0x03);
  if (Wire.endTransmission(false) != 0) {
    return;
  }

  uint8_t n = Wire.requestFrom((uint8_t)MAG_ADDR, (uint8_t)6, (uint8_t)true);
  if (n == 6) {
    raw_mx = (Wire.read() << 8) | Wire.read();
    raw_mz = (Wire.read() << 8) | Wire.read();
    raw_my = (Wire.read() << 8) | Wire.read();

    heading = atan2((float)raw_my, (float)raw_mx) * 180.0f / PI;
    if (heading < 0) heading += 360.0f;
  }
#endif
}

// =======================================================
// ENVÍO DE TELEMETRÍA JSON
// =======================================================
void enviarTelemetriaJSON() {
  if (radioTransmitiendoImagen || capturarSecuencia) return;

  float ax = NAN, ay = NAN, az = NAN;
  float gx = NAN, gy = NAN, gz = NAN;
  bool imuOK = leerMPU6050(ax, ay, az, gx, gy, gz);

  float temp = NAN;
  float pres = NAN;
  float alt  = NAN;

#if USE_DHT11
  temp = dht.readTemperature();
#endif

  int16_t raw_mx = 0, raw_my = 0, raw_mz = 0;
  float heading = NAN;
  leerMagnetometro(raw_mx, raw_my, raw_mz, heading);

  xbee.print("{");
  xbee.print("\"t_ms\":"); xbee.print(millis());

  xbee.print(",\"temp\":"); printJsonFloat(xbee, temp, 2);
  xbee.print(",\"pres\":"); printJsonFloat(xbee, pres, 2);
  xbee.print(",\"alt\":");  printJsonFloat(xbee, alt, 2);

  xbee.print(",\"ax\":");   printJsonFloat(xbee, imuOK ? ax : NAN, 3);
  xbee.print(",\"ay\":");   printJsonFloat(xbee, imuOK ? ay : NAN, 3);
  xbee.print(",\"az\":");   printJsonFloat(xbee, imuOK ? az : NAN, 3);

  xbee.print(",\"gx\":");   printJsonFloat(xbee, imuOK ? gx : NAN, 2);
  xbee.print(",\"gy\":");   printJsonFloat(xbee, imuOK ? gy : NAN, 2);
  xbee.print(",\"gz\":");   printJsonFloat(xbee, imuOK ? gz : NAN, 2);

#if USE_HMC5883L
  xbee.print(",\"mx\":");   xbee.print(raw_mx);
  xbee.print(",\"my\":");   xbee.print(raw_my);
  xbee.print(",\"mz\":");   xbee.print(raw_mz);
  xbee.print(",\"head\":"); printJsonFloat(xbee, heading, 2);
#endif

  xbee.println("}");
}

// =======================================================
// CAPTURA DE FOTOS
// =======================================================
void capturar() {
  if (numFotos >= MAX_FOTOS) return;

  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("[ERROR] Falla al capturar frame de la camara.");
    capturarSecuencia = false;
    return;
  }

  fotos[numFotos].data = (uint8_t *)malloc(fb->len);
  if (!fotos[numFotos].data) {
    Serial.println("[ERROR] No hay memoria para guardar la foto.");
    esp_camera_fb_return(fb);
    capturarSecuencia = false;
    return;
  }

  memcpy(fotos[numFotos].data, fb->buf, fb->len);
  fotos[numFotos].len = fb->len;
  fotos[numFotos].width = fb->width;
  fotos[numFotos].height = fb->height;

  numFotos++;
  esp_camera_fb_return(fb);
}

// =======================================================
// GENERAR ANAGLIFO Y TRANSMITIR
// =======================================================
void generarYEnviarAnaglifo() {
  if (numFotos < 2) return;

  int w = fotos[0].width;
  int h = fotos[0].height;

  uint16_t *A = (uint16_t *)fotos[0].data;
  uint16_t *B = (uint16_t *)fotos[1].data;
  uint16_t *out = (uint16_t *)malloc(w * h * 2);

  if (!out) {
    Serial.println("[ERROR] No hay memoria para generar el anaglifo.");
    return;
  }

  for (int i = 0; i < w * h; i++) {
    uint16_t pA = A[i];
    uint16_t pB = B[i];

    pA = (pA >> 8) | (pA << 8);
    pB = (pB >> 8) | (pB << 8);

    uint8_t rA = (pA >> 11) & 0x1F;
    uint8_t bB = pB & 0x1F;

    uint16_t pixel = (rA << 11) | bB;
    pixel = (pixel >> 8) | (pixel << 8);
    out[i] = pixel;
  }

  liberarAnaglifo();

  bool ok = fmt2jpg((uint8_t *)out, w * h * 2, w, h, PIXFORMAT_RGB565, 15, &jpgBuf, &jpgLen);
  free(out);

  if (!ok || jpgBuf == NULL || jpgLen == 0) {
    Serial.println("[ERROR] No se pudo convertir el anaglifo a JPG.");
    return;
  }

  Serial.println("[OK] Anaglifo 3D creado.");
  Serial.printf("[INFO] Tamano JPG: %u bytes\n", (unsigned int)jpgLen);

  radioTransmitiendoImagen = true;

  Serial.println("[USB] Enviando imagen a la PC local...");
  Serial.print("IMG_START\n");
  delay(50);
  Serial.write(jpgBuf, jpgLen);
  delay(50);
  Serial.print("\nIMG_END\n");

  Serial.println("[XBEE] Enviando imagen a estacion terrena...");
  xbee.print("IMG_START\n");
  delay(100);

  enviarBufferEnBloques(xbee, jpgBuf, jpgLen, 128, 8);

  delay(100);
  xbee.print("\nIMG_END\n");
  xbee.flush();

  radioTransmitiendoImagen = false;

  Serial.println("[OK] Mision de imagen completada.");
}

// =======================================================
// SETUP
// =======================================================
void setup() {
  Serial.begin(115200);
  xbee.begin(9600, SERIAL_8N1, XBEE_RX, XBEE_TX);
  delay(3000);

  Serial.println("=========================================");
  Serial.println("   CANSAT - CAMARA + TELEMETRIA GY91");
  Serial.println("=========================================");

  if (!inicializarCamara()) {
    Serial.println("[FATAL] No se pudo iniciar la camara.");
    while (true) delay(1000);
  }

  inicializarSensores();

  Serial.println("[OK] Sistema listo.");
  Serial.println("[CMD] Envia 'cap' por USB para capturar la secuencia 3D.");
}

// =======================================================
// LOOP
// =======================================================
void loop() {
  if (Serial.available()) {
    String comando = Serial.readStringUntil('\n');
    comando.trim();

    if (comando == "cap" && !capturarSecuencia && !radioTransmitiendoImagen) {
      liberarFotos();
      liberarAnaglifo();

      capturarSecuencia = true;
      numFotos = 0;

      Serial.println("[SISTEMA] Comando 'cap' recibido.");
    }
  }

  if (capturarSecuencia) {
    unsigned long ahora = millis();

    if (numFotos == 0) {
      Serial.print("[CAM] Tomando Foto 1... ");
      capturar();
      if (capturarSecuencia) {
        Serial.println("OK");
        tFoto1 = ahora;
      }
    }
    else if (numFotos == 1 && (ahora - tFoto1 >= 500)) {
      Serial.print("[CAM] Tomando Foto 2... ");
      capturar();

      if (capturarSecuencia) {
        Serial.println("OK");
        Serial.println("[PROC] Fusionando canales para 3D...");
        generarYEnviarAnaglifo();
      }

      capturarSecuencia = false;
    }
  }

  if (!capturarSecuencia && !radioTransmitiendoImagen) {
    unsigned long ahora = millis();
    if (ahora - ultimaTelemetria >= INTERVALO_TELEMETRIA_MS) {
      ultimaTelemetria = ahora;
      enviarTelemetriaJSON();
    }
  }
}
