// importando a biblioteca do sensor de temperatura
// #include "SensorDistancia.h"
//criando a classe botão
class Botao {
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
// Função auxiliar para controlar temporizadores
bool contadorTempo(unsigned long tempoDesejado, bool &contagemAtiva, unsigned long &inicioContagem) {
  if (!contagemAtiva) {
    inicioContagem = millis();
    contagemAtiva = true;
  }
  // Mantém a contagem ativa até que o tempo desejado seja atingido
  if (millis() - inicioContagem >= tempoDesejado) {
    return true; // Retorna true quando o tempo é atingido, mas mantém a contagem ativa até reset manual
  }
  return false; // Retorna false enquanto ainda está contando
}
class SensorDistancia{
  private:
    int _pinEcho;
    int _pinTrig;
  public:
    SensorDistancia(int numPinEcho, int numPinTrig){
      _pinEcho = numPinEcho;
      _pinTrig = numPinTrig;
      pinMode(_pinTrig, OUTPUT);
      pinMode(_pinEcho, INPUT);
    };
    int medirDistancia() {
    //comandos para medir a distância a partir de um sonar
    digitalWrite(_pinTrig, LOW);
    delayMicroseconds(2);
    digitalWrite(_pinTrig, HIGH);
    delayMicroseconds(10);
    digitalWrite(_pinTrig, LOW);
    // coletando o tempo de duração que teve um pulso
    int duration = pulseIn(_pinEcho, HIGH);
    //calcula a distância a partir da duração do pulso
    float distance = duration * 0.034 / 2;
    return distance;
    }
};
class PrensaMaquina {
  private:
    int _atualDist;                  // Distância atual
    int _ultimaDist;                 // Última distância medida a cada 3 segundos
    bool contagem3SegAtiva;          // Estado da contagem de 3 segundos
    bool contagem5MinAtiva;          // Estado da contagem de 5 minutos
    bool maquinaDesligada;           // Indica se a máquina foi considerada desligada
    unsigned long inicioContagem3Seg; // Marca início da contagem de 3 segundos
    unsigned long inicioContagem5Min; // Marca início da contagem de 5 minutos
    bool _estadoMaquina;
  public:
    // Construtor
    PrensaMaquina() : _atualDist(0), _ultimaDist(0), contagem3SegAtiva(false), contagem5MinAtiva(false), maquinaDesligada(false) {}
    // Método para verificar o estado da máquina
    bool estadoMaquina(int atualDist) {
      // Atualiza a distância atual recebida
      _atualDist = atualDist;
      // Se a máquina está marcada como desligada, só volta a ligar se a distância mudar
      if (maquinaDesligada) {
        if (_atualDist != _ultimaDist) { // Distância mudou
          _estadoMaquina = true;
          maquinaDesligada = false;      // Reseta o status de desligamento
          contagem5MinAtiva = false;     // Reinicia a contagem de 5 minutos
          return true;                   // Máquina ligada novamente
        } else {
          _estadoMaquina = false;
          return false; // Mantém a máquina desligada enquanto a distância não muda
        }
      }
      // Verifica se 3 segundos passaram para atualizar _ultimaDist
      if (contadorTempo(2000, contagem3SegAtiva, inicioContagem3Seg)) {
        _ultimaDist = _atualDist; // Atualiza a última distância a cada 3 segundos
      }
      // Se a distância atual e a última distância forem iguais, inicia contagem de 5 minutos
      if (_atualDist == _ultimaDist) {
        // Inicia contagem de 5 minutos caso ainda não esteja ativa
        if (!contagem5MinAtiva) {
          contagem5MinAtiva = true;
          inicioContagem5Min = millis();
        }
        // Verifica se 5 minutos passaram (300000 ms) sem reset automático
        if (contadorTempo(10000, contagem5MinAtiva, inicioContagem5Min)) {
          maquinaDesligada = true; // Marca a máquina como desligada
          _estadoMaquina = false;
          return false;            // Retorna que a máquina está desligada
        }
      } else {
        // Reseta a contagem de 5 minutos se a distância não for mais igual
        contagem5MinAtiva = false;
      }
      _estadoMaquina = true;
      return true; // Retorna true enquanto a máquina não está marcada como desligada
    }
    void tempoLigada() {
      if (_estadoMaquina == true){
        //tempoFuncionando = millis();
        Serial.print("ta ligada \n");
      }
      else{
          Serial.print("ta desligada \n");
        }
      }
};
// instânciando as classes
SensorDistancia sensorUltrassonico(17,18);
PrensaMaquina prensa;
void setup() {
  Serial.begin(9600);
  // definindo as portas dos LED's
  pinMode(25, OUTPUT);
  pinMode(26, OUTPUT);
}
void loop() {
  // analisando se o botão está ligado ou não
    // puxando a função que mede a distância e guarda a distância em uma variável
    int distance = sensorUltrassonico.medirDistancia();
    // delay(1000);
    // if(prensa.estadoMaquina(distance)){
    //   Serial.print("Estado da Máquina: Ligada \n ");
    //   Serial.print(distance);
    //   Serial.print("cm \n");
    //   digitalWrite(25, HIGH);
    //   digitalWrite(26, LOW);
    // } else{
    //   Serial.print("Estado da Máquina: desligada \n ");
    //   Serial.print("A distância da prensa é: ");
    //   Serial.print(distance);
    //   Serial.print("cm \n");
    //   digitalWrite(25, LOW);
    //   digitalWrite(26, HIGH);
    prensa.estadoMaquina(distance);
    prensa.tempoLigada();
    // }
}