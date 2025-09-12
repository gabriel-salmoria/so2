#include "Brake.hpp"
#include <iostream>
#include <chrono>

Brake::Brake(int id, Communicator<RT_CSVP>* comm)
    : Actuator<RT_CSVP>(id, comm, 0.0f, 100.0f), _running(false) {} // Limites de 0 a 100%

Brake::~Brake() {
    if (_running) shutdown();
}

void Brake::initialize() {
    _running = true;
    _process_thread = std::thread(&Brake::process, this);
    _receiver_thread = std::thread(&Brake::handleMessage, this, Message()); // Inicia a thread de recebimento
}

void Brake::shutdown() {
    _running = false;
    if (_process_thread.joinable()) _process_thread.join();
    if (_receiver_thread.joinable()) _receiver_thread.join();
}

void Brake::process() {
    while (_running) {
        // Simula o atuador ajustando seu estado para o alvo
        if (current_state > target_state) current_state -= 0.5f;

        std::cout << "[" << _id << "] Brake: Estado Atual=" << current_state
                  << "%, Alvo=" << target_state << "%" << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(5'000));
    }
}

void Brake::handleMessage(const Message& msg_placeholder) {
    while(_running) {
        Message received_msg;
        received_msg.resize(sizeof(BrakeCommandPacket));

        if (_communicator->receive(&received_msg)) {
            if (received_msg.size() == sizeof(BrakeCommandPacket)) {
                auto* packet = reinterpret_cast<BrakeCommandPacket*>(received_msg.data());
                if (packet->target_id == _id) {
                    std::cout << "[" << _id << "] Brake: Novo alvo recebido: " << packet->target_percentage << "%" << std::endl;
                    setTarget(packet->target_percentage);
                }
            }
        }
    }
}
