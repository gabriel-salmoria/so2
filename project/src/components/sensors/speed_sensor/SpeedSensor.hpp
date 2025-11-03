#pragma once
#include "components/sensor.hpp"
#include "api/rt_csvp.hpp"
#include <thread>
#include <vector>
#include "api/data_end_point.hpp"
#include <random>

class SpeedSensor : public Sensor<RT_CSVP> {
public:
    SpeedSensor(Communicator<RT_CSVP>* comm);
    ~SpeedSensor();

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const Message& msg) override;

    float read() override;
    bool calibrate() override;


private:
    std::thread _process_thread;
    bool _running;
    std::unique_ptr<DataEndpoint<float>> _publisher;
    std::mt19937 _gen; // O gerador
    std::uniform_real_distribution<> _distrib;
};
