#pragma once
#include "components/sensor.hpp"
#include "api/rt_csvp.hpp"
#include <thread>

class TimeSensor : public Sensor<RT_CSVP> {
public:
    TimeSensor(Communicator<RT_CSVP>* comm);
    ~TimeSensor();

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const MessagePacket& msg) override;
    void RTTSender();
    void RTTReceiver();

    float read() override;
    bool calibrate() override;

private:
    std::thread _sender_thread;
    std::thread _receiver_thread;
    bool _running;
};
