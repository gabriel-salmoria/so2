#include "gateway.hpp"
#include "helpers/packets.hpp"

#include <chrono>
#include <random>
#include <stdexcept>
#include <iostream>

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
    rtt_sender_thread = std::thread(&Gateway::RTTSender, this);
    rtt_receiver_thread = std::thread(&Gateway::RTTReceiver, this);
}

void Gateway::RTTSender(){
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> value_dist(1, 10000);
    std::uniform_int_distribution<> sleep_dist(2000, 3000);

    while (true) {
        AppPacket packet_to_send;

        auto addr = this->_communicator->getAddress().paddr();

        for (int i = 0; i < 6; ++i) {
            packet_to_send.sender_mac[i] = static_cast<uint8_t>(addr.bytes[i]);
        }

        packet_to_send.new_flag = 1;
        packet_to_send.value = value_dist(gen);

        // Antigo
        //Message message_to_send(&packet_to_send, sizeof(packet_to_send));
        //this->_communicator->send(&message_to_send);
        // Novo
        this->_communicator->send(&packet_to_send, sizeof(packet_to_send));
        
        auto now = now_us();
        std::cout << "[Remetente] >>> Mensagem enviada. Dados: " << packet_to_send.value
        << " Timestamp: " << now << std::endl;

        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_dist(gen)));
    }
}


void Gateway::RTTReceiver(){
    while (true) {
        Message incoming_message;
        incoming_message.resize(sizeof(AppPacket));

        // A chamada receive() do communicator é bloqueante
        bool success = this->_communicator->receive(&incoming_message);

        AppPacket* packet = reinterpret_cast<AppPacket*>(incoming_message.data());
        auto now = now_us();

        std::cout << "[Receptor] <<< Mensagem recebida | Dados: " << packet->value << " | New: " << (int)packet->new_flag
        << " Timestamp: " << now << std::endl;

        if (packet->new_flag == 1) {
            AppPacket reply_packet;

            auto addr = this->_communicator->getAddress().paddr();

            for (int i = 0; i < 6; ++i) {
                reply_packet.sender_mac[i] = static_cast<uint8_t>(addr.bytes[i]);
            }
            reply_packet.new_flag = 0; // Marca como resposta
            reply_packet.value = packet->value;

            // Antigo
            // Message reply_message(&reply_packet, sizeof(reply_packet));
            // this->_communicator->send(&reply_message); // Usa o broadcast para responder
            // Novo
            this->_communicator->send(&reply_packet, sizeof(reply_packet));

            
        }
    }
}

// These methods are part of the component contract but are not used by the gateway's test logic.
void Gateway::process() {
    // The main logic is handled by the sender/receiver threads.
    // This method can remain empty or wait on the threads.
    rtt_sender_thread.join();
    rtt_receiver_thread.join();
}

void Gateway::shutdown() {
    _running = false;
    if (rtt_sender_thread.joinable()) rtt_sender_thread.join();
    if (rtt_receiver_thread.joinable()) rtt_receiver_thread.join();
}

void Gateway::handleMessage(const Message& msg) {
    // The RTT receiver has its own message handling loop.
}
