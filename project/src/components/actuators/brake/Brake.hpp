#pragma once
#include "components/actuator.hpp"
#include "api/rt_csvp.hpp"
#include "api/shm_layout.hpp"
#include <thread>

// Pacote de comando para este atuador
struct BrakeCommandPacket {
    int target_id;
    float target_percentage; // Ex: 0.0 a 100.0
} __attribute__((packed));

class Brake : public Actuator<RT_CSVP> {
public:
    Brake(int id, Communicator<RT_CSVP>* comm);
    ~Brake();

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const Message& msg) override;

private:
    std::thread _receiver_thread;
    std::thread _process_thread;
    bool _running;
};
