#pragma once

#include "components/component.hpp"
#include <bitset>
#include <map>
#include <list>
#include <thread>

#include "helpers/shm_layout.hpp"


class Gateway : public Component<RT_CSVP> {

public:

    explicit Gateway(Communicator<RT_CSVP>* comm);
    ~Gateway() override;

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const MessagePacket& msg) override;

private:
    // These methods handle the RTT test logic.
    void RTTSender();
    void RTTReceiver();

    std::thread rtt_sender_thread;
    std::thread rtt_receiver_thread;
    bool _running;
};
