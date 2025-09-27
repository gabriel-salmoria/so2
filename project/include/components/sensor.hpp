#pragma once

#include "component.hpp"

template<typename Protocol>
class Sensor : public Component<Protocol> {
protected:
    float sampling_rate; // Frequency for readings
    float last_reading;  // To access last read value without new read
    bool data_ready;     // Indicates if there is new data to process

public:
    Sensor(Communicator<Protocol>* comm, float rate = 1.0f)
        : Component<Protocol>("SENSOR", comm),
          sampling_rate(rate), last_reading(0.0f), data_ready(false) {}
    
    virtual ~Sensor() = default;
    
    // --- Sensor's Contract (to be implemented by children classes) ---
    virtual float read() = 0;
    virtual bool calibrate() = 0;
    
    // --- Getters and Setters ---
    float getSamplingRate() const { return sampling_rate; }
    void setSamplingRate(float rate) { sampling_rate = rate; }
    
    bool hasNewData() const { return data_ready; }
    float getLastReading() const { return last_reading; }
};
