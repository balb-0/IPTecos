// Importação de bibliotecas necessárias
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include "UbidotsEsp32Mqtt.h"

// Definição das constantes necessárias para conexão com o Ubidots
const char *TOKEN_UBIDOTS_G03 = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo"; // Token do grupo no Ubidots
const char *SSID_WIFI = "Inteli.Iot"; // Nome da rede Wi-Fi
const char *SENHA_WIFI = "@Intelix10T#"; // Senha da rede Wi-Fi
const char *DISPOSITIVO = "sensor_prensa_g03"; // Label do dispositivo no Ubidots
const char *DISTANCIA = "distancia_g03"; // Label da variável para a distância no Ubidots
const char *ESTADO_PRENSA = "estado_prensa_g03"; // Label da variável para o estado da prensa no Ubidots
const char *ALERTA_TROCA_OLEO = "precisa_lubrificar_prensa_g03"; // Label da variável para o alerta de troca de óleo necerrária no Ubidots
const char *BOTAO_UBIDOTS = "botao_registra_lubrificacao_prensa_g03"; // Label da variável para o botão de troca de óleo no Ubidots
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

// Classe ConectorUbidots, que realiza a conexão, reconexão e publicação de variáveis
class ConectorUbidots {
  private:
    // Instância para a classe do Ubidots
    Ubidots ubidots = Ubidots(TOKEN_UBIDOTS_G03, ID_CLIENTE);

  public:
    // Estabelece a conexão com o Ubidots
    void iniciar() {
      ubidots.connectToWifi(SSID_WIFI, SENHA_WIFI);
      ubidots.setCallback(_callback);
      ubidots.setup();
      ubidots.reconnect();
      ubidots.subscribeLastValue(DISPOSITIVO, BOTAO_UBIDOTS);
    }

    // Mantém o dispositivo conectado com o Ubidots
    void conectar() {
      if (!ubidots.connected()) {
        ubidots.reconnect();
        ubidots.subscribeLastValue(DISPOSITIVO, BOTAO_UBIDOTS);
      }
      ubidots.loop();
    }

    // Publica um determinado valor de uma variável para uma determinada lable no Ubidots
    void publicar(const char *labelVariavel, float valorVariavel) {
      ubidots.add(labelVariavel, valorVariavel);
      ubidots.publish(LABEL_DISPOSITIVO);
    }
};

// Classe do sensor de distância
class SensorDistancia {
  private:
    // Variáveis para os pinos echo e trig do sensor
    int8_t _pinEcho;
    int8_t _pinTrig;

  public:
    // Construtor da classe
    SensorDistancia(int8_t pinEcho, int8_t pinTrig) : _pinEcho(pinEcho), _pinTrig(pinTrig) {
      // Ativa os pinos echo e trig propriamente
      pinMode(_pinTrig, OUTPUT);
      pinMode(_pinEcho, INPUT);
    }

    // Faz a leitura da distância até o objeto mais próximo
    float medirDistancia() {
      digitalWrite(_pinTrig, LOW);
      delayMicroseconds(2);
      digitalWrite(_pinTrig, HIGH);
      delayMicroseconds(10);
      digitalWrite(_pinTrig, LOW);
      unsigned long duracao = pulseIn(_pinEcho, HIGH);
      unsigned long distancia = duracao * 0.034 / 2; // Cálculo da distância

      return distancia;
    }
};

// Classe do display LCD I2C
class DisplayLCD {
  public:
    // Inicia o display
    void iniciar() {
      displayLCD.init();
      displayLCD.backlight();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Iniciando...");
    }

    // Exibe uma distância qualquer em centímetros
    void exibirDistancia(float distancia) {
      displayLCD.clear();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Dist prensa: ");
      displayLCD.setCursor(4, 1);
      displayLCD.print(distancia);
      displayLCD.print(" cm");
    }

    // Exibe um tempo de uso de óleo qualquer em segundos
    void exibirTempoOleo(unsigned long tempoUsoOleo) {
      displayLCD.clear();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Tempo Uso Oleo: ");
      displayLCD.setCursor(4, 1);
      displayLCD.print(tempoUsoOleo / 1000);
      displayLCD.print(" s");
    }

    // Exibe um erro qualquer ao exibir a mensagem
    void exibirErro() {
      displayLCD.clear();
      displayLCD.setCursor(0, 1);
      displayLCD.print("Erro no sensor!");
    }
};

// Classe do dispositivo IoT
class DispositivoPrensa {
  private:
    // Instâncias das classes dos sensor de distância, conector Ubidots e display LCD
    SensorDistancia sensor;
    ConectorUbidots ubidots;
    DisplayLCD display;

    // Variáveis para os pins dos LEDs e do botão de troca de óleo
    uint8_t _pinLEDVerde, _pinLEDVermelho, _pinLEDAmarelo, _pinBotao;

    // Variáveis para controle de tempo no dispositivo
    unsigned long _tempoInicial, _tempoUsoOleo;
    const unsigned long _tempoLimiteUsoOleo = 30000;
    unsigned long _tempoUltimaAtualizacaoLCD = 0;
    const unsigned long _tempoExibicaoLCD = 2000;
    unsigned long _tempoUltimaExibicaoDisplay = 0;
    bool _mostrarTempoUsoOleo = true;

    // Variável que indica se a prensa está ligada ou desligada
    bool _estadoPrensa;

    // Atualiza todos os LEDs conforme a funcionalidade
    void _atualizarLEDs() {
      digitalWrite(_pinLEDVermelho, !_estadoPrensa); // LED vermelho acende quando a máquina está desligada
      digitalWrite(_pinLEDVerde, _estadoPrensa); // LED verde acende quando a máquina está ligada
      digitalWrite(_pinLEDAmarelo, _tempoUsoOleo >= _tempoLimiteUsoOleo); // LED amarelo acende quando a troca de óleo é necessária
    }

    // Calcula o tempo de uso do óleo
    void _calcularTempoUsoOleo() {
      if (_estadoPrensa) {
        _tempoUsoOleo = millis() - _tempoInicial;
      }
    }

    // Registra a troca de óleo, quando acionada via botão físico ou virtual
    void _registrarTrocaOleo() {
      _tempoInicial = millis();
      _tempoUsoOleo = 0;
      botaoUbidots = false;
      Serial.println("Troca de óleo registrada!");
    }

    // Verifica ambos os botões, para o caso de serem apertados
    void _verificarBotao() {
      if (digitalRead(_pinBotao) == HIGH || botaoUbidots) {
        _registrarTrocaOleo();
      }
    }

  public:
    // Construtor da classe
    // Argumentos a serem passados: pino Echo, pino Trig, pino do LED verde, pino do LED vermelho, pino do LED amarelo, pino do botão
    DispositivoPrensa(int pinEcho, int pinTrig, uint8_t pinLEDVerde, uint8_t pinLEDVermelho, uint8_t pinLEDAmarelo, uint8_t pinBotao)
      : sensor(pinEcho, pinTrig), _pinLEDVerde(pinLEDVerde), _pinLEDVermelho(pinLEDVermelho),
        _pinLEDAmarelo(pinLEDAmarelo), _pinBotao(pinBotao), _estadoPrensa(false), _tempoUsoOleo(0) {}

    // Inicia o sistema
    // Esse método é desenvolvido para ser implementado na função setup()
    void iniciar() {
      // Ativa todos os LEDs propriamente
      pinMode(_pinLEDVerde, OUTPUT);
      pinMode(_pinLEDVermelho, OUTPUT);
      pinMode(_pinLEDAmarelo, OUTPUT);
      // Ativa o botão propriamente
      pinMode(_pinBotao, INPUT_PULLUP);

      // Inicia o display
      display.iniciar();
      // Inicia o conector Ubidots
      ubidots.iniciar();

      // Reseta o controle de tempo
      _tempoInicial = millis();
    }

    // Mantém o sistema operando
    // Esse método é desenvolvido para ser implementado na função loop()
    void operar() {
      // Definição constante de variáveis necessárias para operação
      unsigned long tempoAtual = millis(); // Define um temporizador
      float distancia = sensor.medirDistancia(); // Calcula a distância
      _estadoPrensa = distancia <= 50; // Define quando a prensa é considerada ligada

      // Mantém o Ubidots conectado via conector Ubidots
      ubidots.conectar();

      // Logica para alteração entre os valores da distância e do tempo de uso de óleo no display
      if (tempoAtual - _tempoUltimaAtualizacaoLCD >= _tempoExibicaoLCD) {
        _tempoUltimaAtualizacaoLCD = tempoAtual;

        if (tempoAtual - _tempoUltimaExibicaoDisplay >= _tempoExibicaoLCD) {
          _tempoUltimaExibicaoDisplay = tempoAtual;

          if (_mostrarTempoUsoOleo) {
            display.exibirTempoOleo(_tempoUsoOleo);
          } else {
            display.exibirDistancia(distancia);
          }

          _mostrarTempoUsoOleo = !_mostrarTempoUsoOleo;
        }
      }

      // Publica as variáveis de distância e do estado da prensa no Ubidots
      ubidots.publicar(DISTANCIA, distancia);
      ubidots.publicar(ESTADO_PRENSA, _estadoPrensa);

      // Lógica para alertar a necessidade de troca de óleo no Ubidots
      if (_tempoUsoOleo >= _tempoLimiteUsoOleo) {
        ubidots.publicar(ALERTA_TROCA_OLEO, 1);
      } else {
        ubidots.publicar(ALERTA_TROCA_OLEO, 0);
      };

      // Calcula o tempo de uso de óleo continuamente
      _calcularTempoUsoOleo();
      // Verifica se algum dos botões foi pressionado continuamente
      _verificarBotao();
      // Mantém os LEDs funcionando conforme o esperado
      _atualizarLEDs();
    }
};

// Instância da classe do dispositivo IoT
DispositivoPrensa dispositivo(18, 17, 25, 26, 14, 34);

void setup() {
  // Inicia o dispositivo
  dispositivo.iniciar();
}

void loop() {
  // Mantém o dispositivo operando
  dispositivo.operar();
}
