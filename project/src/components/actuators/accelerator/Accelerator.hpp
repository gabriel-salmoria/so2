#pragma once
#include "components/actuator.hpp"
#include "api/rt_csvp.hpp"
#include <thread>

class Accelerator : public Actuator<RT_CSVP> {
public:
    Accelerator(int id, Communicator<RT_CSVP>* comm);
    ~Accelerator();

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const Message& msg) override;

private:
    std::thread _receiver_thread;
    std::thread _process_thread;
    bool _running;
};
