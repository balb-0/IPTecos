// importando a biblioteca do sensor de temperatura
#include "DHT.h"

// cria a classe sensor de temperatura
class SensorTemp 
{
  private:
    DHT& sensor;
    
    int medirTemp() 
    {
      delay(2000);
      float t = sensor.readTemperature();
      // condição para verificar se o sensor foi realmente ligado
      if (isnan(t)) 
      {
        Serial.println(F("Failed to read from DHT sensor!"));
      } 
      else 
      {
        Serial.print(F("Temperature: "));
        Serial.print(t);
        Serial.print(F("°C \n"));
      }

      return t;
    }

  public:
    // Construtor
    SensorTemp(DHT& sensorObject) : sensor(sensorObject){}
    // método para medir a temperatura e imprimir ela
    bool alertarCrise()
    {
      float t = medirTemp();

      if(t>=50)
      {
        return true;
      }
      else
      {
        return false;
      }
    }
};