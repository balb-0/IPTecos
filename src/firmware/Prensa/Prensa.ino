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
      ubidots.publish(DISPOSITIVO);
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

    void exibirTrocaOleo() {
      displayLCD.clear();
      displayLCD.setCursor(0, 0);
      displayLCD.print("Troca de Óleo");
      displayLCD.setCursor(0, 1);
      displayLCD.print("Realizada!");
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
    // Variáveis já existentes
    SensorDistancia sensor;
    ConectorUbidots ubidots;
    DisplayLCD display;
    uint8_t _pinLEDVerde, _pinLEDVermelho, _pinLEDAmarelo, _pinBotao;
    unsigned long _tempoInicial, _tempoUsoOleo, _tempoUltimaAtualizacaoLCD, _tempoUltimaExibicaoDisplay, _tempoTotal;
    const unsigned long _tempoLimiteUsoOleo = 30000;
    const unsigned long _tempoExibicaoLCD = 2000;
    bool _mostrarTempoUsoOleo = true;
    bool _estadoPrensa = true;

    unsigned long tempoUltimaMedidaDistancia = 0;
    unsigned long tempoUltimaVerificacao = 0;
    float ultimaDistancia = 0;

    // Atualiza todos os LEDs conforme a funcionalidade
    void _atualizarLEDs() {
      digitalWrite(_pinLEDVermelho, !_estadoPrensa);
      digitalWrite(_pinLEDVerde, _estadoPrensa);
      digitalWrite(_pinLEDAmarelo, _tempoUsoOleo >= _tempoLimiteUsoOleo);
    }

    // Calcula o tempo de uso de óleo
    void _calcularTempoUsoOleo() {
      if (_estadoPrensa) {
        _tempoUsoOleo = millis() - _tempoInicial;
      }
    }

    // Calcula o tempo total em que a prensa esteve ligada
    void _calcularTempoTotal() {
      static unsigned long _ultimoRegistroTempo = 0;
      if (_estadoPrensa) {
        unsigned long agora = millis();
        _tempoTotal += (agora - _ultimoRegistroTempo);
      }
      _ultimoRegistroTempo = millis();
    }

    // Registra a troca de óleo, quando acionada via botão físico ou virtual
    void _registrarTrocaOleo() {
      _tempoInicial = millis();
      _tempoUsoOleo = 0;
      botaoUbidots = false;
      display.exibirTrocaOleo();
    }

    // Verifica ambos os botões, para o caso de serem apertados
    void _verificarBotao() {
      if (digitalRead(_pinBotao) == HIGH || botaoUbidots) {
        _registrarTrocaOleo();
      }
    }

    void _verificarEstadoPrensa() {
      unsigned long tempoAtual = millis(); // Captura o tempo atual
      float distancia = sensor.medirDistancia(); // Mede a distância atual do pistão

      // Atualiza a última distância medida a cada 3 segundos
      if (tempoAtual - tempoUltimaMedidaDistancia >= 3000) {
        tempoUltimaMedidaDistancia = tempoAtual;
        ultimaDistancia = distancia;
      }

      // Verifica o estado da prensa e movimentação do pistão
      if (_estadoPrensa) {
        if (ultimaDistancia == distancia && tempoAtual - tempoUltimaVerificacao >= 30000) {
          tempoUltimaVerificacao = tempoAtual;
          _estadoPrensa = false; // Desliga a prensa
        }
      } else {
        // Se a prensa estiver desligada, verifica se há movimento no pistão
        if (fabs(distancia - ultimaDistancia) > 2) { // Diferença maior que 2 indica movimento
          _estadoPrensa = true; // Liga a prensa
        }
      }
    }

  public:
    // Construtor da classe
    DispositivoPrensa(int pinEcho, int pinTrig, uint8_t pinLEDVerde, uint8_t pinLEDVermelho, uint8_t pinLEDAmarelo, uint8_t pinBotao)
      : sensor(pinEcho, pinTrig), _pinLEDVerde(pinLEDVerde), _pinLEDVermelho(pinLEDVermelho),
        _pinLEDAmarelo(pinLEDAmarelo), _pinBotao(pinBotao), _estadoPrensa(false), _tempoUsoOleo(0), _tempoTotal(0) {}

    // Inicia o sistema
    void iniciar() {
      pinMode(_pinLEDVerde, OUTPUT);
      pinMode(_pinLEDVermelho, OUTPUT);
      pinMode(_pinLEDAmarelo, OUTPUT);
      pinMode(_pinBotao, INPUT_PULLUP);

      Serial.begin(115200);

      display.iniciar();
      ubidots.iniciar();
      _tempoInicial = millis();
    }

    // Mantém o sistema operando
    void operar() {
      unsigned long tempoAtual = millis();
      float distancia = sensor.medirDistancia();

      ubidots.conectar();

      // Lógica para alternar o display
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

      // Publica as variáveis
      ubidots.publicar(DISTANCIA, distancia);
      ubidots.publicar(ESTADO_PRENSA, _estadoPrensa);

      if (_tempoUsoOleo >= _tempoLimiteUsoOleo) {
        ubidots.publicar(ALERTA_TROCA_OLEO, 1);
      } else {
        ubidots.publicar(ALERTA_TROCA_OLEO, 0);
      }

      _verificarEstadoPrensa();

      // Calcula tempos
      _calcularTempoUsoOleo();
      _calcularTempoTotal();

      // Verifica botões
      _verificarBotao();

      // Atualiza LEDs
      _atualizarLEDs();

      // Exibe o tempo total no monitor serial
      Serial.print("Tempo total ligado: ");
      Serial.print(_tempoTotal / 1000);
      Serial.println(" segundos");
    }
};


// Instância da classe do dispositivo IoT
DispositivoPrensa dispositivo(26, 33, 23, 19, 5, 12);

void setup() {
  // Inicia o dispositivo
  dispositivo.iniciar();
}

void loop() {
  // Mantém o dispositivo operando
  dispositivo.operar();
}
