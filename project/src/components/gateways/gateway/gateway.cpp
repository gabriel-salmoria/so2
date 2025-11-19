#include "gateway.hpp"
#include "helpers/packets.hpp"

#include <stdexcept>
#include <sys/time.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>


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
    MessagePacket received_msg;
    MessagePacket* packet = &received_msg;

    auto addr = this->_communicator->getAddress().paddr();

    while (true){
        if (!this->_communicator->receive(&received_msg)){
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

void Gateway::handleMessage(const MessagePacket& msg) {
    // The RTT receiver has its own message handling loop.
}
