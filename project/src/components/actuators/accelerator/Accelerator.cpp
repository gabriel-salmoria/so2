#include "Accelerator.hpp"
#include "components/actuator.hpp"
#include "api/rt_csvp.hpp"
#include "helpers/packets.hpp"
#include "helpers/traits.hpp"

#include <iostream>
#include <chrono>

Accelerator::Accelerator(Communicator<RT_CSVP>* comm)
    : Actuator<RT_CSVP>(comm, 0.0f, 100.0f), _running(false) {
        _subscriber = std::make_unique<DataEndpoint<float>>(
            _communicator,
            ACCELERATION_INFO
        );
    
    } // Limites de 0 a 100%

Accelerator::~Accelerator() {
    if (_running) shutdown();
}

void Accelerator::initialize() {
    _running = true;

    _subscriber->start(DataEndpointRole::Consumer);
    _process_thread = std::thread(&Accelerator::process, this);
    _receiver_thread = std::thread(&Accelerator::handleMessage, this, Message()); // Inicia a thread de recebimento
}

void Accelerator::shutdown() {
    _running = false;
    if (_process_thread.joinable()) _process_thread.join();
    if (_receiver_thread.joinable()) _receiver_thread.join();
}

void Accelerator::process() {
    while (_running) {
        // Simula o atuador ajustando seu estado para o alvo
        if (current_state < target_state) current_state += 0.5f;
        if (current_state > target_state) current_state -= 0.5f;

        std::cout << "[" << _port << "] Acelerador: Estado Atual=" << current_state
                  << "%, Alvo=" << target_state << "%" << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(3'000));
    }
}

void Accelerator::handleMessage(const Message& msg) {
    while(_running) {

        Message my_msg;
        my_msg.resize(sizeof(MessagePacket));
        // If no message was returned, skip to next iteration.
        if (!this->_communicator->receive(&my_msg)){
            continue;
        };

        long long timestamp = now_us();

        auto packet = reinterpret_cast<MessagePacket*>(my_msg.data());
        std::cout << "[" << _port << "] Acelerador: Novo alvo recebido: " << packet->data.f << "%"
        << " Timestamp: " << timestamp << std::endl;

        this->target_state = packet->data.f;
    }
}
