#include <Arduino.h>
#include <BME280_Arduino_I2C.h>

// Instância da classe BME280_Arduino_I2C
BME280_Arduino_I2C bme;

// Função para inicializar o sensor BME280
void inicializarBME280() {
    if (bme.begin() == 0) {
        Serial.println("BME280 inicializado com sucesso, sistema Ligado!");
    } else {
        Serial.println("Falha ao inicializar o BME280.");
    }
}


class Botao{
  private:
    int pin;              
    bool estadoAtual;     
    int ultimoEstado;     

  public:
    // Construtor da classe Botao
    Botao(int numPin) {
      pin = numPin;
      pinMode(pin, INPUT);  // Configura o pino como entrada
      estadoAtual = false;  // Inicialmente desligado
      ultimoEstado = LOW;   // Último estado inicial
    }

    int atualiza() {
      int leitura = digitalRead(pin);
  
      // Verifica se o botão foi pressionado (mudança de LOW para HIGH)
      if (leitura == HIGH && ultimoEstado == LOW) {
        alternaEstado();     
      }
  
      ultimoEstado = leitura;  // Atualiza o último estado do botão

      return ultimoEstado;  // Retorna o estado atual (ligado/desligado)
    }


    bool alternaEstado() {
      estadoAtual = !estadoAtual; 
      if (estadoAtual) {
        Serial.println("Ligado");
        inicializarBME280();  // Chama a função para inicializar o sensor
        return true;
      } else {
        Serial.println("Desligado");
        return false;

      }
    }
};



// Função para exibir os dados lidos do sensor
void exibirDados() {
    BME280Data* data = bme.read();
    
    if (data != nullptr) {
        Serial.print("> Temperatura (C): ");
        Serial.println(data->temperature);
        
    } else {
        Serial.println("Falha ao ler dados do BME280.");
    }
}

Botao botao_on_off(16);  // Exemplo: botão conectado ao pino 7

// Função setup
void setup() {
    Serial.begin(9600);
}

// Função loop
void loop() {
    if(botao_on_off.atualiza() == HIGH ){
      exibirDados();  // Chama a função para exibir os dados do sensor
      delay(1000);    // Aguarda 1 segundo antes de ler novamente
    } else{
      Serial.print("Sistema Desligado :( \n");
      delay(1000);
    };

    
}
