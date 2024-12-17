// Importação das bibliotecas necessárias
#include <BME280I2C.h>            // Biblioteca para controle do BME280
#include <Wire.h>                 // Biblioteca para manipulação de outputs e inputs pelo microcontrolador
#include <WiFi.h>                 // Biblioteca para conexão via WiFi
#include <LiquidCrystal_I2C.h>    // Biblioteca para manipulação do display LCD
#include "UbidotsEsp32Mqtt.h"     // Biblioteca para conexão com o Ubidots

// Constantes para o endereço e registros do acelerômetro MMA8452
#define MMA8452_ADDRESS 0x1C  // Endereço I2C do acelerômetro
#define REG_CTRL_REG1 0x2A    // Endereço do registro CTRL_REG1 do acelerômetro
#define REG_XYZ_DATA_CFG 0x0E // Endereço do registro XYZ_DATA_CFG do acelerômetro
#define REG_OUT_X_MSB 0x01    // Endereço do registro OUT_X_MSB do acelerômetro

// Configurações de informações da plataforma Ubidots
const char *TOKEN_UBIDOTS_G03 = "BBUS-nQhubeoMQ6ywNUlkcqtCTRno5uqSVo";  // Token do grupo
const char *SSID_WIFI = "Inteli.Iot";                                   // Nome da rede Wi-Fi
const char *SENHA_WIFI = "@Intelix10T#";                                // Senha da rede Wi-Fi
const char *DISPOSITIVO = "sensor_compressor_g03";                      // Rótulo do dispositivo
const char *TEMPO_LIGADO = "tempo_ligado";                              // Rótulo da variável para tempo ligado
const char *TEMPO_USO_OLEO = "tempo_uso_oleo";                          // Rótulo da variável para tempo ligado
const char *TEMPERATURA = "temperatura-1";                              // Rótulo da variável para temperatura
const char *ESTADO_COMPRESSOR = "estado_compressor";                    // Rótulo da variável para estado do compressor (ligado/desligado)
const char *ALERTA_TROCA_OLEO = "troca_oleo_necessaria";                // Rótulo da variável que alerta a necessidade de troca de óleo
const char *BOTAO_UBIDOTS = "registro_troca_oleo";                      // Rótulo da variável que indica se o óleo foi trocado
const char *ID_CLIENTE = "carbone";                                     // ID do usuário (crie um)

bool botaoUbidots = false;  // Variável para monitorar o estado do botão de troca de óleo no Ubidots (ligado/desligado)

// Instância para o display LCD I2C
LiquidCrystal_I2C displayLCD(0x27, 16, 2);

// Função de callback necessária para receber variáveis do Ubidots
void _callback(char *topic, byte *payload, unsigned int length) {
    int state = atoi((char *)payload); // Variável para recebimento do estado do botão no Ubidots
    botaoUbidots = (state == 1);       // Verificação de se o estado do botão é "pressionado"
    Serial.println(botaoUbidots ? "Botão Ubidots pressionado" : "Botão Ubidots desativado");
}

// Classe para conexão, recepção e publicação no Ubidots
class ConectorUbidots {
private:
    // Instância para a classe do Ubidots
    Ubidots ubidots = Ubidots(TOKEN_UBIDOTS_G03, ID_CLIENTE);

public:
    // Conecta ao Wi-Fi e inicializa o Ubidots
    void iniciar() {
        ubidots.connectToWifi(SSID_WIFI, SENHA_WIFI);           // Conecta ao Wi-Fi usando o nome e a senha
        ubidots.setCallback(_callback);                         // Prepara o recebimento de variáveis
        ubidots.setup();                                        // Inicia as operações do Ubidots referentes ao microcontrolador
        ubidots.reconnect();                                    // Reconecta ao servidor via broker MQTT, caso já não esteja conectado
        ubidots.subscribeLastValue(DISPOSITIVO, BOTAO_UBIDOTS); // Recebe o valor inicial para o estado do botão no dashboard
    }

    // Mantém a conexão entre o dispositivo e o Ubidots
    void conectar() {
        // Verifica se o dispositivo não está conectado ao Ubidots
        if (!ubidots.connected()) {
            ubidots.reconnect();                                    // Reconecta ao Ubidots
            ubidots.subscribeLastValue(DISPOSITIVO, BOTAO_UBIDOTS); // Mantém atualizado o valor para o estado do botão no dashboard
        }
        ubidots.loop(); // Continua as operações do Ubidots
    }

    // Publica um valor para uma variável registrada e rotulada no Ubidots
    void publicar(const char *labelVariavel, float valorVariavel) {
        ubidots.add(labelVariavel, valorVariavel); // Atribui um valor a uma variável que existe no servidor Ubidots
        ubidots.publish(DISPOSITIVO);              // Publica esse valor para essa variável
    }
};

// Classe para gerenciar o sensor de vibração (acelerômetro)
class SensorVibracao {
private:
    uint8_t _pinSda, _pinScl;                                       // Pinos SDA e SCL do sensor
    float _ultimoValorX = 0, _ultimoValorY = 0, _ultimoValorZ = 0;  // Valores de aceleração mais recentes registrados em cada eixo
    unsigned long _ultimoRegistroVibracao = 0;                      // Momento da última leitura feita pelo sensor
    unsigned long _tempoLigadoInicio = 0;                           // Tempo em que o compressor foi ligado
    unsigned long _tempoTotalLigado = 0;                            // Tempo total que o compressor esteve ligado

    // Lê os dados do acelerômetro
    void _medirAceleracao(float &x, float &y, float &z) {
        Wire.beginTransmission(MMA8452_ADDRESS); // Inicia uma transmissão para o endereço do acelerômetro
        Wire.write(REG_OUT_X_MSB);               // Inicializa o endereço do registro OUT_X_MSB
        Wire.endTransmission(false);            // Finaliza a transmissão para o endereço do acelerômetro
        Wire.requestFrom(MMA8452_ADDRESS, 6);   // Solicita 6 bytes de informação para o endereço do acelerômetro

        // Se a informação retornada for do tamanho esperado
        if (Wire.available() == 6) {
            // Recebe os valores da vibração
            int16_t xInicial = (Wire.read() << 8) | Wire.read(); // Lê o valor recebido e calcula o X da vibração
            int16_t yInicial = (Wire.read() << 8) | Wire.read(); // Lê o valor recebido e calcula o Y da vibração
            int16_t zInicial = (Wire.read() << 8) | Wire.read(); // Lê o valor recebido e calcula o Z da vibração

            x = (float)xInicial / 4096; // Transforma o valor de X recebido para uma resolução menor
            y = (float)yInicial / 4096; // Transforma o valor de Y recebido para uma resolução menor
            z = (float)zInicial / 4096; // Transforma o valor de Z recebido para uma resolução menor
        }
    }

public:
    // Construtor da classe que pede os pinos SDA e SCL como argumentos
    SensorVibracao(uint8_t pinSda, uint8_t pinScl)
        : _pinSda(pinSda), _pinScl(pinScl) {} // Recebe os valores dos pinos SDA e SCL

    bool estadoCompressor = false; // Estado do compressor (ligado/desligado)

    // Inicializa o acelerômetro com uma faixa configurada
    void iniciar(uint8_t faixa = 2) {
        // Inicia os pinos SDA e SCL
        Wire.begin(_pinSda, _pinScl);
        /* Configuração inicial do sensor de acelerômetro MMA8452 */
        Wire.beginTransmission(MMA8452_ADDRESS); // Inicia transmissão I2C com o endereço do sensor
        Wire.write(REG_CTRL_REG1);               // Configura o registro de controle 1
        Wire.write(0x01);                        // Define o valor inicial do registro (liga o sensor)
        Wire.endTransmission();                 // Finaliza a transmissão I2C

        uint8_t _faixa = 0x00;                  // Variável para armazenar o ajuste de faixa do acelerômetro
        if (faixa == 4) _faixa = 0x01;          // Define faixa de 4g se especificado
        else if (faixa == 8) _faixa = 0x02;     // Define faixa de 8g se especificado

        Wire.beginTransmission(MMA8452_ADDRESS); // Inicia transmissão I2C com o endereço do sensor
        Wire.write(REG_XYZ_DATA_CFG);            // Acessa o registro de configuração XYZ
        Wire.write(_faixa);                      // Configura o registro com a faixa selecionada
        Wire.endTransmission();                  // Finaliza a transmissão I2C
    }

    // Função para verificar se o compressor está ligado ou desligado
    bool verificarEstadoCompressor(float tolerancia = 0.5) {
        float x, y, z;                 // Variáveis para armazenar leituras de acelerômetro
        _medirAceleracao(x, y, z);     // Função que mede a aceleração nos eixos X, Y e Z

        // Calcula a diferença de movimento em cada eixo
        float _diferencaX = abs(x - _ultimoValorX);
        float _diferencaY = abs(y - _ultimoValorY);
        float _diferencaZ = abs(z - _ultimoValorZ);

        // Atualiza os valores anteriores suavizando com média ponderada
        _ultimoValorX = (_ultimoValorX * 0.9) + (x * 0.1);
        _ultimoValorY = (_ultimoValorY * 0.9) + (y * 0.1);
        _ultimoValorZ = (_ultimoValorZ * 0.9) + (z * 0.1);

        // Se houver vibração acima da tolerância em qualquer eixo
        if (_diferencaX > tolerancia || _diferencaY > tolerancia || _diferencaZ > tolerancia) {
            if (!estadoCompressor) {               // Se o compressor estava desligado
                estadoCompressor = true;           // Marca como ligado
                _tempoLigadoInicio = millis();     // Salva o tempo inicial de ligação
            }
            _ultimoRegistroVibracao = millis();    // Atualiza o tempo da última vibração detectada
            return true;                           // Retorna que o compressor está ligado
        }
        // Se não houver vibração por mais de 500 ms, considera o compressor desligado
        else if (estadoCompressor && millis() - _ultimoRegistroVibracao > 500) {
            estadoCompressor = false;             // Marca o compressor como desligado
            _tempoTotalLigado += millis() - _tempoLigadoInicio; // Soma o tempo total ligado
        }
        return false;                              // Retorna que o compressor está desligado
    }

    // Função que calcula o tempo total que o compressor esteve ligado
    unsigned long calcularTempoLigado() const {
        if (estadoCompressor) { // Se o compressor estiver ligado no momento
            return _tempoTotalLigado + (millis() - _tempoLigadoInicio); // Inclui o tempo atual ligado
        }
        return _tempoTotalLigado; // Retorna o tempo total acumulado
    }

    // Função que retorna o tempo total ligado
    unsigned long retornaTempoTotalLigado() {
        return _tempoTotalLigado; // Retorna o tempo total ligado acumulado
    }
};

/* Classe para gerenciar o sensor de temperatura */
class SensorTemperatura {
private:
    BME280I2C sensor;             // Instância do sensor BME280 para leitura de temperatura
    float ultimaTemperatura = 0;  // Variável para armazenar a última temperatura registrada

public:
    /* Inicializa o sensor BME280 */
    bool iniciar() {
        sensor.begin();             // Inicializa o sensor
        if (!sensor.begin()) {      // Verifica se a inicialização falhou
            return false;           // Retorna falso em caso de erro
        }
        return true;                // Retorna verdadeiro se a inicialização for bem-sucedida
    }

    /* Função que mede e retorna a temperatura atual */
    float medirTemperatura() {
        float temperatura = sensor.temp(); // Lê a temperatura do sensor
        if (isnan(temperatura)) {          // Verifica se o valor é inválido (NaN)
            return 0;                      // Retorna 0 em caso de erro
        }
        ultimaTemperatura = temperatura;   // Armazena a última temperatura lida
        return temperatura;                // Retorna a temperatura atual
    }
};

/* Classe para gerenciar o display I2C LCD */
class DisplayLCD {
public:
    /* Inicializa o display LCD */
    void iniciar() {
        displayLCD.init();           // Inicializa o display LCD
        displayLCD.backlight();      // Ativa a luz de fundo
        displayLCD.print("Iniciando..."); // Exibe mensagem inicial no display
    }

    /* Exibe a temperatura medida pelo sensor no display */
    void exibirTemperatura(float temperatura) {
        displayLCD.clear();          // Limpa o display
        displayLCD.setCursor(0, 0);  // Define o cursor na linha 0, coluna 0
        displayLCD.print("Temp compressor: "); // Imprime o título
        displayLCD.setCursor(4, 1);  // Move o cursor para a linha 1, coluna 4
        displayLCD.print(temperatura); // Exibe o valor da temperatura
        displayLCD.print(" C");      // Acrescenta a unidade "C" ao final
    }

    /* Exibe o tempo de uso do óleo no display */
    void exibirTempoUsoOleo(unsigned long tempoUsoOleo) {
        displayLCD.clear();          // Limpa o display
        displayLCD.setCursor(0, 0);  // Define o cursor na linha 0, coluna 0
        displayLCD.print("Tempo Uso Oleo: "); // Exibe o título
        /* Configura a posição do cursor e exibe o tempo de uso do óleo no display */
        displayLCD.setCursor(4, 1);                // Define a posição do cursor (linha 1, coluna 4)
        displayLCD.print(tempoUsoOleo / 1000);     // Exibe o tempo de uso em segundos (conversão de ms para s)
        displayLCD.print(" s");                   // Adiciona "s" para indicar segundos
    }

    /* Exibe uma mensagem confirmando a troca de óleo no display */
    void exibirTrocaOleo() {
        displayLCD.clear();                      // Limpa o display
        displayLCD.setCursor(0, 0);              // Define o cursor na linha 0, coluna 0
        displayLCD.print("Troca de Oleo");       // Imprime o título "Troca de Oleo"
        displayLCD.setCursor(2, 1);              // Move o cursor para a linha 1, coluna 2
        displayLCD.print("Realizada!");          // Confirma que a troca foi realizada
    }

    /* Exibe mensagens de erro no display com base no código do erro */
    void exibirErro(uint8_t codigoErro) {
        switch (codigoErro) {
            case 1:                                // Caso 1: Erro ao iniciar o sensor de temperatura
                displayLCD.clear();              // Limpa o display
                displayLCD.setCursor(0, 0);      // Define o cursor na linha 0, coluna 0
                displayLCD.print("Erro ao iniciar sensor");
                displayLCD.setCursor(0, 1);      // Move o cursor para a linha 1
                displayLCD.print("de temperatura");   // Mensagem de erro adicional
                break;
            case 2:                                // Caso 2: Erro ao ler a temperatura
                displayLCD.clear();              // Limpa o display
                displayLCD.setCursor(2, 0);      // Define o cursor na linha 0, coluna 2
                displayLCD.print("Erro ao ler");      // Mensagem de erro principal
                displayLCD.setCursor(2, 1);      // Move o cursor para a linha 1, coluna 2
                displayLCD.print("temperatura");      // Mensagem de erro adicional
                break;
        }
    }
};


/* Classe principal que gerencia o dispositivo de monitoramento */
class DispositivoCompressor {
private:
    // Instâncias das classes auxiliares para leitura e exibição
    SensorVibracao sensorVibracao;           // Gerencia o sensor de vibração
    SensorTemperatura sensorTemperatura;     // Gerencia o sensor de temperatura
    ConectorUbidots ubidots;                 // Interface com a plataforma Ubidots
    DisplayLCD display;                      // Gerencia o display LCD

    // Controle de tempo das atividades do dispositivo
    unsigned long _tempoUltimoRelatorio = 0;            // Marcação do último envio de relatório
    unsigned long _tempoIntervaloRelatorios = 1000;     // Intervalo para envio de relatórios (1 segundo)
    unsigned long _tempoUltimaTrocaOleo = 0;            // Marcação do tempo da última troca de óleo
    unsigned long _tempoLimiteUsoOleo = 10000;          // Tempo limite recomendado para troca de óleo (10 segundos)
    unsigned long _tempoUltimaTrocaDisplay = 0;         // Controle do tempo para alternância do display
    unsigned long _intervaloAlternanciaDisplay = 2000;  // Intervalo para alternância entre telas do display (2 segundos)
    bool _exibirTemperatura = true;                     // Flag para controle da tela exibida no display

    float _limiteTemperatura = 28.0;        // Limite de temperatura para superaquecimento

    bool _trocaOleoNecessaria = false;      // Indica se a troca de óleo é necessária

    // Pinos para LEDs e componentes
    uint8_t _pinLEDVerde, _pinLEDVermelho, _pinLEDAmarelo;  // Pinos de controle dos LEDs
    uint8_t _pinBotaoTrocaOleo;                             // Pino do botão de troca de óleo
    uint8_t _pinBuzzer;                                     // Pino do buzzer de alerta

    unsigned long _tempoUsoOleo = 0;         // Tempo acumulado de uso do óleo
    unsigned long _ultimaTroca = 0;          // Registro do tempo da última troca
    unsigned long _tempoUltimaEnvioUbidots = 0; // Controle do tempo para envio de dados para Ubidots

    bool _trocouUmaVez = false;             // Flag para indicar se a troca de óleo foi realizada ao menos uma vez

    /* Checa constantemente se a troca de óleo é necessária */
    void _checarTrocaOleo() {
        unsigned long _tempoAtual = millis();  // Captura o tempo atual em milissegundos

        unsigned long tempoTotalLigado = sensorVibracao.calcularTempoLigado(); // Tempo total de vibração

        if (_trocouUmaVez) {
            _tempoUsoOleo = tempoTotalLigado - _ultimaTroca;  // Tempo desde a última troca
        } else {
            _tempoUsoOleo = tempoTotalLigado;                // Tempo acumulado total
        }

        // Verifica se o tempo de uso ultrapassou o limite recomendado
        if (_tempoUsoOleo > _tempoLimiteUsoOleo) {
            _trocaOleoNecessaria = true;          // Define que a troca de óleo é necessária
            digitalWrite(_pinLEDAmarelo, HIGH);   // Acende o LED amarelo
            Serial.println("Troca de óleo necessária!");
        }

        // Verifica se o botão de troca foi pressionado ou sinal vindo do Ubidots
        if (digitalRead(_pinBotaoTrocaOleo) == HIGH || botaoUbidots == true) {
            _ultimaTroca = tempoTotalLigado;      // Atualiza o registro da última troca
            botaoUbidots = false;                 // Reseta o sinal do Ubidots
            _trocouUmaVez = true;                 // Marca que uma troca foi realizada
            _trocaOleoNecessaria = false;         // Reseta a necessidade de troca
            digitalWrite(_pinLEDAmarelo, LOW);    // Apaga o LED amarelo
            display.exibirTrocaOleo();            // Exibe a mensagem de troca realizada
        }
    }

    /* Checa constantemente se o compressor está superaquecendo */
    void _checarSuperAquecimento(float temperatura) {
        if (temperatura > _limiteTemperatura) {   // Se a temperatura ultrapassar o limite
            digitalWrite(_pinLEDVermelho, HIGH);    // Acende o LED vermelho
            digitalWrite(_pinBuzzer, HIGH);         // Ativa o buzzer de alerta
        } else {
            // Se a temperatura estiver abaixo do limite, desliga o LED vermelho e o buzzer
            digitalWrite(_pinLEDVermelho, LOW);
            digitalWrite(_pinBuzzer, LOW);
        }
    }

public:
    // Construtor da classe que leva os pinos SDA e SCL, o pino do botão para troca de 
    // óleo, os pinos para os LEDs verde, vermelho e amarelo, e o pino para o buzzer como argumentos
    DispositivoCompressor(uint8_t pinSda, uint8_t pinScl, uint8_t pinBotaoTrocaOleo,
                           uint8_t pinLEDVerde, uint8_t pinLEDVermelho, uint8_t pinLEDAmarelo, uint8_t pinBuzzer)
        : sensorVibracao(pinSda, pinScl), _pinBotaoTrocaOleo(pinBotaoTrocaOleo),
          _pinLEDVerde(pinLEDVerde), _pinLEDVermelho(pinLEDVermelho), _pinLEDAmarelo(pinLEDAmarelo), _pinBuzzer(pinBuzzer) {}

    // Inicializa o dispositivo e todos os seus componentes
    void iniciar() {
        // Configura os pinos dos LEDs como saída
        pinMode(_pinLEDVerde, OUTPUT);
        pinMode(_pinLEDVermelho, OUTPUT);
        pinMode(_pinLEDAmarelo, OUTPUT);

        // Configura o pino do botão de troca de óleo como entrada
        pinMode(_pinBotaoTrocaOleo, INPUT);

        // Configura o pino do buzzer como saída
        pinMode(_pinBuzzer, OUTPUT);

        // Inicializa o monitor serial para depuração
        Serial.begin(115200);

        // Inicializa o sensor de vibração
        sensorVibracao.iniciar();

        // Inicializa o sensor de temperatura
        sensorTemperatura.iniciar();
        if (!sensorTemperatura.iniciar()) {
            display.exibirErro(0);  // Exibe erro caso o sensor de temperatura falhe
        };

        // Inicializa o display LCD
        display.iniciar();

        // Inicializa a conexão com o Ubidots
        ubidots.iniciar();
    }

    // Mantém as operações do dispositivo de forma contínua
    void operar() {
        // Mantém a conexão com o Ubidots
        ubidots.conectar();

        // Atualiza o tempo atual
        unsigned long _tempoAtual = millis();

        // Alterna entre exibição de temperatura e tempo de uso do óleo a cada 2 segundos
        if (_tempoAtual - _tempoUltimaTrocaDisplay >= _intervaloAlternanciaDisplay) {
            _tempoUltimaTrocaDisplay = _tempoAtual;
            _exibirTemperatura = !_exibirTemperatura;  // Inverte o valor da variável de controle
        }

        // Envia relatórios de dados ao Ubidots a cada 1 segundo
        if (_tempoAtual - _tempoUltimoRelatorio >= _tempoIntervaloRelatorios) {
            _tempoUltimoRelatorio = _tempoAtual;

            // Verifica o estado do compressor (ligado/desligado)
            bool _estadoCompressor = sensorVibracao.verificarEstadoCompressor(0.1);

            // Realiza a leitura da temperatura
            float _temperatura = sensorTemperatura.medirTemperatura();

            // Calcula o tempo total que o compressor esteve ligado
            unsigned long _tempoLigado = sensorVibracao.calcularTempoLigado();

            if (!isnan(_temperatura)) {
                // Alterna entre exibir temperatura ou tempo de uso do óleo no display
                if (_exibirTemperatura) {
                    display.exibirTemperatura(_temperatura);
                } else {
                    display.exibirTempoUsoOleo(_tempoUsoOleo);
                }
            } else {
                // Exibe mensagem de erro se a leitura da temperatura falhar
                display.exibirErro(1);
            }

            // Controla o LED verde baseado no estado do compressor
            if (_estadoCompressor) {
                digitalWrite(_pinLEDVerde, HIGH);  // Liga LED verde
            } else {
                digitalWrite(_pinLEDVerde, LOW);   // Desliga LED verde
            }

            // Publica os dados monitorados no Ubidots a cada 2 segundos
            if (_tempoAtual - _tempoUltimaEnvioUbidots >= 2000) {
                _tempoUltimaEnvioUbidots = _tempoAtual;
                ubidots.publicar(ALERTA_TROCA_OLEO, _trocaOleoNecessaria);
                ubidots.publicar(TEMPERATURA, _temperatura);
            } else {
                ubidots.publicar(TEMPO_LIGADO, _tempoLigado / 1000);       // Publica tempo ligado em segundos
                ubidots.publicar(TEMPO_USO_OLEO, _tempoUsoOleo / 1000);    // Publica tempo de uso do óleo em segundos
                ubidots.publicar(ESTADO_COMPRESSOR, sensorVibracao.estadoCompressor);
            }

            // Checa se a troca de óleo é necessária
            _checarTrocaOleo();

            // Checa se há superaquecimento do compressor
            _checarSuperAquecimento(_temperatura);
        }
    }
};

// Instância do dispositivo de monitoramento do compressor
DispositivoCompressor dispositivo(21, 22, 33, 16, 18, 17, 32);

// Configurações iniciais do dispositivo
void setup() {
  dispositivo.iniciar();  // Inicia todos os componentes do dispositivo
}

// Mantém o dispositivo funcionando em loop contínuo
void loop() {
  dispositivo.operar();  // Executa as operações principais do dispositivo
}
