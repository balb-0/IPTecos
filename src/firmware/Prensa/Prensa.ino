#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include "UbidotsEsp32Mqtt.h"

// Configurações do Ubidots
const char *TOKEN_UBIDOTS_G03 = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo";
const char *SSID_WIFI = "Inteli.Iot";
const char *SENHA_WIFI = "@Intelix10T#";
const char *LABEL_DISPOSITIVO = "sensor_prensa_g03";
const char *DISTANCIA = "distancia_g03";
const char *ESTADO_PRENSA = "estado_prensa_g03";
const char *ALERTA_TROCA_OLEO = "precisa_lubrificar_prensa_g03";
const char *BUTTON_VARIABLE = "botao_registra_lubrificacao_prensa_g03";
const char *ID_CLIENTE = "carbone";
bool botaoUbidots = false;

// Configuração do LCD
LiquidCrystal_I2C displayLCD(0x27, 16, 2);

// Função de callback para o MQTT
void _callback(char *topic, byte *payload, unsigned int length) {
  int state = atoi((char *)payload); // Conversão direta
  botaoUbidots = (state == 1);
  Serial.println(botaoUbidots ? "Botão Ubidots pressionado" : "Botão Ubidots desativado");
}

// Classe UbidotsConnector
class ConectorUbidots {
  private:
    Ubidots ubidots = Ubidots(TOKEN_UBIDOTS_G03, ID_CLIENTE);

  public:
    void iniciar() {
      ubidots.connectToWifi(SSID_WIFI, SENHA_WIFI);
      ubidots.setCallback(_callback);
      ubidots.setup();
      ubidots.reconnect();
      ubidots.subscribeLastValue(LABEL_DISPOSITIVO, BUTTON_VARIABLE);
    }

    void conectar() {
      if (!ubidots.connected()) {
        ubidots.reconnect();
        ubidots.subscribeLastValue(LABEL_DISPOSITIVO, BUTTON_VARIABLE);
      }
      ubidots.loop();
    }

    void publicar(const char *variableLabel, float value) {
      ubidots.add(variableLabel, value);
      ubidots.publish(LABEL_DISPOSITIVO);
    }
};

// Classe SensorDist
class SensorDistancia {
  private:
    int8_t _pinEcho;
    int8_t _pinTrig;

  public:
    SensorDistancia(int8_t pinEcho, int8_t pinTrig) : _pinEcho(pinEcho), _pinTrig(pinTrig) {
      pinMode(_pinTrig, OUTPUT);
      pinMode(_pinEcho, INPUT);
    }

    float medirDistancia() {
      digitalWrite(_pinTrig, LOW);
      delayMicroseconds(2);
      digitalWrite(_pinTrig, HIGH);
      delayMicroseconds(10);
      digitalWrite(_pinTrig, LOW);
      unsigned long duracao = pulseIn(_pinEcho, HIGH);
      unsigned long distancia = duracao * 0.034 / 2;

      return distancia;
    }
};

// Classe DisplayLCD
class DisplayLCD {
  public:
    void iniciar() {
      displayLCD.init();
      displayLCD.backlight();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Iniciando...");
    }

    void exibirDistancia(float distancia) {
      displayLCD.clear();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Dist prensa: ");
      displayLCD.setCursor(4, 1);
      displayLCD.print(distancia);
      displayLCD.print(" cm");
    }

    void exibirTempoOleo(unsigned long tempoUsoOleo) {
      displayLCD.clear();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Tempo Uso Oleo: ");
      displayLCD.setCursor(4, 1);
      displayLCD.print(tempoUsoOleo / 1000);
      displayLCD.print(" s");
    }

    void exibirErro() {
      displayLCD.clear();
      displayLCD.setCursor(0, 1);
      displayLCD.print("Erro no sensor!");
    }
};

class DispositivoPrensa {
  private:
    SensorDistancia sensor;
    ConectorUbidots ubidots;
    DisplayLCD display;

    uint8_t _pinLEDVerde, _pinLEDVermelho, _pinLEDAmarelo, _pinBotao;

    unsigned long _tempoInicial, _tempoUsoOleo;
    const unsigned long _tempoLimiteUsoOleo = 30000;
    bool _estadoPrensa;

    // Variáveis de controle para a atualização do LCD
    unsigned long _tempoUltimaAtualizacaoLCD = 0;
    const unsigned long _tempoExibicaoLCD = 2000;
    unsigned long _tempoUltimaExibicaoDisplay = 0;
    bool _mostrarTempoUsoOleo = true; // Alternar entre tempo de óleo e distância

    void _atualizarLEDs() {
      digitalWrite(_pinLEDVermelho, !_estadoPrensa);
      digitalWrite(_pinLEDVerde, _estadoPrensa);
      digitalWrite(_pinLEDAmarelo, _tempoUsoOleo >= _tempoLimiteUsoOleo);
    }

    void _calcularTempoUsoOleo() {
      if (_estadoPrensa) {
        _tempoUsoOleo = millis() - _tempoInicial;
      }
    }

    void _registrarTrocaOleo() {
      _tempoInicial = millis();
      _tempoUsoOleo = 0;
      botaoUbidots = false;
      Serial.println("Troca de óleo registrada!");
    }

    void _verificarBotao() {
      if (digitalRead(_pinBotao) == HIGH || botaoUbidots) {
        _registrarTrocaOleo();
      }
    }


  public:
    DispositivoPrensa(int pinEcho, int pinTrig, uint8_t pinLEDVerde, uint8_t pinLEDVermelho, uint8_t pinLEDAmarelo, uint8_t pinBotao)
      : sensor(pinEcho, pinTrig), _pinLEDVerde(pinLEDVerde), _pinLEDVermelho(pinLEDVermelho),
        _pinLEDAmarelo(pinLEDAmarelo), _pinBotao(pinBotao), _estadoPrensa(false), _tempoUsoOleo(0) {}

    void iniciar() {
      pinMode(_pinLEDVerde, OUTPUT);
      pinMode(_pinLEDVermelho, OUTPUT);
      pinMode(_pinLEDAmarelo, OUTPUT);
      pinMode(_pinBotao, INPUT_PULLUP);

      display.iniciar();
      ubidots.iniciar();
      _tempoInicial = millis();
    }

    void operar() {
      unsigned long tempoAtual = millis();
      float distancia = sensor.medirDistancia();
      _estadoPrensa = distancia <= 50;

      ubidots.conectar();

      if (tempoAtual - _tempoUltimaAtualizacaoLCD >= _tempoExibicaoLCD) {
        _tempoUltimaAtualizacaoLCD = tempoAtual; // Atualiza o tempo da última atualização

        // Alternar entre mostrar o tempo de óleo e a distância
        if (tempoAtual - _tempoUltimaExibicaoDisplay >= _tempoExibicaoLCD) {
          _tempoUltimaExibicaoDisplay = tempoAtual; // Atualiza o tempo da última alternância

          if (_mostrarTempoUsoOleo) {
            display.exibirTempoOleo(_tempoUsoOleo);
          } else {
            display.exibirDistancia(distancia);
          }

          // Alterna entre mostrar o tempo de óleo e a distância
          _mostrarTempoUsoOleo = !_mostrarTempoUsoOleo;
        }
      }

      ubidots.publicar(DISTANCIA, distancia);
      ubidots.publicar(ESTADO_PRENSA, _estadoPrensa);

      if (_tempoUsoOleo >= _tempoLimiteUsoOleo) {
        ubidots.publicar(ALERTA_TROCA_OLEO, 1);
      } else {
        ubidots.publicar(ALERTA_TROCA_OLEO, 0);
      };

      _calcularTempoUsoOleo();
      _verificarBotao();
      _atualizarLEDs();
    }
};

// Instâncias globais
DispositivoPrensa dispositivo(18, 17, 25, 26, 14, 34);

void setup() {
  dispositivo.iniciar();
}

void loop() {
  dispositivo.operar();
}
