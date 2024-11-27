#include <BME280I2C.h>
#include <Wire.h>
#include <WiFi.h>
#include <LiquidCrystal_I2C.h>
#include "UbidotsEsp32Mqtt.h"


// Constantes para o endereço e registros do acelerômetro MMA8452
#define MMA8452_ADDRESS 0x1C
#define REG_CTRL_REG1 0x2A
#define REG_XYZ_DATA_CFG 0x0E
#define REG_OUT_X_MSB 0x01

// Configurações da plataforma Ubidots
const char *UBIDOTS_TOKEN = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo"; // Token de autenticação Ubidots
const char *WIFI_SSID = "Inteli.Iot"; // Nome da rede Wi-Fi
const char *WIFI_PASS = "@Intelix10T#"; // Senha da rede Wi-Fi
const char *DEVICE_LABEL = "sensor_compressor_g03"; // Rótulo do dispositivo no Ubidots
const char *VARIABLE_LABEL1 = "tempo_ligado"; // Variável para tempo ligado
const char *VARIABLE_LABEL2 = "temperatura-1"; // Variável para temperatura
const char *VARIABLE_LABEL3 = "estado_compressor"; // Variável para estado do compressor (ligado/desligado)
const char *VARIABLE_LABEL4 = "troca_oleo_necessaria"; // Variável para alertar a necessidade de troca de óleo
const char *BUTTON_VARIABLE = "registro_troca_oleo"; // Variável que indica quando o óleo foi trocado
const char *CLIENT_ID = "carbone";
bool botaoUbidots = false;

LiquidCrystal_I2C lcd(0x27, 16, 2);

void callback(char *topic, byte *payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  for (int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
  }

  String message;
  for (int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  int state = message.toInt();
  if (state == 1) {
    botaoUbidots = true;
  } else {
    botaoUbidots = false;
  }
  Serial.println("");
}

// Classe para conexão e publicação no Ubidots
class UbidotsConnector {
  private:
    Ubidots ubidots = Ubidots(UBIDOTS_TOKEN, CLIENT_ID);

  public:
    void iniciar() {
      // Conecta ao Wi-Fi e inicializa o Ubidots
      ubidots.connectToWifi(WIFI_SSID, WIFI_PASS);
      ubidots.setCallback(callback);
      ubidots.setup();
      ubidots.reconnect();
      ubidots.subscribeLastValue(DEVICE_LABEL, BUTTON_VARIABLE);
    }

    void conectar() {
      // Reconecta ao Ubidots caso a conexão caia
      if (!ubidots.connected()) {
        ubidots.reconnect();
        ubidots.subscribeLastValue(DEVICE_LABEL, BUTTON_VARIABLE);
      }
      ubidots.loop();
    }

    void publicar(const char *variableLabel, float value) {
      // Publica dados no Ubidots
      ubidots.add(variableLabel, value);
      ubidots.publish(DEVICE_LABEL);
    }
};

// Classe para gerenciar o sensor de vibração (acelerômetro)
class SensorVibr {
  private:
    uint8_t sdaPin, sclPin; // Pinos de comunicação I2C
    float lastX = 0, lastY = 0, lastZ = 0; // Últimos valores de aceleração
    unsigned long lastVibrationTime = 0; // Momento da última vibração
    unsigned long tempoInicioLigado = 0; // Tempo em que o compressor foi ligado
    unsigned long tempoTotalLigado = 0; // Tempo total que o compressor esteve ligado

    void lerAcelerometro(float &x, float &y, float &z) {
      // Lê os dados do acelerômetro
      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_OUT_X_MSB);
      Wire.endTransmission(false);
      Wire.requestFrom(MMA8452_ADDRESS, 6);

      if (Wire.available() == 6) {
        int16_t xRaw = (Wire.read() << 8) | Wire.read();
        int16_t yRaw = (Wire.read() << 8) | Wire.read();
        int16_t zRaw = (Wire.read() << 8) | Wire.read();

        x = (float)xRaw / 4096;
        y = (float)yRaw / 4096;
        z = (float)zRaw / 4096;
      }
    }

  public:
    SensorVibr(uint8_t sda, uint8_t scl) : sdaPin(sda), sclPin(scl) {}

    bool compressorLigado = false; // Estado do compressor

    void iniciar(uint8_t rangeG = 2) {
      // Inicializa o acelerômetro com o alcance configurado
      Wire.begin(sdaPin, sclPin);
      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_CTRL_REG1);
      Wire.write(0x01);
      Wire.endTransmission();

      uint8_t range = 0x00;
      if (rangeG == 4) range = 0x01;
      else if (rangeG == 8) range = 0x02;

      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_XYZ_DATA_CFG);
      Wire.write(range);
      Wire.endTransmission();
    }

    bool estaVibrando(float threshold = 0.5) {
      // Verifica se o compressor está vibrando com base em um limite
      float x, y, z;
      lerAcelerometro(x, y, z);

      float diffX = abs(x - lastX);
      float diffY = abs(y - lastY);
      float diffZ = abs(z - lastZ);

      // Atualiza os últimos valores com uma média ponderada
      lastX = (lastX * 0.9) + (x * 0.1);
      lastY = (lastY * 0.9) + (y * 0.1);
      lastZ = (lastZ * 0.9) + (z * 0.1);

      if (diffX > threshold || diffY > threshold || diffZ > threshold) {
        // Detecta vibração
        if (!compressorLigado) {
          compressorLigado = true;
          tempoInicioLigado = millis();
        }
        lastVibrationTime = millis();
        return true;
      } else if (compressorLigado && millis() - lastVibrationTime > 500) {
        // Se não vibrar por mais de 500ms, considera o compressor desligado
        compressorLigado = false;
        tempoTotalLigado += millis() - tempoInicioLigado;
      }
      return false;
    }

    unsigned long tempoLigado() const {
      // Retorna o tempo total que o compressor esteve ligado
      if (compressorLigado) {
        return tempoTotalLigado + (millis() - tempoInicioLigado);
      }
      return tempoTotalLigado;
    }
};

// Classe para gerenciar o sensor de temperatura
class SensorTemp {
  private:
    BME280I2C sensor; // Sensor BME280
    float lastTemp = 0;

  public:
    void iniciar() {
      sensor.begin();
      // Inicializa o sensor de temperatura
      if (!sensor.begin()) {
        Serial.println("Erro ao iniciar sensor de temperatura!");
      }
    }

    float medir() {
      // Mede a temperatura
      float t = sensor.temp();
      if (isnan(t)) {
        Serial.println("Erro ao ler temperatura!");
        return lastTemp;
      }
      lastTemp = t;
      return t;
    }
};

// Classe para gerenciar o display LCD
class DisplayLCD {

  public:
    void iniciar() {
      lcd.begin(16, 2);      // Inicializa o LCD
      lcd.backlight();  // Liga a luz de fundo
      lcd.print("Iniciando...");
    }

    void exibirTemperatura(float temperatura) {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Temp compressor: ");
        lcd.setCursor(4, 1);
        lcd.print(temperatura);
        lcd.print(" C");
    }

    void exibirTempoOleo(unsigned long tempoUsoOleo) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Tempo Uso Oleo: ");
      lcd.setCursor(4, 1);
      lcd.print(tempoUsoOleo/1000);
      lcd.print(" s");
    }

    void exibirErro() {
      lcd.clear();
      lcd.setCursor(0, 1);
      lcd.print("Erro no sensor!");
    }
};


// Classe principal que gerencia a máquina compressor
class CompressorMaquina {
  private:
    SensorVibr sensorVibr;
    SensorTemp sensorTemp;
    UbidotsConnector ubidots;
    DisplayLCD display;

    unsigned long lastReportTime = 0; // Controle de intervalo de relatórios
    unsigned long reportInterval = 1000; // Intervalo para envio de dados

    unsigned long lastOilChangeTime = 0; // Tempo desde a última troca de óleo
    unsigned long oilChangeInterval = 10000; // Intervalo recomendado para troca de óleo
    uint8_t oilChangeButtonPin; // Pino do botão para troca de óleo
    bool oilChangeNeed = false;

    float temperatureThreshold = 50.0; // Limite de temperatura

    uint8_t greenLEDPin, redLEDPin, yellowLEDPin; // Pinos dos LEDs de status

    void checkOilChange() {
      unsigned long currentTime = millis();
      unsigned long timeSinceLastChange = currentTime - lastOilChangeTime;

      if (digitalRead(oilChangeButtonPin) == HIGH || botaoUbidots == true) {
        botaoUbidots = false;
        lastOilChangeTime = currentTime;
        oilChangeNeed = false;
        digitalWrite(yellowLEDPin, LOW);
        Serial.println("Troca de óleo realizada.");
      }

      if (timeSinceLastChange > oilChangeInterval) {
        oilChangeNeed = true;
        digitalWrite(yellowLEDPin, HIGH);
        Serial.println("Troca de óleo necessária!");
      }
    }

    void checkTemperature(float temperature) {
      if (temperature > temperatureThreshold) {
        digitalWrite(redLEDPin, HIGH);
      } else {
        digitalWrite(redLEDPin, LOW);
      }
    }

  public:
    CompressorMaquina(uint8_t vibrSDA, uint8_t vibrSCL, uint8_t buttonPin, 
                      uint8_t greenPin, uint8_t redPin, uint8_t yellowPin)
      : sensorVibr(vibrSDA, vibrSCL), oilChangeButtonPin(buttonPin),
        greenLEDPin(greenPin), redLEDPin(redPin), yellowLEDPin(yellowPin) {}

    void iniciar() {
      pinMode(greenLEDPin, OUTPUT);
      pinMode(redLEDPin, OUTPUT);
      pinMode(yellowLEDPin, OUTPUT);

      pinMode(oilChangeButtonPin, INPUT);

      sensorVibr.iniciar();
      sensorTemp.iniciar();
      ubidots.iniciar();
      display.iniciar();

      lastOilChangeTime = millis();
    }

    void operar() {
      unsigned long currentMillis = millis();
      if (currentMillis - lastReportTime >= reportInterval) {
        lastReportTime = currentMillis;

        bool vibrando = sensorVibr.estaVibrando();
        float temperatura = sensorTemp.medir();
        unsigned long tempoLigado = sensorVibr.tempoLigado();

        if (!isnan(temperatura)) {
          display.exibirTemperatura(temperatura); // Exibe a temperatura
          display.exibirTempoOleo(tempoLigado);  // Exibe o tempo de uso do óleo
        } else {
          display.exibirErro(); // Exibe mensagem de erro
        }

        ubidots.conectar();
        ubidots.publicar(VARIABLE_LABEL1, tempoLigado / 1000);
        ubidots.publicar(VARIABLE_LABEL2, temperatura);
        ubidots.publicar(VARIABLE_LABEL3, sensorVibr.compressorLigado);
        ubidots.publicar(VARIABLE_LABEL4, oilChangeNeed);

        checkOilChange();
        checkTemperature(temperatura);
      }
    }
};


// Instância do compressor
CompressorMaquina compressor(21, 22, 34, 27, 26, 14);

void setup() {
  // Configurações iniciais do ESP32
  Serial.begin(115200);
  compressor.iniciar();
}

void loop() {
  // Loop principal
  compressor.operar();
}