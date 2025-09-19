#pragma once

#include "components/component.hpp"
#include <bitset>
#include <map>
#include <list>
#include <thread>

#include "helpers/shm_layout.hpp"


class Gateway : public Component<RT_CSVP> {

public:

    Gateway(int gateway_id, Communicator<RT_CSVP>* comm);
    ~Gateway() override;

    void initialize() override;
    void process() override;
    void shutdown() override;
    void handleMessage(const Message& msg) override;

    /**
     * @brief Checks the mailbox for new messages or requests.
     *
     * @return 0 if success, -1 if error.
     */
    int checkMailbox();

    /**
     * @brief Handles an incoming message request from a component.
     *
     * @param req The GatewayRequest object containing the request details.
     * @return 0 if success, -1 if error.
     */
    int handleMessageRequest(const GatewayRequest req);

    /**
     * @brief Main loop for the gateway, handling communication and events.
     *
     * @return 0 if success, -1 if error.
     */
    int gatewayLoop();

    void RTTSender();

    void RTTReceiver();


protected:
    SharedMemoryLayout* shm_layout;
    std::thread rtt_sender_thread;
    std::thread rtt_receiver_thread;

    bool isGateway;
    /**
    * @brief Tracks which component ports are currently in use in the system.
    */
    std::bitset<MAX_COMPONENTS> bitmap;

    /**
     * @brief Maps data types to lists of component ports that are interested in those data types.
     * Accepts negative values.
     */
    std::map<DataType, std::list<Port>> consumers;

    /**
     * @brief Maps component ports to lists of data types they are interested in.
     * Accepts negative values.
     */
    std::map<Port, std::list<DataType>> subscriptions;

};
