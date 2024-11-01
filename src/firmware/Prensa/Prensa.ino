// criando a classe botão
class Botao{
  private:
  int pin;
  bool estadoAtual;
  int ultimoEstado;
  public:
  // Construtor
  Botao(int numPin) {
    pin = numPin;
    pinMode(pin, INPUT);
    estadoAtual = false;
    ultimoEstado = LOW;
  }
  int atualiza(){
    int leitura = digitalRead(pin);
    // verifica se o botão foi pressionado
    if (leitura == HIGH && ultimoEstado == LOW) {
      alternaEstado(); // chama a função de alterar o estado do botão
    }
    ultimoEstado = leitura; // atualiza o último estado do botão
    return ultimoEstado;
  }
  void alternaEstado(){
    // altera o estado do botão
    estadoAtual = !estadoAtual;
    if (estadoAtual) {
      Serial.println(F("Ligando Máquina"));
    }
    else {
      Serial.println(F("Desligando Máquina"));
    }
  }
};
// Função de milis()
bool contadorTempo(unsigned long tempoDesejado, bool &contagemAtiva, unsigned long &inicioContagem) {
  if (!contagemAtiva) {
    inicioContagem = millis();
    contagemAtiva = true;
  }
  if (millis() - inicioContagem >= tempoDesejado) {
    return true; // Retorna true quando o tempo é atingido
  }
  return false; // Retorna false enquanto ainda está contando
}
class SensorDistancia {
  private:
  int _pinEcho;
  int _pinTrig;
  public:
  SensorDistancia(int numPinEcho, int numPinTrig) {
    _pinEcho = numPinEcho;
    _pinTrig = numPinTrig;
    pinMode(_pinTrig, OUTPUT);
    pinMode(_pinEcho, INPUT);
  };
  int medirDistancia() {
    // comandos para medir a distância a partir de um sonar
    digitalWrite(_pinTrig, LOW);
    delayMicroseconds(2);
    digitalWrite(_pinTrig, HIGH);
    delayMicroseconds(10);
    digitalWrite(_pinTrig, LOW);
    // coletando o tempo de duração que teve um pulso
    int duration = pulseIn(_pinEcho, HIGH);
    // calcula a distância a partir da duração do pulso
    float distance = duration * 0.034 / 2;
    return distance;
  }
};
class PrensaMaquina {
  private:
  // Instância do sensor de distância
  SensorDistancia sensor;
  // Definindo as variáveis da prensa
  int _atualDist;
  int _ultimaDist;
  bool _contagem2SegAtiva;
  bool _contagem5MinAtiva;
  bool _maquinaDesligada;
  unsigned long _inicioContagem2Seg;
  unsigned long _inicioContagem5Min;
  unsigned long _inicioLigada;
  unsigned long _tempoTotalLigada;
  bool _estadoMaquina;
  public:
  // Construtor
   PrensaMaquina(int pinEcho, int pinTrig) : sensor(pinEcho, pinTrig){
        // Definindo o valor das variáveis internas
        _ultimaDist = 0;
        _contagem2SegAtiva = false;
        _contagem5MinAtiva = false;
        _maquinaDesligada = false;
        _tempoTotalLigada = 0;
        _inicioLigada = 0;
    }
  // Método para verificar o estado da máquina
  bool estadoMaquina() {
    _atualDist = sensor.medirDistancia();
    if (_maquinaDesligada) {
      if (_atualDist != _ultimaDist) {
        _estadoMaquina = true;
        _maquinaDesligada = false;
        _contagem5MinAtiva = false;
        _inicioLigada = millis(); // Inicia contagem do tempo ligada
        return true;
      } else {
        _estadoMaquina = false;
        return false;
      }
    }
    // contagem de 2segundos para salvar a ultima distância
    if (contadorTempo(2000, _contagem2SegAtiva, _inicioContagem2Seg)) {
      _ultimaDist = _atualDist;
    }
    // inicio da lógica para identificar se a máquina está desligada
    if (_atualDist == _ultimaDist) {
      if (!_contagem5MinAtiva) {
        _contagem5MinAtiva = true;
        _inicioContagem5Min = millis();
      }
      // assim que a distância se igualar começa uma contagem de 5 min para ver se a máquina fica ocisa mesmo se continuar ele coloca a máquina como desligada
      if (contadorTempo(10000, _contagem5MinAtiva, _inicioContagem5Min)) {
        _maquinaDesligada = true;
        _estadoMaquina = false;
        _tempoTotalLigada += millis() - _inicioLigada; // Adiciona o tempo de ligada antes de desligar
        return false;
      }
    } else {
      _contagem5MinAtiva = false;
    }
    _estadoMaquina = true;
    return true;
  }
  // Método para mostrar o tempo total ligada
  void tempoLigada() {
    if (_estadoMaquina) {
      // Adiciona tempo atual ao total se ainda estiver ligada
      _tempoTotalLigada += millis() - _inicioLigada;
      _inicioLigada = millis(); // Atualiza o início
    }
    Serial.print("Tempo total ligada: ");
    Serial.print(_tempoTotalLigada / 1000); // Tempo em segundos
    Serial.println(" segundos");
  }
};
// instânciando as classes
SensorDistancia sensorUltrassonico(17, 18);
PrensaMaquina prensa(17, 18);
void setup() {
  Serial.begin(9600);
  // definindo as portas dos LED's
  pinMode(25, OUTPUT); // led verde
  pinMode(26, OUTPUT); // led vermelho
}
void loop() {
  // Chamanda o método que mede a distância e guarda a distância em uma variável
  int distance = sensorUltrassonico.medirDistancia();
  delay(1000);
  // condição para imprimir quando a máquina está ligada e quando ela está desligada
  if (prensa.estadoMaquina()) {
    Serial.print("Estado da Máquina: Ligada \n ");
    Serial.print(distance);
    Serial.print("cm \n");
    digitalWrite(25, HIGH);
    digitalWrite(26, LOW);
    prensa.tempoLigada();
  } else {
    Serial.print("Estado da Máquina: desligada \n ");
    Serial.print("A distância da prensa é: ");
    Serial.print(distance);
    Serial.print("cm \n");
    digitalWrite(25, LOW);
    digitalWrite(26, HIGH);
    prensa.tempoLigada();
  }
}