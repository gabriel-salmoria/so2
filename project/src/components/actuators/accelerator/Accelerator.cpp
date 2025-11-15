#include "Accelerator.hpp"
#include "components/actuator.hpp"

#include <iostream>
#include <chrono>

Accelerator::Accelerator(Communicator<RT_CSVP>* comm)
    : Actuator<RT_CSVP>(comm, 0.0f, 100.0f), _running(false) {
    
    _subscriber = std::make_unique<DataEndpoint<float>>(
        _communicator,
        ACCELERATION_INFO
    );
}

Accelerator::~Accelerator() {
    if (_running) shutdown();
}

void Accelerator::initialize() {
    _running = true;

    _subscriber->start(DataEndpointRole::Consumer);

    _process_thread = std::thread(&Accelerator::process, this);
    
    _data_processing_thread = std::thread(&Accelerator::data_processing_loop, this);
}

void Accelerator::shutdown() {
    _running = false;
    
    if (_subscriber) {
        _subscriber->stop();
    }

    if (_process_thread.joinable()) _process_thread.join();
    if (_data_processing_thread.joinable()) _data_processing_thread.join();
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


void Accelerator::data_processing_loop() {
    while(_running) {

        ReceivedData<float> data = _subscriber->get_data();

        if (!_running) break;


        std::cout << "[" << _port << "] Acelerador: Novo alvo recebido: " << data.value << "%"
        << " Timestamp: " << data.timestamp_us << std::endl;

        setTarget(data.value);
    }
}