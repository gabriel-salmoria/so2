#pragma once

#include <string>
#include <iostream> // Included for std::cout

#include "api/communicator.hpp"
#include "helpers/packets.hpp"
#include "helpers/shm_layout.hpp"

template<typename Protocol>
class Component {
public:
    Component(const std::string& component_type, Communicator<Protocol>* comm)
    : _type(component_type), _communicator(comm), _active(false)
    {
        _port = comm->get_port(); // Get port from communicator
    }
    virtual ~Component() = default;

    // --- Contract Methods (to be implemented by child classes)
    virtual void initialize() = 0;
    virtual void process() = 0;
    virtual void shutdown() = 0;
    virtual void handleMessage(const MessagePacket& msg) = 0; // Lógica para reagir a mensagens

    // --- Lifecycle Control Methods (concrete)
    virtual void start() {
        _active = true;
        initialize();
        std::cout << "[" << _port << "] Component " << _type << " started." << std::endl;
    }

    virtual void stop() {
        _active = false;
        shutdown();
        std::cout << "[" << _port << "] Component " << _type << " started." << std::endl;
    }

    // --- Getters ---
    bool isActive() const { return _active; }
    Port getPort() const { return _port; }
    std::string getType() const { return _type; }

protected:
    std::string _type;
    Communicator<Protocol>* _communicator;
    bool _active;
    Port _port;
};
