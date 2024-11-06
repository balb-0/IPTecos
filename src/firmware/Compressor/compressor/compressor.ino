// importando a biblioteca do sensor de temperatura
#include <BME280.h>

#include <Wire.h>  // Biblioteca para comunicação I2C

#define MMA8452_ADDRESS 0x1C  // Endereço I2C do MMA8452
#define REG_CTRL_REG1  0x2A
#define REG_XYZ_DATA_CFG 0x0E
#define REG_OUT_X_MSB 0x01

class SensorVibr 
{
  public:
    SensorVibr(int sdaPin, int sclPin) : sdaPin(sdaPin), sclPin(sclPin) 
    {
      iniciar();
    }

    // Configura o sensor com range de captação e filtro de ruído
    void configurarSensor(int rangeG, uint8_t filtro) 
    {
      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_CTRL_REG1);
      Wire.write(0x01);  // Ativa o sensor em modo normal
      Wire.endTransmission();

      uint8_t range = 0x00;  // 2g padrão
      if (rangeG == 4) range = 0x01;
      else if (rangeG == 8) range = 0x02;

      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_XYZ_DATA_CFG);
      Wire.write(range);  // Configura para o range especificado (2g, 4g, ou 8g)
      Wire.endTransmission();
    }

    // Função para verificar se há vibração e retornar true/false com debounce e média móvel
    bool estaVibrando(float threshold = 0.5, int debounceTime = 200) 
    {
      float x, y, z;
      lerAcelerometro(x, y, z);

      // Calcula a diferença entre as leituras atuais e as últimas médias
      float diffX = abs(x - lastX);
      float diffY = abs(y - lastY);
      float diffZ = abs(z - lastZ);

      // Atualiza a média móvel com a nova leitura
      lastX = (lastX * 0.9) + (x * 0.1);
      lastY = (lastY * 0.9) + (y * 0.1);
      lastZ = (lastZ * 0.9) + (z * 0.1);

      // Se a diferença ultrapassar o threshold, considera vibração
      if ((diffX > threshold || diffY > threshold || diffZ > threshold) && (millis() - lastVibrationTime > debounceTime)) 
      {
        lastVibrationTime = millis();
        if (!compressorLigado) 
        {
          compressorLigado = true;
          tempoInicioLigado = millis();
        }
        Serial.println("Compressor Ligado");
        Serial.print("X: "); Serial.print(x, 4); Serial.print(" g, ");
        Serial.print("Y: "); Serial.print(y, 4); Serial.print(" g, ");
        Serial.print("Z: "); Serial.println(z, 4); Serial.print(" g");
        return true;
      } 
      else if (compressorLigado && (millis() - lastVibrationTime > debounceTime)) 
      {
        // Considera que o compressor desligou
        compressorLigado = false;
        tempoTotalLigado += millis() - tempoInicioLigado;
        Serial.println("Compressor Desligado");
      }
      return false;
    }

    // Método para retornar o tempo total em que o compressor ficou ligado
    unsigned long tempoLigado() 
    {
      if (compressorLigado) {
        // Inclui o tempo desde o último início
        return tempoTotalLigado + (millis() - tempoInicioLigado);
      } 
      else 
      {
        return tempoTotalLigado;
      }
    }

  private:
    int sdaPin, sclPin;
    unsigned long lastVibrationTime = 0;
    float lastX = 0, lastY = 0, lastZ = 0;
    bool compressorLigado = false;
    unsigned long tempoInicioLigado = 0;
    unsigned long tempoTotalLigado = 0;

    void iniciar() 
    {
      Wire.begin(sdaPin, sclPin);  // Inicializa o I2C nos pinos especificados
      configurarSensor(2, 0x00);   // Configuração padrão (2g e sem filtro)
    }

    // Função para ler o valor dos eixos X, Y e Z
    void lerAcelerometro(float &x, float &y, float &z) 
    {
      Wire.beginTransmission(MMA8452_ADDRESS);
      Wire.write(REG_OUT_X_MSB);  // Registrador inicial para leitura dos dados XYZ
      Wire.endTransmission(false);
      Wire.requestFrom(MMA8452_ADDRESS, 6);  // Lê 6 bytes (X, Y, Z)
      
      if (Wire.available() == 6) 
      {
        int16_t xRaw = (Wire.read() << 8) | Wire.read();
        int16_t yRaw = (Wire.read() << 8) | Wire.read();
        int16_t zRaw = (Wire.read() << 8) | Wire.read();

        // Conversão para valores em 'g'
        x = (float)xRaw / 4096;
        y = (float)yRaw / 4096;
        z = (float)zRaw / 4096;
      }
    }
};

SensorVibr sensorVibr(21, 22);

//criando a classe botão
class Botao 
{
  private:
    int pin;
    bool estadoAtual;
    int ultimoEstado;
  public:
    // Construtor
    Botao(int numPin)
    {
      pin = numPin;
      pinMode(pin, INPUT);  
      estadoAtual = false;  
      ultimoEstado = LOW;   
    }
    int atualiza()
    {
      int leitura = digitalRead(pin);
      // verifica se o botão foi pressionado 
      if (leitura == HIGH && ultimoEstado == LOW)
      {
        alternaEstado(); //chama a função de alterar o estado do botão
        
      }
      ultimoEstado = leitura;  // atualiza o último estado do botão
      return ultimoEstado;  
    }

    void alternaEstado()
    {
      // altera o estado do botão
      estadoAtual = !estadoAtual;
      if (estadoAtual)
      {
        Serial.println(F("Ligando Máquina"));
      }
      else
      {
        Serial.println(F("Desligando Máquina"));
      }
    }
};

// função para medir distância
int medirDistancia() {
  //comandos para medir a distância a partir de um sonar 
  digitalWrite(18, LOW);
  delayMicroseconds(2);
  digitalWrite(18, HIGH);
  delayMicroseconds(10);
  digitalWrite(18, LOW);
  // coletando o tempo de duração que teve um pulso
  int duration = pulseIn(17, HIGH);
  //calcula a distância a partir da duração do pulso
  float distance = duration * 0.034 / 2;
  //imprimindo essa distância
  Serial.print("Distância: ");
  Serial.print(distance);
  Serial.print(" cm \n");
  return distance;
}

// instânciando as classes
Botao botaoOnOff(14); // classe do botão

// cria a classe sensor de temperatura
class SensorTemp 
{
  private:
    BME280* sensor;

    float medirTemp() 
    {
      delay(2000);
      float t = sensor->temp();
      if (isnan(t)) 
      {
        Serial.println(F("Falha ao ler sensor BME280"));
      } 
      else 
      {
        Serial.print(F("Temperatura: "));
        Serial.print(t);
        Serial.print(F("°C \n"));
      }

      return t;
    }

  public:
    // Construtor
    SensorTemp() 
    {
      if (!sensor->begin())  // Inicia o sensor BME280
      {
        Serial.println("Falha ao iniciar o sensor BME280");
        while(1);  // Trava o código se a inicialização falhar
      }
    }

    // Método para medir a temperatura e imprimir ela
    bool alertarCrise()
    {
      float t = medirTemp();

      if (t >= 50) 
      {
        return true;
      } 
      else 
      {
        return false;
      }
    }
};

SensorTemp sensorTemp;

void setup() 
{
  Serial.begin(115200);    // Inicializa a comunicação serial

  // definindo as portas dos LED's
  pinMode(25, OUTPUT);
  pinMode(26, OUTPUT);
  pinMode(18, OUTPUT);
  //definindo a porta do botão
  pinMode(17, INPUT);
}

void loop() 
{
  // analisando se o botão está ligado ou não
  if(botaoOnOff.atualiza() == HIGH)
  {
    // puxando a função que mede a distância e guarda a distância em uma variável
    int distance = medirDistancia();
    
    bool criseTemp = sensorTemp.alertarCrise();
    if (criseTemp) 
    {
      digitalWrite(25, HIGH);
      digitalWrite(26, HIGH);
      delay(300);
      digitalWrite(25, LOW);
      digitalWrite(26, LOW);
      Serial.println("Máquina hiperaquecendo");
    }
    else 
    {
      digitalWrite(25, HIGH);
      digitalWrite(26, LOW);
    };

  } 
  else{
    //indica se o botão está desligado avisando no SerialMonitor
    digitalWrite(25, LOW);
    digitalWrite(26, HIGH);
    Serial.println("Máquina Desligada");
    delay(1500);
  };

  if (sensorVibr.estaVibrando(0.7, 500)) {
    // Compressor está ligado, dados foram exibidos
  };

  // Mostra o tempo total que o compressor ficou ligado
  Serial.print("Tempo total do compressor ligado (ms): ");
  Serial.println(sensorVibr.tempoLigado());

  delay(2000);  // Aguarda antes de ler novamente
}