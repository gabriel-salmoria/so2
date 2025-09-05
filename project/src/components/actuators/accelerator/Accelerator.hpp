#pragma once
#include "../../../../include/components/actuator.hpp"
#include "../../../api/rt_csvp.cpp"
#include <thread>

// Pacote de comando para este atuador
struct AcceleratorCommandPacket {
    int target_id;
    float target_percentage; // Ex: 0.0 a 100.0
} __attribute__((packed));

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