#include <Arduino.h>
#include <BME280_Arduino_I2C.h>

// Instância da classe BME280_Arduino_I2C
BME280_Arduino_I2C bme;

// Função para inicializar o sensor BME280
void inicializarBME280() {
    if (bme.begin() == 0) {
        Serial.println("BME280 inicializado com sucesso.");
    } else {
        Serial.println("Falha ao inicializar o BME280.");
    }
}

// Função para exibir os dados lidos do sensor
void exibirDados() {
    BME280Data* data = bme.read();
    
    if (data != nullptr) {
        Serial.print("> Temperatura (C): ");
        Serial.println(data->temperature);
        Serial.print("> Umidade (%): ");
        Serial.println(data->humidity);
        Serial.print("> Pressão (Pa): ");
        Serial.println(data->pressure);
    } else {
        Serial.println("Falha ao ler dados do BME280.");
    }
}

// Função setup
void setup() {
    Serial.begin(9600);
    inicializarBME280();  // Chama a função para inicializar o sensor
}

// Função loop
void loop() {
    exibirDados();  // Chama a função para exibir os dados do sensor
    delay(1000);    // Aguarda 1 segundo antes de ler novamente
}
