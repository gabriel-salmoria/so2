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
    * @brief Registers a component in the system. Assigns a port to them.
    *
    * @param component_port The port (ID) of the component to remove.
    * @return The port (ID) assigned to the component, or -1 if error (no available ports).
    */
    int registerComponent();

    /**
    * @brief Unregisters a component in the system (Marks their Port as available
    * to other future components).
    *
    * @param component_port The port (ID) of the component to remove.
    * @return 0 if success, -1 if error (invalid port).
    */
    int unregisterComponent(Port component_port);


    /**
     * @brief Registers a component as a consumer of a specific data type.
     *
     * @param component_port The port (ID) of the component to register.
     * @param dataType The data type the component is interested in.
     * @return 0 if success, -1 if error.
     */
    int registerConsumer(Port component_port, DataType dataType);

    /**
     * @brief Unregisters/removes a component as a consumer of a specific data type.
     *
     * @param component_port The port (ID) of the component to register.
     * @param dataType The data type the component is not interested anymore.
     * @return 1 if success, -1 if error (invalid port).
     */
    int unregisterConsumer(Port component_port, DataType dataType);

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
     * @brief Sends a message to the appropriate component(s).
     *
     * @param msg The Message object to send.
     * @return 0 if success, -1 if error.
     */
    int sendMessage(const Message& msg);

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
