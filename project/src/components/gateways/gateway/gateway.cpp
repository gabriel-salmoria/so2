#include "gateway.hpp"
#include "helpers/packets.hpp"

#include <chrono>
#include <random>
#include <stdexcept>
#include <iostream>




void print(MessagePacket* packet){
    // lets print the whole packet
    std::cout << "[gateway] packet details: " << " sender mac: ";
    for (int i = 0; i < 6; ++i) {
        std::cout << std::hex << static_cast<int>(packet->sender_mac[i]);
        if (i < 5) std::cout << ":";
    }
    // lets print the whole packet
    std::cout << " receiver mac: ";
    for (int i = 0; i < 6; ++i) {
        std::cout << std::hex << static_cast<int>(packet->receiver_mac[i]);
        if (i < 5) std::cout << ":";
    }

    std::cout << " Sender Port: " << std::dec << static_cast<int>(packet->sender_port);
    std::cout << " Receiver Port: " << static_cast<int>(packet->receiver_port);
    std::cout << " Data Type: " << static_cast<int>(packet->data_type);
    std::cout << " Data: " << packet->data.i;
    std::cout << " New Flag: " << static_cast<int>(packet->new_flag) << std::endl;
}


// The constructor is now simplified, calling the base class constructor.
Gateway::Gateway(Communicator<RT_CSVP>* comm)
    : Component<RT_CSVP>("GATEWAY", comm), _running(false)
{
    // The base class constructor already fetched the port (which should be 1).
    if (this->_port != 1) {
        throw std::runtime_error("Gateway error: Did not receive the expected Port 1.");
    }
}

Gateway::~Gateway() {
    if (_running) {
        shutdown();
    }
}

void Gateway::initialize() {
    _running = true;
    this->process();
}

void Gateway::process() {
    Message received_msg;
    received_msg.resize(sizeof(MessagePacket));

    auto addr = this->_communicator->getAddress().paddr();

    while (true){
        if (!this->_communicator->receive(&received_msg)){
            continue;
        }

        auto* packet = reinterpret_cast<MessagePacket*>(received_msg.data());

        bool to_me = true;

        // from another machine and the address is not mine or broadcast
        if (packet->sender_mac[0] != 0 and packet->sender_mac[1] != 0) {
            for (int i = 0; i < 6; i++){
                if (packet->receiver_mac[i] != addr.bytes[i] and packet->receiver_mac[i] != 0xff){
                    to_me = false;
                }
            }
        }


        if (!to_me){
            continue;
        }
        // send to other vms
        if (packet->sender_mac[0] == 0 and packet->sender_mac[1] == 0) {
            MessagePacket response_packet;
            memcpy(&response_packet, packet, sizeof(MessagePacket));

            // AQUI É O PROBLEMA BIBINHO:
            if (packet->receiver_port != 1) {
                response_packet.receiver_port = packet->receiver_port;
            } else {
                response_packet.receiver_port = 0;
            }

            for (int i = 0; i < 6; ++i) {
                response_packet.sender_mac[i] = addr.bytes[i];
                response_packet.receiver_mac[i] = packet->receiver_mac[i];
            }

            this->_communicator->send(&response_packet, sizeof(response_packet));
        }
        else {
            MessagePacket response_packet;
            memcpy(&response_packet, packet, sizeof(MessagePacket));

            for (int i = 0; i < 6; i++) {
                response_packet.receiver_mac[i] = 0;
            }

            this->_communicator->send(&response_packet, sizeof(response_packet));
        }
    }
}

void Gateway::shutdown() {
    _running = false;
    if (rtt_sender_thread.joinable()) rtt_sender_thread.join();
    if (rtt_receiver_thread.joinable()) rtt_receiver_thread.join();
}

void Gateway::handleMessage(const Message& msg) {
    // The RTT receiver has its own message handling loop.
}
