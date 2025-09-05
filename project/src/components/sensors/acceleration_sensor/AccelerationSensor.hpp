#pragma once
#include "../../../../include/components/sensor.hpp"
#include "../../../api/rt_csvp.cpp"
#include <thread>

// Pacote de dados específico para este sensor
struct AccelerationDataPacket {
    int sensor_id;
    float Acceleration_ms2;
} __attribute__((packed));

class AccelerationSensor : public Sensor<RT_CSVP> {
public:
    AccelerationSensor(int id, Communicator<RT_CSVP>* comm);
    ~AccelerationSensor();

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const Message& msg) override;

    float read() override;
    bool calibrate() override;

private:
    std::thread _process_thread;
    bool _running;
};