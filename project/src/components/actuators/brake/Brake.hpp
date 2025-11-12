#pragma once
#include "components/actuator.hpp"
#include "api/rt_csvp.hpp"
#include <thread>
#include "api/data_endpoint.hpp"
#include <memory>

class Brake : public Actuator<RT_CSVP> {
public:
    Brake(Communicator<RT_CSVP>* comm);
    ~Brake();

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const MessagePacket& msg) override;
    void data_processing_loop();
private:
    std::thread _data_processing_thread;
    std::thread _process_thread;
    bool _running;
    std::unique_ptr<DataEndpoint<float>> _subscriber;
};
