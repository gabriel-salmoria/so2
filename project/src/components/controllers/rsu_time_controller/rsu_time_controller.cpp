#include "components/rsu_time_controller.hpp"
#include "helpers/packets.hpp" // For RSU_HEARTBEAT types
#include <iostream>
#include <chrono>
#include <thread>

// The RSU will publish a new heartbeat value every 100ms
const long long RSU_HEARTBEAT_PERIOD_US = 100000;

RsuTimeController::RsuTimeController(Communicator<RT_CSVP>* comm)
    : Component<RT_CSVP>("RSU_TIME_CONTROLLER", comm), _running(false) 
{
    // Initialize the DataEndpoint as a Producer for the RSU_HEARTBEAT
    _publisher = std::make_unique<DataEndpoint<int>>(
        _communicator,
        RSU_HEARTBEAT,
        0
    );
}

RsuTimeController::~RsuTimeController() {
    if (_running) {
        shutdown();
    }
}

void RsuTimeController::initialize() {
    _running = true;

    // Start the publisher endpoint. It will now listen for interest.
    _publisher->start(DataEndpointRole::Producer);

    // Start the main processing thread
    _process_thread = std::thread(&RsuTimeController::process, this);
    std::cout << "[" << _port << "] RSU Time Controller initialized." << std::endl;
}

void RsuTimeController::shutdown() {
    _running = false;
    
    // Stop the publisher endpoint first
    _publisher->stop();

    if (_process_thread.joinable()) {
        _process_thread.join();
    }
    std::cout << "[" << _port << "] RSU Time Controller shut down." << std::endl;
}

/**
 * @brief The main loop for the RSU.
 * It simply "publishes" a new value periodically. The DataEndpoint
 * handles the logic of who to send it to (i.e., any gateways
 * that have subscribed to RSU_HEARTBEAT_INTEREST).
 */
void RsuTimeController::process() {
    // Wait a moment for the gateway and network stack to be fully ready
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    std::cout << "[" << _port << "] RSU Time Controller starting broadcast loop..." << std::endl;

    while (_running) {
        // 1. Publish the new data. We send '0' as the payload doesn't matter.
        // The DataEndpoint will automatically wrap this in a MessagePacket
        // and send it to all subscribed consumers (the other gateways).
        // If no one is subscribed, it sends nothing.
        _publisher->publish(0);

        // 2. Sleep for the defined period
        std::this_thread::sleep_for(std::chrono::microseconds(RSU_HEARTBEAT_PERIOD_US));
    }
}

void RsuTimeController::handleMessage(const Message& msg) {
    // The RSU Time Controller does not need to receive any messages.
    (void)msg; // Unused parameter
}

