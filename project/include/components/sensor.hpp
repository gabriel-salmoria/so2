#pragma once

#include "component.hpp"

template<typename Protocol>
class Sensor : public Component<Protocol> {
protected:
    float sampling_rate; // frequencia que o sensor realiza as leituras (intervalo entre as medições).
    float last_reading; // para acessar a ultima leitura sem precisar fazer uma nova medição
    bool data_ready; // indica se existe um novo dado p/ processamento

public:
    // --- AJUSTE AQUI: de std::string para int ---
    Sensor(int sensor_id, Communicator<Protocol>* comm, float rate = 1.0f)
        : Component<Protocol>(sensor_id, "SENSOR", comm), // Passa o ID como int
          sampling_rate(rate), last_reading(0.0f), data_ready(false) {}
    
    virtual ~Sensor() = default;
    
    // --- Contrato do Sensor (métodos a serem implementados pelas classes filhas) ---
    virtual float read() = 0;
    virtual bool calibrate() = 0;
    
    // --- Getters e Setters ---
    float getSamplingRate() const { return sampling_rate; }
    void setSamplingRate(float rate) { sampling_rate = rate; }
    
    bool hasNewData() const { return data_ready; }
    float getLastReading() const { return last_reading; }
    
    // Lembre-se que esta classe continua abstrata por dois motivos:
    // 1. Ela não implementa os métodos puros da classe Component (initialize, etc.).
    // 2. Ela introduz seus próprios métodos puros (read, calibrate).
};