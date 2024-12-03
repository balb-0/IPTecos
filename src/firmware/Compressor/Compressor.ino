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
const char *TOKEN_UBIDOTS_G03 = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo"; // Token do grupo no Ubidots
const char *SSID_WIFI = "Inteli.Iot"; // Nome da rede Wi-Fi
const char *SENHA_WIFI = "@Intelix10T#"; // Senha da rede Wi-Fi
const char *DISPOSITIVO = "sensor_compressor_g03"; // Rótulo do dispositivo no Ubidots
const char *TEMPO_LIGADO = "tempo_ligado"; // Variável para tempo ligado
const char *TEMPERATURA = "temperatura-1"; // Variável para temperatura
const char *ESTADO_COMPRESSOR = "estado_compressor"; // Variável para estado do compressor (ligado/desligado)
const char *ALERTA_TROCA_OLEO = "troca_oleo_necessaria"; // Variável para alertar a necessidade de troca de óleo
const char *BOTAO_UBIDOTS = "registro_troca_oleo"; // Variável que indica quando o óleo foi trocado
const char *ID_CLIENTE = "carbone"; // ID do usuário (crie um)

bool botaoUbidots = false; // Variável para monitorar o estado do botão de troca de óleo no Ubidots

// Instância para o display LCD I2C
LiquidCrystal_I2C displayLCD(0x27, 16, 2); 

// Função de callback necessária para receber variáveis do Ubidots
void _callback(char *topic, byte *payload, unsigned int length) {
  int state = atoi((char *)payload);
  botaoUbidots = (state == 1);
  Serial.println(botaoUbidots ? "Botão Ubidots pressionado" : "Botão Ubidots desativado");
}

// Classe para conexão e publicação no Ubidots
class ConectorUbidots {
  private:
    Ubidots ubidots = Ubidots(TOKEN_UBIDOTS_G03, ID_CLIENTE);

  public:
    // Conecta ao Wi-Fi e inicializa o Ubidots
    void iniciar() {
      ubidots.connectToWifi(SSID_WIFI, SENHA_WIFI);
      ubidots.setCallback(_callback);
      ubidots.setup();
      ubidots.reconnect();
      ubidots.subscribeLastValue(DISPOSITIVO, BOTAO_UBIDOTS);
    }

    void conectar() {
      // Reconecta ao Ubidots caso a conexão caia
      if (!ubidots.connected()) {
        ubidots.reconnect();
        ubidots.subscribeLastValue(DISPOSITIVO, BOTAO_UBIDOTS);
      }
      ubidots.loop();
    }

    void publicar(const char *labelVariavel, float valorVariavel) {
      // Publica dados no Ubidots
      ubidots.add(labelVariavel, valorVariavel);
      ubidots.publish(DISPOSITIVO);
    }
};

// Classe para gerenciar o sensor de vibração (acelerômetro)
class SensorVibracao {
  private:
    uint8_t _pinSda, _pinScl; // Pinos de comunicação I2C
    float _ultimoValorX = 0, _ultimoValorY = 0, _ultimoValorZ = 0; // Últimos valores de aceleração
    unsigned long _ultimoRegistroVibracao = 0; // Momento da última vibração
    unsigned long _tempoLigadoInicio = 0; // Tempo em que o compressor foi ligado
    unsigned long _tempoTotalLigado = 0; // Tempo total que o compressor esteve ligado

    // Lê os dados do acelerômetro
    void _medirAceleracao(float &x, float &y, float &z) {
      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_OUT_X_MSB);
      Wire.endTransmission(false);
      Wire.requestFrom(MMA8452_ADDRESS, 6);

      if (Wire.available() == 6) {
        int16_t xInicial = (Wire.read() << 8) | Wire.read();
        int16_t yInicial = (Wire.read() << 8) | Wire.read();
        int16_t zInicial = (Wire.read() << 8) | Wire.read();

        x = (float)xInicial / 4096;
        y = (float)yInicial / 4096;
        z = (float)zInicial / 4096;
      }
    }

  public:
    SensorVibracao(uint8_t pinSda, uint8_t pinScl) : _pinSda(pinSda), _pinScl(pinScl) {}

    bool estadoCompressor = false; // Estado do compressor

    void iniciar(uint8_t faixa = 2) {
      // Inicializa o acelerômetro com o alcance configurado
      Wire.begin(_pinSda, _pinScl);
      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_CTRL_REG1);
      Wire.write(0x01);
      Wire.endTransmission();

      uint8_t _faixa = 0x00;
      if (faixa == 4) _faixa = 0x01;
      else if (faixa == 8) _faixa = 0x02;

      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_XYZ_DATA_CFG);
      Wire.write(_faixa);
      Wire.endTransmission();
    }

    bool verificarEstadoCompressor(float tolerancia = 0.5) {
      // Verifica se o compressor está vibrando com base em um limite
      float x, y, z;
      _medirAceleracao(x, y, z);

      float _diferencaX = abs(x - _ultimoValorX);
      float _diferencaY = abs(y - _ultimoValorY);
      float _diferencaZ = abs(z - _ultimoValorZ);

      // Atualiza os últimos valores com uma média ponderada
      _ultimoValorX = (_ultimoValorX * 0.9) + (x * 0.1);
      _ultimoValorY = (_ultimoValorY * 0.9) + (y * 0.1);
      _ultimoValorZ = (_ultimoValorZ * 0.9) + (z * 0.1);

      if (_diferencaX > tolerancia || _diferencaY > tolerancia || _diferencaZ > tolerancia) {
        // Detecta vibração
        if (!estadoCompressor) {
          estadoCompressor = true;
          _tempoLigadoInicio = millis();
        }
        _ultimoRegistroVibracao = millis();
        return true;
      } else if (estadoCompressor && millis() - _ultimoRegistroVibracao > 500) {
        // Se não vibrar por mais de 500ms, considera o compressor desligado
        estadoCompressor = false;
        _tempoTotalLigado += millis() - _tempoLigadoInicio;
      }
      return false;
    }

    unsigned long calcularTempoLigado() const {
      // Retorna o tempo total que o compressor esteve ligado
      if (estadoCompressor) {
        return _tempoTotalLigado + (millis() - _tempoLigadoInicio);
      }
      return _tempoTotalLigado;
    }
};

// Classe para gerenciar o sensor de temperatura
class SensorTemperatura {
  private:
    BME280I2C sensor; // Sensor BME280
    float ultimaTemperatura = 0;

  public:
    void iniciar() {
      sensor.begin();
      // Inicializa o sensor de temperatura
      if (!sensor.begin()) {
        Serial.println("Erro ao iniciar sensor de temperatura!");
      }
    }

    float medirTemperatura() {
      // Mede a temperatura
      float temperatura = sensor.temp();
      if (isnan(temperatura)) {
        Serial.println("Erro ao ler temperatura!");
        return ultimaTemperatura;
      }
      ultimaTemperatura = temperatura;
      return temperatura;
    }
};

// Classe para gerenciar o display LCD
class DisplayLCD {

  public:
    void iniciar() {
      displayLCD.init();      // Inicializa o LCD
      displayLCD.backlight();  // Liga a luz de fundo
      displayLCD.print("Iniciando...");
    }

    void exibirTemperatura(float temperatura) {
      displayLCD.clear();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Temp compressor: ");
      displayLCD.setCursor(4, 1);
      displayLCD.print(temperatura);
      displayLCD.print(" C");
    }

    void exibirTempoUsoOleo(unsigned long tempoUsoOleo) {
      displayLCD.clear();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Tempo Uso Oleo: ");
      displayLCD.setCursor(4, 1);
      displayLCD.print(tempoUsoOleo/1000);
      displayLCD.print(" s");
    }

    void exibirErro() {
      displayLCD.clear();
      displayLCD.setCursor(0, 1);
      displayLCD.print("Erro no sensor!");
    }
};


// Classe principal que gerencia a máquina compressor
class DispositivoCompressor {
  private:
    SensorVibracao sensorVibracao;
    SensorTemperatura sensorTemperatura;
    ConectorUbidots ubidots;
    DisplayLCD display;

    unsigned long _tempoUltimoRelatorio = 0; // Controle de intervalo de relatórios
    unsigned long _tempoIntervaloRelatorios = 2000; // Intervalo para envio de dados
    unsigned long _tempoUltimaTrocaOleo = 0; // Tempo desde a última troca de óleo
    unsigned long _tempoLimiteUsoOleo = 10000; // Intervalo recomendado para troca de óleo

    float _limiteTemperatura = 50.0; // Limite de temperatura

    bool _trocaOleoNecessaria = false;

    uint8_t _pinLEDVerde, _pinLEDVermelho, _pinLEDAmarelo; // Pinos dos LEDs de status
    uint8_t _pinBotaoTrocaOleo; // Pino do botão para troca de óleo

    void _checarTrocaOleo() {
      unsigned long _tempoAtual = millis();
      unsigned long _tempoAposUltimaTroca = _tempoAtual - _tempoUltimaTrocaOleo;

      if (digitalRead(_pinBotaoTrocaOleo) == HIGH || botaoUbidots == true) {
        botaoUbidots = false;
        _tempoUltimaTrocaOleo = _tempoAtual;
        _trocaOleoNecessaria = false;
        digitalWrite(_pinLEDAmarelo, LOW);
        Serial.println("Troca de óleo realizada.");
      }

      if (_tempoAposUltimaTroca > _tempoLimiteUsoOleo) {
        _trocaOleoNecessaria = true;
        digitalWrite(_pinLEDAmarelo, HIGH);
        Serial.println("Troca de óleo necessária!");
      }
    }

    void _checarSuperAquecimento(float temperatura) {
      if (temperatura > _limiteTemperatura) {
        digitalWrite(_pinLEDVermelho, HIGH);
      } else {
        digitalWrite(_pinLEDVermelho, LOW);
      }
    }

  public:
    DispositivoCompressor(uint8_t pinSda, uint8_t pinScl, uint8_t pinBotaoTrocaOleo, 
                      uint8_t pinLEDVerde, uint8_t pinLEDVermelho, uint8_t pinLEDAmarelo)
      : sensorVibracao(pinSda, pinScl), _pinBotaoTrocaOleo(pinBotaoTrocaOleo),
        _pinLEDVerde(pinLEDVerde), _pinLEDVermelho(pinLEDVermelho), _pinLEDAmarelo(pinLEDAmarelo) {}

    void iniciar() {

      pinMode(_pinLEDVerde, OUTPUT);
      pinMode(_pinLEDVermelho, OUTPUT);
      pinMode(_pinLEDAmarelo, OUTPUT);

      pinMode(_pinBotaoTrocaOleo, INPUT);

      Serial.begin(115200);

      sensorVibracao.iniciar();
      sensorTemperatura.iniciar();
      display.iniciar();
      ubidots.iniciar();

      _tempoUltimaTrocaOleo = millis();
    }

    void operar() {
      unsigned long currentMillis = millis();
      if (currentMillis - _tempoUltimoRelatorio >= _tempoIntervaloRelatorios) {
        _tempoUltimoRelatorio = currentMillis;

        bool _estadoCompressor = sensorVibracao.verificarEstadoCompressor();
        float _temperatura = sensorTemperatura.medirTemperatura();
        unsigned long _tempoLigado = sensorVibracao.calcularTempoLigado();

        if (!isnan(_temperatura)) {
          display.exibirTemperatura(_temperatura); // Exibe a temperatura
          display.exibirTempoUsoOleo(_tempoLigado);  // Exibe o tempo de uso do óleo
        } else {
          display.exibirErro(); // Exibe mensagem de erro
        }

        ubidots.conectar();
        ubidots.publicar(TEMPO_LIGADO, _tempoLigado / 1000);
        ubidots.publicar(TEMPERATURA, _temperatura);
        ubidots.publicar(ESTADO_COMPRESSOR, sensorVibracao.estadoCompressor);
        ubidots.publicar(ALERTA_TROCA_OLEO, _trocaOleoNecessaria);

        _checarTrocaOleo();
        _checarSuperAquecimento(_temperatura);
      }
    }
};


// Instância do compressor
DispositivoCompressor dispositivo(21, 22, 34, 27, 26, 14);

void setup() {
  dispositivo.iniciar();
}

void loop() {
  // Loop principal
  dispositivo.operar();
}