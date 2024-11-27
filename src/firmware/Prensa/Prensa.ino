#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include "UbidotsEsp32Mqtt.h"

// Configurações do Ubidots
const char *TOKEN_UBIDOTS_G03 = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo";
const char *SSID_WIFI = "Inteli.Iot";
const char *SENHA_WIFI = "@Intelix10T#";
const char *LABEL_DISPOSITIVO = "sensor_prensa_g03";
const char *VARIABLE_LABEL1 = "distancia_g03";
const char *VARIABLE_LABEL2 = "estado_prensa_g03";
const char *VARIABLE_LABEL3 = "precisa_lubrificar_prensa_g03";
const char *BUTTON_VARIABLE = "botao_registra_lubrificacao_prensa_g03";
const char *CLIENT_ID = "carbone";
bool botaoUbidots = false;

// Configuração do LCD
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Função de callback para o MQTT
void callback(char *topic, byte *payload, unsigned int length) {
    int state = atoi((char *)payload); // Conversão direta
    botaoUbidots = (state == 1);
    Serial.println(botaoUbidots ? "Botão pressionado via Ubidots" : "Botão desativado via Ubidots");
}

// Classe UbidotsConnector
class UbidotsConnector {
  private:
    Ubidots ubidots = Ubidots(TOKEN_UBIDOTS_G03, CLIENT_ID);

  public:
    void iniciar() {
        ubidots.connectToWifi(SSID_WIFI, SENHA_WIFI);
        ubidots.setCallback(callback);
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
class SensorDist {
  private:
    int8_t pinEcho;
    int8_t pinTrig;

  public:
    SensorDist(int8_t echoPin, int8_t trigPin) : pinEcho(echoPin), pinTrig(trigPin) {
        pinMode(pinTrig, OUTPUT);
        pinMode(pinEcho, INPUT);
    }

    float medirDistancia() {
        digitalWrite(pinTrig, LOW);
        delayMicroseconds(2);
        digitalWrite(pinTrig, HIGH);
        delayMicroseconds(10);
        digitalWrite(pinTrig, LOW);
        unsigned long duration = pulseIn(pinEcho, HIGH);
        return duration * 0.034 / 2; // Distância em cm
    }
};

// Classe DisplayLCD
class DisplayLCD {
  public:
    void iniciar() {
        lcd.init();
        lcd.backlight();
        lcd.setCursor(0, 0);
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
        lcd.print(tempoUsoOleo / 1000);
        lcd.print(" s");
    }

    void exibirErro() {
        lcd.clear();
        lcd.setCursor(0, 1);
        lcd.print("Erro no sensor!");
    }
};

// Classe PrensaMaquina
// Classe PrensaMaquina
class PrensaMaquina {
  private:
    SensorDist sensor;
    UbidotsConnector ubidots;
    DisplayLCD display;
    uint8_t pinLedVerde, pinLedVermelho, pinLedAmarelo, pinBotao;

    unsigned long inicioLigada, ultimaTroca, tempoUsoLubrificante;
    const unsigned long tempoTrocaLubrificante = 30000;
    bool estadoMaquina;

    // Variáveis de controle para a atualização do LCD
    unsigned long ultimaAtualizacaoLCD = 0;
    const unsigned long intervaloLCD = 2000; // 1000ms = 1 segundo
    unsigned long ultimaAlternanciaDisplay = 0;
    bool mostrarTempoOleo = true; // Alternar entre tempo de óleo e distância
    const unsigned long intervaloAlternancia = 1000; // 1 segundo

    void atualizarLeds() {
        digitalWrite(pinLedVermelho, !estadoMaquina);
        digitalWrite(pinLedVerde, estadoMaquina);
        digitalWrite(pinLedAmarelo, tempoUsoLubrificante >= tempoTrocaLubrificante);
    }

    void calcularTempoOleo() {
        if (estadoMaquina) {
            tempoUsoLubrificante = millis() - inicioLigada;
        }
    }

    void verificarBotao() {
        if (digitalRead(pinBotao) == HIGH || botaoUbidots) {
            registrarTrocaOleo();
        }
    }

    void registrarTrocaOleo() {
        inicioLigada = millis();
        tempoUsoLubrificante = 0;
        botaoUbidots = false;
        Serial.println("Troca de óleo registrada!");
    }

  public:
    PrensaMaquina(int pinEcho, int pinTrig, uint8_t ledVerde, uint8_t ledVermelho, uint8_t ledAmarelo, uint8_t botao)
        : sensor(pinEcho, pinTrig), pinLedVerde(ledVerde), pinLedVermelho(ledVermelho),
          pinLedAmarelo(ledAmarelo), pinBotao(botao), estadoMaquina(false), tempoUsoLubrificante(0) {}

    void iniciar() {
        pinMode(pinLedVerde, OUTPUT);
        pinMode(pinLedVermelho, OUTPUT);
        pinMode(pinLedAmarelo, OUTPUT);
        pinMode(pinBotao, INPUT_PULLUP);
        display.iniciar();
        ubidots.iniciar();
        inicioLigada = millis();
    }

    void operar() {
        unsigned long agora = millis();
        ubidots.conectar();

        // Atualizar o display apenas a cada 1 segundo
        if (agora - ultimaAtualizacaoLCD >= intervaloLCD) {
            ultimaAtualizacaoLCD = agora; // Atualiza o tempo da última atualização

            // Alternar entre mostrar o tempo de óleo e a distância
            if (agora - ultimaAlternanciaDisplay >= intervaloAlternancia) {
                ultimaAlternanciaDisplay = agora; // Atualiza o tempo da última alternância

                if (mostrarTempoOleo) {
                    display.exibirTempoOleo(tempoUsoLubrificante);
                } else {
                    float distancia = sensor.medirDistancia();
                    display.exibirDistancia(distancia);
                }

                // Alterna entre mostrar o tempo de óleo e a distância
                mostrarTempoOleo = !mostrarTempoOleo;
            }
        }

        float distancia = sensor.medirDistancia();
        ubidots.publicar(VARIABLE_LABEL1, distancia);
        estadoMaquina = distancia <= 10;
        ubidots.publicar(VARIABLE_LABEL2, estadoMaquina);

        if (tempoUsoLubrificante >= tempoTrocaLubrificante) {
          ubidots.publicar(VARIABLE_LABEL3, 1);
        } else {
          ubidots.publicar(VARIABLE_LABEL3, 0);
        };

        calcularTempoOleo();
        verificarBotao();
        atualizarLeds();
    }
};

// Instâncias globais
PrensaMaquina prensa(18, 17, 25, 26, 14, 34);

void setup() {
    prensa.iniciar();
}

void loop() {
    prensa.operar();
}
