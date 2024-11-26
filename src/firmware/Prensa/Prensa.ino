#include <LiquidCrystal_I2C.h>
#include <Wire.h>  // Biblioteca para comunicação I2C
#include <WiFi.h>
#include "UbidotsEsp32Mqtt.h"

// Ubidots configurations
const char *UBIDOTS_TOKEN = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo";
const char *WIFI_SSID = "Inteli.Iot";
const char *WIFI_PASS = "@Intelix10T#";
const char *DEVICE_LABEL = "sensor_prensa_g03";
const char *VARIABLE_LABEL1 = "distancia_g03";
const char *VARIABLE_LABEL2 = "estado_prensa_g03";
const char *VARIABLE_LABEL3 = "precisa_lubrificar_prensa_g03";
const char *BUTTON_VARIABLE = "botao_registra_lubrificacao_prensa_g03";
const char *CLIENT_ID = "carbone";
bool botaoUbidots = false;

// LCD configuration
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Callback function for MQTT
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

// UbidotsConnector class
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

// SensorDist class
class SensorDist {
  private:
    int8_t pinEcho;
    int8_t pinTrig;

  public:
    SensorDist(int8_t echoPin, int8_t trigPin) : pinEcho(echoPin), pinTrig(trigPin) {
        pinMode(pinTrig, OUTPUT);
        pinMode(pinEcho, INPUT);
    }

    uint8_t medirDistancia() {
        digitalWrite(pinTrig, LOW);
        delayMicroseconds(2);
        digitalWrite(pinTrig, HIGH);
        delayMicroseconds(10);
        digitalWrite(pinTrig, LOW);
        unsigned long duration = pulseIn(pinEcho, HIGH);
        return duration * 0.034 / 2;  // Distance in cm
    }
};

class DisplayLCD {

  public:
    void iniciar() {
      lcd.begin(16, 2);      // Inicializa o LCD
      lcd.backlight();  // Liga a luz de fundo
      lcd.print("Iniciando...");
    }

    void exibirDistancia(float distancia) {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Dist prensa: ");
        lcd.setCursor(4, 1);
        lcd.print(distancia);
        lcd.print(" cm");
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

// PrensaMaquina class
class PrensaMaquina {
  private:
    SensorDist sensor;
    UbidotsConnector ubidots;
    DisplayLCD display;
    uint8_t pinLedVerde, pinLedVermelho, pinBotao;

    unsigned long lastReadTime;
    unsigned long tempoTotalLigada, inicioLigada;
    unsigned long tempoUsoLubrificante, ultimaTroca;
    const unsigned long intervaloLeitura = 1000;       // Intervalo de leitura do sensor
    const unsigned long tempoTrocaLubrificante = 30000; // Tempo para troca de óleo (em ms)
    bool estadoMaquina, maquinaDesligada, lubrificouUmaVez;
    bool botaoPressionado;

    void atualizarEstadoMaquina(uint8_t distancia) {
        estadoMaquina = (distancia <= 10); // Define estado da máquina baseado na distância
    }

    void calcularTempoLigada() {
        if (estadoMaquina && maquinaDesligada) {
            inicioLigada = millis();
            maquinaDesligada = false;
        } else if (!estadoMaquina && !maquinaDesligada) {
            tempoTotalLigada += millis() - inicioLigada;
            maquinaDesligada = true;
        }
    }

    void atualizarTempoUsoOleo() {
        if (lubrificouUmaVez) {
            tempoUsoLubrificante = tempoTotalLigada - ultimaTroca;
        } else {
            tempoUsoLubrificante = tempoTotalLigada;
        }

        if (botaoUbidots) { // Reset de tempo de óleo caso botão Ubidots seja pressionado
            registrarTrocaOleo();
        }
    }

    void verificarBotao() {
        bool botaoAtual = digitalRead(pinBotao) == LOW; // LOW significa que o botão foi pressionado
        if (botaoAtual && !botaoPressionado) {
            registrarTrocaOleo();
        }
        botaoPressionado = botaoAtual;
    }

    void registrarTrocaOleo() {
        lubrificouUmaVez = true;
        ultimaTroca = tempoTotalLigada;
        botaoUbidots = false; // Reseta o estado do botão Ubidots caso tenha sido usado
        Serial.println("Troca de óleo registrada!");
    }

  public:
    PrensaMaquina(int pinEcho, int pinTrig, uint8_t ledVerde, uint8_t ledVermelho, uint8_t botao) 
      : sensor(pinEcho, pinTrig), pinLedVerde(ledVerde), pinLedVermelho(ledVermelho), pinBotao(botao),
        estadoMaquina(false), maquinaDesligada(true), lubrificouUmaVez(false), tempoTotalLigada(0),
        inicioLigada(0), tempoUsoLubrificante(0), ultimaTroca(0), lastReadTime(0), botaoPressionado(false) {}

    void iniciar() {
        // Configuração inicial dos pinos e classes auxiliares
        pinMode(pinLedVerde, OUTPUT);
        pinMode(pinLedVermelho, OUTPUT);
        pinMode(pinBotao, INPUT_PULLUP); // Configura botão como entrada com resistor de pull-up
        ubidots.iniciar();
        display.iniciar();
        Serial.begin(115200);
        display.exibirDistancia(0); // Mostra mensagem inicial no LCD
    }

    void operar() {
        unsigned long currentMillis = millis();
        ubidots.conectar(); // Verifica e mantém a conexão com o Ubidots

        // Leitura do sensor em intervalos definidos
        if (currentMillis - lastReadTime >= intervaloLeitura) {
            lastReadTime = currentMillis;
            uint8_t distancia = sensor.medirDistancia();

            // Checagem do sensor e envio de dados ao Ubidots
            if (distancia > 0 && distancia < 500) { // Distância válida
                ubidots.publicar(VARIABLE_LABEL1, distancia);
                atualizarEstadoMaquina(distancia);
                display.exibirDistancia(distancia);

                if (estadoMaquina) {
                    digitalWrite(pinLedVerde, HIGH);
                    digitalWrite(pinLedVermelho, LOW);
                    calcularTempoLigada();
                } else {
                    digitalWrite(pinLedVerde, LOW);
                    digitalWrite(pinLedVermelho, HIGH);
                }
            } else { // Distância inválida
                display.exibirErro();
            }

            // Atualização do tempo de uso do óleo
            atualizarTempoUsoOleo();

            // Verificação de necessidade de troca de óleo
            if (tempoUsoLubrificante >= tempoTrocaLubrificante) {
                display.exibirTempoOleo(tempoUsoLubrificante);
                ubidots.publicar(VARIABLE_LABEL3, 1); // Precisa trocar o óleo
            } else {
                ubidots.publicar(VARIABLE_LABEL3, 0); // Não precisa trocar o óleo
            }
        }

        // Verifica botão físico
        verificarBotao();
    }
};

// Global instances
UbidotsConnector ubidots;
PrensaMaquina prensa(5, 18, 13, 12, 4);

void setup() {
    prensa.iniciar();
}

void loop() {
    prensa.operar();
}
