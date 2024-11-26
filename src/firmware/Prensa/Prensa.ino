#include <LiquidCrystal_I2C.h>
#include <Wire.h>  // Biblioteca para comunicação I2C
#include <WiFi.h>
#include "UbidotsEsp32Mqtt.h"

// Configurações da plataforma Ubidots
const char *UBIDOTS_TOKEN = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo"; // Token de autenticação Ubidots
const char *WIFI_SSID = "Inteli.Iot"; // Nome da rede Wi-Fi
const char *WIFI_PASS = "@Intelix10T#"; // Senha da rede Wi-Fi
const char *DEVICE_LABEL = "sensor_prensa_g03"; // Rótulo do dispositivo no Ubidots
const char *VARIABLE_LABEL1 = "distancia_g03"; // Variável para distância
const char *VARIABLE_LABEL2 = "estado_prensa_g03"; // Variável para estado do compressor (ligado/desligado)
const char *VARIABLE_LABEL3 = "precisa_lubrificar_prensa_g03"; // Variável para alertar a necessidade de troca de óleo
const char *BUTTON_VARIABLE = "botao_registra_lubrificacao_prensa_g03"; // Variável que indica quando o óleo foi trocado
const char *CLIENT_ID = "carbone";
bool botaoUbidots = false;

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

// Configuração do LCD: Endereço I2C, colunas e linhas
LiquidCrystal_I2C lcd(0x27, 16, 2); // Substitua 0x27 pelo endereço correto do seu LCD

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

UbidotsConnector ubidots;

// criando a classe botão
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
// Função de millis()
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
// criando a classe do sensor de distancia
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
// classe da prensa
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
    if (botaoLubrificante.estado_botao() == HIGH || botaoUbidots == true) {
      _lubrificouUmaVez = true;
      ubidots.publicar(VARIABLE_LABEL3, false);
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
        ubidots.publicar(VARIABLE_LABEL3, true);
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
  int tempoUsoLubrificante(){
    return _tempoUsoLubrificante;
  }
};

SensorDistancia sensorUltrassonico(18, 17);
PrensaMaquina prensa(18, 17, 34, 14);

void setup() {
  Wire.begin();
  Serial.begin(9600);
  lcd.begin(16, 2); // Ajuste os valores conforme seu LCD
  lcd.backlight();
  lcd.print("Iniciando...");
  ubidots.iniciar();
  pinMode(25, OUTPUT);
  pinMode(26, OUTPUT);
}

void loop() {
  static unsigned long lastReadTime = 0; // Controle da leitura dos sensores
  static unsigned long tempoDisplay = 0; // Controle da alternância do display
  static bool verEstado = true;          // Estado alternante
  const unsigned long readInterval = 1000;       // Intervalo de leitura
  const unsigned long intervaloDisplay = 5000;   // Alternância de exibição a cada 5 segundos
  unsigned long currentMillis = millis();

  ubidots.conectar();

  // Atualiza o estado da prensa
  prensa.lubrificaPrensa();
  // Alterna entre exibir estado da máquina e tempo de uso do óleo
  if (currentMillis - tempoDisplay >= intervaloDisplay) {
    tempoDisplay = currentMillis;
    verEstado = !verEstado; // Alterna o estado do display
  }
  // Lê sensores e atualiza o LCD a cada intervalo
  if (currentMillis - lastReadTime >= readInterval) {
    lastReadTime = currentMillis;
    lcd.clear();
    if (verEstado) {
      // Exibe o estado da máquina e a distância
      int8_t distancia = sensorUltrassonico.medirDistancia();
      ubidots.publicar(VARIABLE_LABEL1, distancia);
      if (prensa.estadoMaquina()) {
        lcd.setCursor(0, 0);
        lcd.print("Estado: Ligada");
        lcd.setCursor(0, 1);
        lcd.print("Dist: ");
        lcd.print(distancia);
        lcd.print(" cm");
        Serial.println("Estado da Máquina: Ligada");
        Serial.print("Distância: ");
        Serial.print(distancia);
        Serial.println(" cm");
         digitalWrite(25, HIGH);  // LED verde desligado
        digitalWrite(26, LOW); // LED vermelho ligado
      } else {
        lcd.setCursor(0, 0);
        lcd.print("Estado: Desl.");
        lcd.setCursor(0, 1);
        lcd.print("Dist: ");
        lcd.print(distancia);
        lcd.print(" cm");
        Serial.println("Estado da Máquina: Desligada");
        Serial.print("Distância: ");
        Serial.print(distancia);
        Serial.println(" cm");
        digitalWrite(25, LOW);  // LED verde desligado
        digitalWrite(26, HIGH); // LED vermelho ligado
      }
    } else {
      // Exibe o tempo de uso do óleo
      uint tempoUsoLubrificante = prensa.tempoUsoLubrificante();
      lcd.setCursor(0, 0);
      lcd.print("Tempo Uso Oleo:");
      lcd.setCursor(4, 1);
      lcd.print(tempoUsoLubrificante / 1000); // Exibe em segundos
      lcd.print(" seg");
      Serial.print("Tempo de uso do óleo: ");
      Serial.print(tempoUsoLubrificante / 1000);
      Serial.println(" segundos");
    }
    // Atualiza o tempo total ligada
    prensa.tempoLigada();
  }

  ubidots.publicar(VARIABLE_LABEL2, prensa.estadoMaquina());
}