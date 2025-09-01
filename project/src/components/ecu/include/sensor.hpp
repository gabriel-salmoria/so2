#pragma once

#include "component.hpp"

template<typename Protocol>
class Sensor : public Component<Protocol> {
protected:
    float sampling_rate; // frequencia que o sensor realiza as leituras (intervalo entre as medições). Ex: 0.5f são 5 leituras por segundo
    float last_reading; // para acessar a ultima leitura sem precisar fazer uma nova medição
    bool data_ready; // indica se existe um novo dado p/ processamento

public:
    Sensor(const std::string& sensor_id, Communicator<Protocol>* comm, float rate = 1.0f)
        : Component<Protocol>(sensor_id, "SENSOR", comm), 
          sampling_rate(rate), last_reading(0.0f), data_ready(false) {}
    
    virtual ~Sensor() = default;
    
    // Métodos específicos de sensor
    virtual float read() = 0;
    virtual bool calibrate() = 0;
    
    float getSamplingRate() const { return sampling_rate; }
    void setSamplingRate(float rate) { sampling_rate = rate; }
    
    bool hasNewData() const { return data_ready; }
    float getLastReading() const { return last_reading; }
};

