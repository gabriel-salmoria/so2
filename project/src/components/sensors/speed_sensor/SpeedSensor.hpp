#pragma once
#include "components/sensor.hpp"
#include "api/rt_csvp.hpp"
#include <semaphore.h>
#include <thread>
#include <vector>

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

    void interestSender();
    void interestReceiver();


private:
    std::thread _process_thread;
    bool _running;

    std::thread _interest_sender;
    std::thread _interest_receiver;

    sem_t listener_semaphore;

    Port requester_port;
    uint8_t requester_mac[6];
    float period = 0;
};
