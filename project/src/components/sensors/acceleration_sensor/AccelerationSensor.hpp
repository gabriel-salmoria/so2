#pragma once
#include "components/sensor.hpp"
#include "api/rt_csvp.hpp"
#include <thread>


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
