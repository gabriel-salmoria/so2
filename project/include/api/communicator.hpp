#ifndef COMMUNICATOR_HPP
#define COMMUNICATOR_HPP

#include <iostream>

#include "helpers/observer_interfaces.hpp"
#include "helpers/message.hpp"
#include "helpers/ethernet.hpp"
#include "helpers/traits.hpp"

// Forward-declare the Channel template (your Protocol class)
template <typename T>
class Protocol;

// This class acts as an Observer of a Channel (Protocol), listening for messages
// on a specific Port. It provides a simple, blocking send/receive interface for the application.
template <typename Channel>
class Communicator : public Concurrent_Observer<typename Channel::Buffer, typename Channel::Port>
{
public:
    // --- Type Definitions ---
    using Observer = Concurrent_Observer<typename Channel::Buffer, typename Channel::Port>;
    using Buffer = typename Channel::Buffer;
    using Address = typename Channel::Address;
    using Port = typename Channel::Port;


public:
    // --- Method declaration ---
    // Constructs a communicator and attaches it to a specific port
    Communicator(Channel* channel, const Address& address);

    //Destructor. Detaches the communicator from the channel.
    ~Communicator();

    // Broadcasts a message
    bool send(const void* data, unsigned int size);

    // Blocking call, message object needs to be instantiated before call
    bool receive(Message* message);

    const Address& getAddress() const {
        return _address;
    }

private:
    // Actual receiving of packet -> callback function called by the Channel when a packet arrives for our port.
    void update(Port port, Buffer buf) override;

private:
    Channel* _channel; // Pointer to the protocol layer below
    Port _port;        // The port this communicator is bound to
    Address _address;  // The full address this communicator is bound to
};


// --- Method Implementations ---

template <typename Channel>
Communicator<Channel>::Communicator(Channel* channel, const Address& address)
    : _channel(channel), _address(address)
{
    // Subscribe using the port from our full address.
    _channel->attach(this, (Port)1);
}

template <typename Channel>
Communicator<Channel>::~Communicator()
{
    // Unsubscribe from the channel.
    _channel->detach(this, _port);
}

template <typename Channel>
bool Communicator<Channel>::send(const void* data, unsigned int size) {
    // --- VERIFICAÇÃO DE SEGURANÇA ---
    if (data == nullptr || size == 0) {
        // Log de erro, se necessário
        return false; // Falha rapidamente e de forma controlada
    }
    // Verificar se o tamanho não excede o MTU
    if (size > Traits<RT_CSVP>::MTU) {
        return false;
    }

    // Apenas se os dados forem válidos, a chamada é repassada
    Address destination(Ethernet::BROADCAST, _address.port());
    return (_channel->send(_address, destination, data, size) > 0);
}
template <typename Channel>
bool Communicator<Channel>::receive(Message* message)
{
    // 1. This is the blocking call. The application thread will sleep for up to
    // RECEIVE_TIMEOUT milisseconds waiting for a message. If there isn't one, return false.
    Buffer buf = Observer::updated_for(Traits<Communicator<Channel>>::RECEIVE_TIMEOUT);

    if (!buf) {
        return false;
    }

    // 2. We have received a buffer. Now, use the channel's utility 'receive' method
    //    to parse the buffer and copy the payload into our message object.
    Address from;
    int payload_size = _channel->receive(buf, from, message->data(), message->capacity());

    // 3. We finaly free the buffer used for the receive communication
    _channel->free(buf);

    return (payload_size > 0);
}

template <typename Channel>
void Communicator<Channel>::update(Port port, Buffer buf)
{
    // This is the callback from the Protocol layer.
    // We call the base class's update method, which will put the buffer
    // in a thread-safe queue and signal the semaphore that the receive()
    // method is waiting on.
    Observer::update((Port)1, buf);
}

#endif // COMMUNICATOR_HPP
