#pragma once

#include <iostream>
#include <memory>
#include <atomic> // Para std::atomic

#include "helpers/observer_interfaces.hpp"
#include "helpers/packets.hpp"
#include "helpers/ethernet.hpp"
#include "helpers/traits.hpp"

#include "api/protocol.hpp"
#include "api/nic.hpp"
#include "api/shared_memory_engine.hpp"
#include "api/raw_socket_engine.hpp"
#include "api/rt_csvp.hpp"
#include "api/ptp.hpp"
#include "api/gmp.hpp" // Inclui o GMP

/**
 * @class Communicator
 * @brief Acts as the main entry point for the application to interact with the communication stack.
 *
 * This class observes a Channel (Protocol), listening for messages on a specific Port.
 * It provides a simple, blocking send/receive interface for the application and now manages
 * the entire lifecycle of the underlying communication stack (Engines, NICs, Protocol).
 */
template <typename Channel>
class Communicator : public Concurrent_Observer<typename Channel::MessagePacket*, typename Channel::Port>
{
public:
    // --- Type Definitions ---
    using Observer = Concurrent_Observer<typename Channel::MessagePacket*, typename Channel::Port>;
    using Address = typename Channel::Address;
    using Port = typename Channel::Port;


public:
    // --- Method declaration ---
    // Constructs a communicator (maybe with two engines, according to parameter received)
    explicit Communicator(bool enable_network_interface = false);

    //Destructor. Detaches the communicator from the channel.
    ~Communicator();

    // Broadcasts a message
    bool send(const void* data, unsigned int size);

    // Blocking call, message object needs to be instantiated before call
    bool receive(MessagePacket* message);

    bool subscribe(commandType com, DataType data);

    // Getters
    const Address& getAddress() const { return _address; }
    Port get_port() const { return _port; }


private:
    // Actual receiving of packet -> callback function called by the Channel when a packet arrives for our port.
    void update(Port port, MessagePacket* buf);

private:
     // --- Communication Stack Members ---
    // The Communicator now owns the entire stack using smart pointers.
    // (Smart pointers are destroyed when its owner is, in the correct order)
    std::unique_ptr<SharedMemoryEngine> _shm_engine;
    std::unique_ptr<RawSocketEngine> _raw_socket_engine; // Only created for the Gateway
    std::unique_ptr<NIC> _shm_nic;
    std::unique_ptr<NIC> _raw_socket_nic; // Only created for the Gateway
    std::unique_ptr<Channel> _channel;
    std::unique_ptr<PTP> _sptp_protocol;
    std::unique_ptr<GMP> _gmp_protocol; // Protocolo GMP

    Port _port;        // The port this communicator is bound to
    Address _address;  // The full address this communicator is bound to
    std::atomic<int> _current_group_id; // Estado de grupo centralizado
};


// --- Method Implementations ---

template <typename Channel>
Communicator<Channel>::Communicator(bool enable_network_interface)
{
    _current_group_id.store(0); // Inicializa com o grupo padrão
    // Initialize the shared memory and get my port
    _shm_engine = std::make_unique<SharedMemoryEngine>(enable_network_interface);
    _port = _shm_engine->getPort();
    std::cout << "[Communicator] SharedMemoryEngine initialized. Port: " << (int)_port<< std::endl;

    // Create the NIC that will operate over the shared memory engine.
    _shm_nic = std::make_unique<NIC>(_shm_engine.get());

    // Conditionally initialize the Raw Socket interface for inter-VM communication.
    if (enable_network_interface) {
        // Passa o estado do grupo para a engine
        _raw_socket_engine = std::make_unique<RawSocketEngine>(&_current_group_id);

        _raw_socket_nic = std::make_unique<NIC>(_raw_socket_engine.get());
        auto mac = Ethernet::Address(_raw_socket_engine->get_self_mac_address());
        _address = Address(mac, _port);
    }

    // Initialize RT_CSVP (second NIC is a raw pointer if it doesn't exist)
    _channel = std::make_unique<Channel>(_shm_nic.get(), _raw_socket_nic.get());

    // Construct the full address using the dynamic port. The MAC address part is null for SHM.
    if (!_raw_socket_engine) _address = typename Channel::Address(Ethernet::Address(), _port);

    // Attach this communicator as an observer to the channel to receive messages for its port.
    _channel->attach(this, (Port)1);

    if (enable_network_interface && _raw_socket_nic) {
        // PTP deve ser criado primeiro
        _sptp_protocol = std::make_unique<PTP>(_raw_socket_nic.get());

        // GMP é criado, recebendo o estado e o ponteiro do PTP
        _gmp_protocol = std::make_unique<GMP>(_raw_socket_nic.get(), &_current_group_id, _sptp_protocol.get());
    }
}

template <typename Channel>
Communicator<Channel>::~Communicator() {
    std::cout << "[Communicator] Destructor called for port " << static_cast<int>(_port) << std::endl;

    if (_channel) {
        _channel->detach(this, _port);
    }

}

template <typename Channel>
bool Communicator<Channel>::send(const void* data, unsigned int size) {
    if (data == nullptr || size == 0 || size > Traits<RT_CSVP>::MTU || size > 1500) {
        return false;
    }
    // The destination for a generic send is a publish on the internal network.
    // We will later add a send_to for external communication.
    typename Channel::Address destination(Ethernet::BROADCAST, 1); // Port 0 signifies publish
    return (_channel->send(_address, destination, data, size) > 0);
}


template <typename Channel>
bool Communicator<Channel>::receive(MessagePacket* message)
{
    MessagePacket* buf = Observer::updated_for(Traits<Communicator<Channel>>::RECEIVE_TIMEOUT);

    if (!buf) {
        return false; // Timeout occurred.
    }
    typename Channel::Address from;
    int payload_size = _channel->receive(buf, from, message, sizeof(MessagePacket));

    _channel->free(buf, from);
    return (payload_size > 1);
}

template <typename Channel>
void Communicator<Channel>::update(Port port, MessagePacket* buf)
{
    Observer::update(port, buf);
}


template <typename Channel>
bool Communicator<Channel>::subscribe(commandType com, DataType data) {
    return _shm_engine->subscribe(com, data);
}