// criando a classe botão
class Botao {
private:
  //declarando os atributos dessa classe
  int8_t _pin;
  bool _estadoAtual;
  int8_t _ultimoEstado;

public:
  // Construtor da classse
  Botao(int8_t numPin) {
    _pin = numPin;
    pinMode(_pin, INPUT);
    _estadoAtual = false;
    _ultimoEstado = LOW;
  }

  // método para botão de apertar ou ligar ou desligar, conforme o ultimo toque
  int atualiza_on_off() {
    int8_t leitura = digitalRead(_pin);
    // verifica se o botão foi pressionado
    if (leitura == HIGH && _ultimoEstado == LOW) {
      alternaEstado();  // chama a função de alterar o estado do botão
    }
    _ultimoEstado = leitura;  // atualiza o último estado do botão
    return _ultimoEstado;
  }

  // método para alterar o estado da máquina para ligada e desligada
  void alternaEstado() {
    // altera o estado do botão
    _estadoAtual = !_estadoAtual;
    if (_estadoAtual) {
      Serial.println(F("Ligando Máquina\n"));
    } else {
      Serial.println(F("Desligando Máquina\n"));
    }
  }

  // método para ler o estado do botão
  int estado_botao() {
    int8_t leitura_atual = digitalRead(_pin);
    return leitura_atual;
  }
};
// Função de milis()
bool contadorTempo(unsigned long tempoDesejado, bool &contagemAtiva, unsigned long &inicioContagem) {
  if (!contagemAtiva) {
    inicioContagem = millis();
    contagemAtiva = true;
  }
  if (millis() - inicioContagem >= tempoDesejado) {
    return true;  // retorna true quando o tempo é atingido
  }
  return false;  // retorna false enquanto ainda está contando
}

// criando a classe do sensor de distancia
class SensorDistancia {
private:
  // declarando os atributos dessa classe
  int8_t _pinEcho;
  int8_t _pinTrig;

public:
  // constructor da classe
  SensorDistancia(int8_t numPinEcho, int8_t numPinTrig) {
    _pinEcho = numPinEcho;
    _pinTrig = numPinTrig;
    pinMode(_pinTrig, OUTPUT);
    pinMode(_pinEcho, INPUT);
  };

  // método para medir distancia
  uint8_t medirDistancia() {
    // comandos para medir a distância a partir de um sonar
    digitalWrite(_pinTrig, LOW);
    delayMicroseconds(2);
    digitalWrite(_pinTrig, HIGH);
    delayMicroseconds(10);
    digitalWrite(_pinTrig, LOW);
    // coletando o tempo de duração que teve um pulso
    unsigned long duration = pulseIn(_pinEcho, HIGH);
    // calcula a distância a partir da duração do pulso
    float distance = duration * 0.034 / 2;
    return distance;
  }
};

// classe da prensa
class PrensaMaquina {
  // declarando os atributos da classe e instanciando as classes dentro do sensor
private:
  // Instância do sensor de distância
  SensorDistancia sensor_distancia;
  Botao botaoLubrificante;
  // Definindo as variáveis da prensa
  uint _tempoDaTrocaDeLubrificante;
  uint8_t _atualDist;
  uint8_t _ultimaDist;
  bool _contagem2SegAtiva;
  bool _contagem5MinAtiva;
  bool _maquinaDesligada;
  unsigned long _inicioContagem2Seg;
  unsigned long _inicioContagem5Min;
  unsigned long _inicioLigada;
  unsigned long _tempoTotalLigada;
  bool _estadoMaquina;
  uint _tempoUsoLubrificante;
  bool _lubrificouUmaVez;
  uint _ultimaTroca;
  int8_t _pinLedAlerta;

public:
  // Construtor da classe
  PrensaMaquina(int pinEcho, int pinTrig, int numPin, int pinLedAlerta)
    : sensor_distancia(pinEcho, pinTrig), botaoLubrificante(numPin) {
    // Definindo o valor das variáveis internas
    _ultimaDist = sensor_distancia.medirDistancia();
    _contagem2SegAtiva = false;
    _contagem5MinAtiva = false;
    _maquinaDesligada = true;
    _tempoTotalLigada = 0;
    _inicioLigada = 0;
    _tempoDaTrocaDeLubrificante = 30000;
    _lubrificouUmaVez = false;
    _pinLedAlerta = pinLedAlerta;
    pinMode(_pinLedAlerta, OUTPUT);
  }

  // método para verificar o estado da máquina
  bool estadoMaquina() {
    _atualDist = sensor_distancia.medirDistancia();
    if (_maquinaDesligada) {
      if (_atualDist != _ultimaDist) {
        _estadoMaquina = true;
        _maquinaDesligada = false;
        _contagem5MinAtiva = false;
        _inicioLigada = millis();  // Inicia contagem do tempo ligada
        return true;
      } else {
        _estadoMaquina = false;
        return false;
      }
    }
    // contagem de 2 segundos para salvar a ultima distância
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
        _tempoTotalLigada += millis() - _inicioLigada;  // Adiciona o tempo de ligada antes de desligar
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
      _inicioLigada = millis();  // Atualiza o início
    }
    // Serial.print("Tempo total ligada: ");
    // Serial.print(_tempoTotalLigada / 1000);  // Tempo em segundos
    // Serial.println(" segundos \n");
  }

  // método para reiniciar a variavel da lubrificação da prensa
  void lubrificaPrensa() {
    // verifica o estado do botão
    if (botaoLubrificante.estado_botao() == HIGH) {
      _lubrificouUmaVez = true;          // altera a variavel auxiliar da conta
      _ultimaTroca = _tempoTotalLigada;  // configura a variavel auxiliar da conta
    }

    // condição para a conta do tempo de uso do lubrificante
    if (_lubrificouUmaVez) {
      _tempoUsoLubrificante = _tempoTotalLigada - _ultimaTroca;
    } else {
      _tempoUsoLubrificante = _tempoTotalLigada;
    }

    // condição que verifica se o lubrificante bateu o tempo de uso
    if (_tempoUsoLubrificante >= _tempoDaTrocaDeLubrificante) {
      static unsigned long ultimaMedida = 0;
      digitalWrite(_pinLedAlerta, HIGH);
      
      if (millis() - ultimaMedida >= 2000) {
        Serial.print("Lubrifique a prensa agora! \n");
        Serial.print("O tempo de Uso do lubrificante já ultrapassou em: ");
        Serial.print((_tempoUsoLubrificante / 1000) - 30);
        Serial.print(" segundos \n");
      }


    } else {
      static unsigned long ultimaMedida = 0;
      digitalWrite(_pinLedAlerta, LOW);
      if (millis() - ultimaMedida >= 2000) {
        ultimaMedida = millis();
        Serial.print("Tempo atual de uso do lubrificante: ");
        Serial.print(_tempoUsoLubrificante / 1000);
        Serial.print(" segundos \n");
      }
    }
  }
};
// instânciando as classes usadas no sistema
SensorDistancia sensorUltrassonico(18, 17);
PrensaMaquina prensa(18, 17, 34, 14);


void setup() {
  Serial.begin(9600);
  // definindo as portas dos LED's
  pinMode(25, OUTPUT);  // led verde
  pinMode(26, OUTPUT);  // led vermelho
}
void loop() {
  //configura as variáveis de contagem de tempo
  static unsigned long intervaloUltimaMedida = 0;
  unsigned long intervaloMedida = 1000;

  // chama o método para verificar a troca de lubrificante
  prensa.lubrificaPrensa();

  // condição para contagem
  if (millis() - intervaloUltimaMedida >= intervaloMedida) {
    intervaloUltimaMedida = millis();
    int8_t distancia = sensorUltrassonico.medirDistancia();

    //condição para verificar se a máquina está ligada
    if (prensa.estadoMaquina()) {
      Serial.print("Estado da Máquina: Ligada\n");
      Serial.print("A distância da prensa é: ");
      Serial.print(distancia);
      Serial.print("cm \n");
      digitalWrite(25, HIGH);
      digitalWrite(26, LOW);
      prensa.tempoLigada();
    } else {
      Serial.print("Estado da Máquina: desligada\n");
      Serial.print("A distância da prensa é: ");
      Serial.print(distancia);
      Serial.print("cm \n");
      digitalWrite(25, LOW);
      digitalWrite(26, HIGH);
      prensa.tempoLigada();
    }
  }
}
