#include <WiFi.h>
#include "UbidotsEsp32Mqtt.h"

class UbidotsConnector {
  private:
    const char *UBIDOTS_TOKEN = "BBUS-8BejMhII1GlD8t674oErTtbaaIvcdV";  // Ubidots token
    const char *WIFI_SSID = "Boa Noite";      // Wi-Fi SSID
    const char *WIFI_PASS = "imseeingyou";    // Wi-Fi password
    const char *DEVICE_LABEL = "sensor_prensa_g03";   // Device label on Ubidots
    const char *VARIABLE_LABEL1 = "distancia"; // Variable label on Ubidots

    Ubidots ubidots = Ubidots(UBIDOTS_TOKEN);

    long delayTime = 1000;   // Initial delay time (1 second)

    // Static callback function
    static void callback(char *topic, byte *payload, unsigned int length) {
      Serial.print("Mensagem recebida [");
      Serial.print(topic);
      Serial.print("] ");
      
      String message;
      for (int i = 0; i < length; i++) {
        message += (char)payload[i];
      }
      
      // Convert the received message to an integer for delay
      int newDelay = message.toInt();
      if (newDelay > 0) { // Check if the value is valid
        Serial.print("Novo tempo de delay: ");
        Serial.print(newDelay);
        Serial.println(" ms");
      } else {
        Serial.println("Erro: Valor recebido não é um número válido");
      }
    }

  public:
    UbidotsConnector() {}

    void iniciar() {
      // ubidots.setDebug(true);          // Enable debug messages
      ubidots.connectToWifi(WIFI_SSID, WIFI_PASS); // Connect to Wi-Fi
      ubidots.setCallback(callback);    // Set the static callback function
      ubidots.setup();
      ubidots.reconnect();
      
      // Subscribe to the last value of the variable on Ubidots
      ubidots.subscribeLastValue(DEVICE_LABEL, VARIABLE_LABEL1);
    }

    void conectar() 
    {
      // Reconnect if the connection drops
      if (!ubidots.connected()) 
      {
        ubidots.reconnect();
      }
      ubidots.loop();
    }

    void publicarVariavel(uint8_t variavel)
    {
      ubidots.add(VARIABLE_LABEL1, variavel);  // Insert your variable Labels and the value to be sent
      ubidots.publish(DEVICE_LABEL);
    }
};

// Button class
class Botao {
private:
  int8_t _pin;
  bool _estadoAtual;
  int8_t _ultimoEstado;

public:
  Botao(int8_t numPin) {
    _pin = numPin;
    pinMode(_pin, INPUT);
    _estadoAtual = false;
    _ultimoEstado = LOW;
  }

  int atualiza_on_off() {
    int8_t leitura = digitalRead(_pin);
    if (leitura == HIGH && _ultimoEstado == LOW) {
      alternaEstado();
    }
    _ultimoEstado = leitura;
    return _ultimoEstado;
  }

  void alternaEstado() {
    _estadoAtual = !_estadoAtual;
    if (_estadoAtual) {
      Serial.println(F("Ligando Máquina\n"));
    } else {
      Serial.println(F("Desligando Máquina\n"));
    }
  }

  int estado_botao() {
    int8_t leitura_atual = digitalRead(_pin);
    return leitura_atual;
  }
};

// Time counting function
bool contadorTempo(unsigned long tempoDesejado, bool &contagemAtiva, unsigned long &inicioContagem) {
  if (!contagemAtiva) {
    inicioContagem = millis();
    contagemAtiva = true;
  }
  if (millis() - inicioContagem >= tempoDesejado) {
    return true;
  }
  return false;
}

// Distance sensor class
class SensorDistancia {
private:
  int8_t _pinEcho;
  int8_t _pinTrig;

public:
  SensorDistancia(int8_t numPinEcho, int8_t numPinTrig) {
    _pinEcho = numPinEcho;
    _pinTrig = numPinTrig;
    pinMode(_pinTrig, OUTPUT);
    pinMode(_pinEcho, INPUT);
  };

  uint8_t medirDistancia() {
    digitalWrite(_pinTrig, LOW);
    delayMicroseconds(2);
    digitalWrite(_pinTrig, HIGH);
    delayMicroseconds(10);
    digitalWrite(_pinTrig, LOW);
    unsigned long duration = pulseIn(_pinEcho, HIGH);
    float distance = duration * 0.034 / 2;
    return distance;
  }
};

// Machine press class
class PrensaMaquina {
private:
  SensorDistancia sensor_distancia;
  Botao botaoLubrificante;
  uint _tempoDaTrocaDeLubrificante;
  uint8_t _atualDist;
  uint8_t _ultimaDist;
  bool _contagem2SegAtiva;
  bool _contagem5MinAtiva;
  bool _maquinaDesligada;
  unsigned long _inicioContagem2Seg;
  unsigned long _inicioContagem5Min;
  unsigned long _inicioLigada;
  unsigned long _tempoTotalLigada;
  bool _estadoMaquina;
  uint _tempoUsoLubrificante;
  bool _lubrificouUmaVez;
  uint _ultimaTroca;
  int8_t _pinLedAlerta;

public:
  PrensaMaquina(int pinEcho, int pinTrig, int numPin, int pinLedAlerta)
    : sensor_distancia(pinEcho, pinTrig), botaoLubrificante(numPin) {
    _ultimaDist = sensor_distancia.medirDistancia();
    _contagem2SegAtiva = false;
    _contagem5MinAtiva = false;
    _maquinaDesligada = true;
    _tempoTotalLigada = 0;
    _inicioLigada = 0;
    _tempoDaTrocaDeLubrificante = 30000;
    _lubrificouUmaVez = false;
    _pinLedAlerta = pinLedAlerta;
    pinMode(_pinLedAlerta, OUTPUT);
  }

  bool estadoMaquina() {
    _atualDist = sensor_distancia.medirDistancia();
    if (_maquinaDesligada) {
      if (_atualDist != _ultimaDist) {
        _estadoMaquina = true;
        _maquinaDesligada = false;
        _contagem5MinAtiva = false;
        _inicioLigada = millis();
        return true;
      } else {
        _estadoMaquina = false;
        return false;
      }
    }
    if (contadorTempo(2000, _contagem2SegAtiva, _inicioContagem2Seg)) {
      _ultimaDist = _atualDist;
    }
    if (_atualDist == _ultimaDist) {
      if (!_contagem5MinAtiva) {
        _contagem5MinAtiva = true;
        _inicioContagem5Min = millis();
      }
      if (contadorTempo(10000, _contagem5MinAtiva, _inicioContagem5Min)) {
        _maquinaDesligada = true;
        _estadoMaquina = false;
        _tempoTotalLigada += millis() - _inicioLigada;
        return false;
      }
    } else {
      _contagem5MinAtiva = false;
    }
    _estadoMaquina = true;
    return true;
  }

  void tempoLigada() {
    if (_estadoMaquina) {
      _tempoTotalLigada += millis() - _inicioLigada;
      _inicioLigada = millis();
    }
  }

  void lubrificaPrensa() {
    if (botaoLubrificante.estado_botao() == HIGH) {
      _lubrificouUmaVez = true;
      _ultimaTroca = _tempoTotalLigada;
    }

    if (_lubrificouUmaVez) {
      _tempoUsoLubrificante = _tempoTotalLigada - _ultimaTroca;
    } else {
      _tempoUsoLubrificante = _tempoTotalLigada;
    }

    if (_tempoUsoLubrificante >= _tempoDaTrocaDeLubrificante) {
      static unsigned long ultimaMedida = 0;
      digitalWrite(_pinLedAlerta, HIGH);
      
      if (millis() - ultimaMedida >= 2000) {
        Serial.print("Lubrifique a prensa agora! \n");
        Serial.print("O tempo de Uso do lubrificante já ultrapassou em: ");
        Serial.print((_tempoUsoLubrificante / 1000) - 30);
        Serial.print(" segundos \n");
      }
    } else {
      static unsigned long ultimaMedida = 0;
      digitalWrite(_pinLedAlerta, LOW);
      if (millis() - ultimaMedida >= 2000) {
        ultimaMedida = millis();
        Serial.print("Tempo atual de uso do lubrificante: ");
        Serial.print(_tempoUsoLubrificante / 1000);
        Serial.print(" segundos \n");
      }
    }
  }
};

SensorDistancia sensorUltrassonico(18, 17);
PrensaMaquina prensa(18, 17, 34, 14);
UbidotsConnector ubidots;

void setup() {
  Serial.begin(115200);
  ubidots.iniciar();
}

void loop() {
  uint8_t distancia = sensorUltrassonico.medirDistancia();

  ubidots.conectar();
  ubidots.publicarVariavel(distancia);
  Serial.print("Distancia: ");
  Serial.print(distancia);
  Serial.print(" cm\n");
  prensa.estadoMaquina();
  prensa.tempoLigada();
  prensa.lubrificaPrensa();
  delay(1000);
}
