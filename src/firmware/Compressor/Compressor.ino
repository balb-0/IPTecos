// importando a biblioteca do sensor de temperatura
#include <BME280I2C.h>

#include <Wire.h>  // Biblioteca para comunicação I2C

#define MMA8452_ADDRESS 0x1C  // Endereço I2C do MMA8452
#define REG_CTRL_REG1 0x2A
#define REG_XYZ_DATA_CFG 0x0E
#define REG_OUT_X_MSB 0x01

class SensorVibr {
public:
  SensorVibr(int sdaPin, int sclPin)
    : sdaPin(sdaPin), sclPin(sclPin) {

    pinMode(34, INPUT);   //LED AMARELO OLEO
    pinMode(14, OUTPUT);  //LED AMARELO OLEO
  }

  void iniciar() {
    Wire.begin(sdaPin, sclPin);  // Inicializa o I2C nos pinos especificados
    configurarSensor(2, 0x00);   // Configuração padrão (2g e sem filtro)
  }

  // Configura o sensor com range de captação e filtro de ruído
  void configurarSensor(int rangeG, uint8_t filtro) {
    Wire.beginTransmission(MMA8452_ADDRESS);
    Wire.write(REG_CTRL_REG1);
    Wire.write(0x01);  // Ativa o sensor em modo normal
    Wire.endTransmission();

    uint8_t range = 0x00;  // 2g padrão
    if (rangeG == 4) range = 0x01;
    else if (rangeG == 8) range = 0x02;

    Wire.beginTransmission(MMA8452_ADDRESS);
    Wire.write(REG_XYZ_DATA_CFG);
    Wire.write(range);  // Configura para o range especificado (2g, 4g, ou 8g)
    Wire.endTransmission();
  }

  // Função para verificar se há vibração e retornar true/false com debounce e média móvel
  bool estaVibrando(float threshold = 0.5, int debounceTime = 200) {
    float x, y, z;
    lerAcelerometro(x, y, z);

    // Calcula a diferença entre as leituras atuais e as últimas médias
    float diffX = abs(x - lastX);
    float diffY = abs(y - lastY);
    float diffZ = abs(z - lastZ);

    // Atualiza a média móvel com a nova leitura
    lastX = (lastX * 0.9) + (x * 0.1);
    lastY = (lastY * 0.9) + (y * 0.1);
    lastZ = (lastZ * 0.9) + (z * 0.1);

    // Se a diferença ultrapassar o threshold, considera vibração
    if ((diffX > threshold || diffY > threshold || diffZ > threshold) && (millis() - lastVibrationTime > debounceTime)) {
      lastVibrationTime = millis();
      if (!compressorLigado) {
        compressorLigado = true;
        tempoInicioLigado = millis();
      }
      Serial.println("Compressor Ligado");
      Serial.print("X: ");
      Serial.print(x, 4);
      Serial.print(" g, ");
      Serial.print("Y: ");
      Serial.print(y, 4);
      Serial.print(" g, ");
      Serial.print("Z: ");
      Serial.println(z, 4);
      Serial.print(" g");
      return true;
    } else if (compressorLigado && (millis() - lastVibrationTime > debounceTime)) {
      // Considera que o compressor desligou
      compressorLigado = false;
      tempoTotalLigado += millis() - tempoInicioLigado;
      Serial.println("Compressor Desligado");
    }
    return false;
  }

  // Método para retornar o tempo total em que o compressor ficou ligado
  unsigned long tempoLigado() {
    if (compressorLigado) {
      // Inclui o tempo desde o último início
      return tempoTotalLigado + (millis() - tempoInicioLigado);
    } else {
      return tempoTotalLigado;
    }
  }

  void trocaDeOleo() {
    unsigned long tempoAtual = millis();

    if (compressorLigado) {
      tempoUsoOleo = tempoTotalLigado + (tempoAtual - tempoInicioLigado) - _ultimaTroca;
    } else {
      tempoUsoOleo = tempoTotalLigado - _ultimaTroca;
    }

    if (digitalRead(34) == HIGH) {
      Serial.print("Botão de troca de óleo acionado\n");
      _trocouUmaVez = true;             // Marca que uma troca foi realizada
      _ultimaTroca = tempoTotalLigado;  // Atualiza o tempo da última troca
    }

    if (tempoUsoOleo >= _tempoDaTrocaDeOleo) {
      Serial.println("Alerta: Tempo para troca de óleo atingido!");
      digitalWrite(14, HIGH);  // Liga o LED de alerta de troca de óleo
    } else {
      digitalWrite(14, LOW);  // Desliga o LED se ainda não atingiu o tempo
    }
  }


private:
  uint _ultimaTroca;
  bool _trocouUmaVez = false;
  uint _tempoDaTrocaDeOleo = 10000;
  uint tempoUsoOleo;
  int sdaPin, sclPin;
  unsigned long lastVibrationTime = 0;
  float lastX = 0, lastY = 0, lastZ = 0;
  bool compressorLigado = false;
  unsigned long tempoInicioLigado = 0;
  unsigned long tempoTotalLigado = 0;

  // Função para ler o valor dos eixos X, Y e Z
  void lerAcelerometro(float &x, float &y, float &z) {
    Wire.beginTransmission(MMA8452_ADDRESS);
    Wire.write(REG_OUT_X_MSB);  // Registrador inicial para leitura dos dados XYZ
    Wire.endTransmission(false);
    Wire.requestFrom(MMA8452_ADDRESS, 6);  // Lê 6 bytes (X, Y, Z)

    if (Wire.available() == 6) {
      int16_t xRaw = (Wire.read() << 8) | Wire.read();
      int16_t yRaw = (Wire.read() << 8) | Wire.read();
      int16_t zRaw = (Wire.read() << 8) | Wire.read();

      // Conversão para valores em 'g'
      x = (float)xRaw / 4096;
      y = (float)yRaw / 4096;
      z = (float)zRaw / 4096;
    }
  }
};


// Cria a classe sensor de temperatura
class SensorTemp {
private:
  BME280I2C sensor;  // Declara o sensor como um objeto, não um ponteiro
  unsigned long lastTempUpdate = 0;
  const unsigned long tempInterval = 1000;  // 500 ms interval


  float medirTemp() {

    unsigned long currentMillis = millis();
    if (currentMillis - lastTempUpdate >= tempInterval) {
      lastTempUpdate = currentMillis;
      float t = sensor.temp();
      if (isnan(t)) {
        Serial.println(F("Falha ao ler sensor BME280"));
      } else {
        Serial.print(F("Temperatura: "));
        Serial.print(t);
        Serial.print(F("°C \n"));
      }
      return t;
    }
  }
public:
  // Construtor
  SensorTemp() {
    pinMode(25, OUTPUT);  // LED AMARELO
  }

  void iniciar() {
    if (!sensor.begin())  // Inicia o sensor BME280
    {
      Serial.println("Falha ao iniciar o sensor BME280");
    }
  }

  // Método para medir a temperatura e imprimir ela
  bool alertarCrise() {
    float t = medirTemp();

    if (t >= 50) {
      digitalWrite(25, HIGH);
      return true;
    } else {
      digitalWrite(25, LOW);
      return false;
    }
  }
};

SensorVibr sensorVibr(21, 22);
SensorTemp sensorTemp;

void setup() {
  Serial.begin(115200);  // Inicializa a comunicação serial
  pinMode(27, OUTPUT);   //LED VERDE
  pinMode(26, OUTPUT);   //LED VERMELHO
  sensorVibr.iniciar();
  sensorTemp.iniciar();
}

void loop() {
  static unsigned long lastReadTime = 0;
  const unsigned long readInterval = 1000;
  unsigned long currentMilliss = millis();
  sensorVibr.trocaDeOleo();



  if (currentMilliss - lastReadTime >= readInterval) {
    lastReadTime = currentMilliss;

    bool criseTemp = sensorTemp.alertarCrise();
    if (criseTemp) {
      Serial.println("Máquina hiperaquecendo");
    }

    if (sensorVibr.estaVibrando(0.7, 500)) {
      // Compressor está ligado, dados foram exibidos
      digitalWrite(27, HIGH);
    } else {
      digitalWrite(27, LOW);
    }

    Serial.print("Tempo total do compressor ligado (s): ");
    Serial.println(sensorVibr.tempoLigado() / 1000);
  }
}
