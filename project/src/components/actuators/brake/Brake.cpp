#include "Brake.hpp"
#include "helpers/packets.hpp"

#include <iostream>
#include <chrono>

Brake::Brake(Communicator<RT_CSVP>* comm)
    : Actuator<RT_CSVP>(comm, 0.0f, 100.0f), _running(false) {} // Limites de 0 a 100%

Brake::~Brake() {
    if (_running) shutdown();
}

void Brake::initialize() {
    _running = true;
    this->_communicator->subscribe(COMMAND_SUBSCRIBE, SPEED_INFO);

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

        std::cout << "[" << _port << "] Brake: Estado Atual=" << current_state
                  << "%, Alvo=" << target_state << "%" << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(3'000));
    }
}

void Brake::handleMessage(const Message& msg_placeholder) {
    while(_running) {
        Message received_msg;
        received_msg.resize(sizeof(BrakeCommandPacket));

        // If no message was returned, skip to next iteration.
        if (!this->_communicator->receive(&received_msg)){
            continue;
        };

        long long timestamp = now_us();

        auto* packet = reinterpret_cast<BrakeCommandPacket*>(received_msg.data());
        std::cout << "[" << _port << "] Brake: Novo alvo recebido: " << packet->target_percentage << "%"
        " Timestamp: " << timestamp << std::endl;

        setTarget(packet->target_percentage);
    }
}
