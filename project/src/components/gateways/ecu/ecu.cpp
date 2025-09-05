#include "ecu.hpp"
#include <chrono>
#include <random>
#include <iostream>

ECU::ECU(int id, Communicator<RT_CSVP>* comm)
    : Gateway<RT_CSVP>(id, comm), _running(false)
{}

ECU::~ECU() {
    if (_running) {
        shutdown();
    }
}

void ECU::initialize() {
    _running = true;
    // Lança as duas threads, que começarão a executar seus loops
    _sender_thread = std::thread(&ECU::sender_loop, this);
    _receiver_thread = std::thread(&ECU::receiver_loop, this);
    std::cout << "[" << _id << "] Threads da ECU iniciadas." << std::endl;
}

void ECU::shutdown() {
    _running = false;
    // Espera as threads terminarem
    if (_sender_thread.joinable()) _sender_thread.join();
    if (_receiver_thread.joinable()) _receiver_thread.join();
    std::cout << "[" << _id << "] Threads da ECU finalizadas." << std::endl;
}

void ECU::process() {
    // A lógica principal agora está nas threads.
    // O método process pode ser usado para monitoramento ou outras tarefas.
    // Por enquanto, apenas esperamos para manter o processo principal vivo.
    if (_sender_thread.joinable()) _sender_thread.join();
    if (_receiver_thread.joinable()) _receiver_thread.join();
}

// A lógica de tratamento de mensagem foi movida para o loop de recebimento por simplicidade,
// mas poderia ser chamada a partir dele.
void ECU::handleMessage(const Message& msg) {}

void ECU::sender_loop() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> value_dist(1, 10000);
    std::uniform_int_distribution<> sleep_dist(2000, 5000);

    while (_running) {
        AppPacket packet_to_send;
        packet_to_send.sender_mac = this->_communicator->getAddress().paddr();
        packet_to_send.new_flag = 1;
        packet_to_send.value = value_dist(gen);

        Message message_to_send(&packet_to_send, sizeof(packet_to_send));

        if (this->broadcast(message_to_send)) { // Usa o broadcast herdado do Gateway
             std::cout << "[Remetente] >>> Mensagem enviada. Dados: " << packet_to_send.value << std::endl;
        } else {
             std::cerr << "[Remetente] Falha ao enviar mensagem." << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_dist(gen)));
    }
}

void ECU::receiver_loop() {
    while (_running) {
        Message incoming_message;
        incoming_message.resize(sizeof(AppPacket));

        // A chamada receive() do communicator é bloqueante
        bool success = this->_communicator->receive(&incoming_message);

        if (success && incoming_message.size() == sizeof(AppPacket)) {
            AppPacket* packet = reinterpret_cast<AppPacket*>(incoming_message.data());

            // Não processa pacotes enviados por nós mesmos
            if (memcmp(packet->sender_mac.bytes, this->_communicator->getAddress().paddr().bytes, 6) == 0) {
                continue;
            }

            std::cout << "[Receptor] <<< Mensagem recebida | Dados: " << packet->value << " | New: " << (int)packet->new_flag << std::endl;

            // Lógica de retransmissão
            if (packet->new_flag == 1) {
                AppPacket reply_packet;
                reply_packet.sender_mac = this->_communicator->getAddress().paddr();
                reply_packet.new_flag = 0; // Marca como resposta
                reply_packet.value = packet->value;

                Message reply_message(&reply_packet, sizeof(reply_packet));
                this->broadcast(reply_message); // Usa o broadcast para responder
            }
        }
    }
}