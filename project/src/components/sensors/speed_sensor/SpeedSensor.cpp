#include "SpeedSensor.hpp"
#include <iostream>
#include <random>
#include <chrono>

SpeedSensor::SpeedSensor(Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(comm, 0.1f), _running(false) {

        _publisher = std::make_unique<DataEndpoint<float>>(
        _communicator, 
        SPEED_INFO, 
        SPEED_INTEREST 
    );
    } 

SpeedSensor::~SpeedSensor() {
    if (_running) shutdown();
}

void SpeedSensor::initialize() {
    _running = true;
    calibrate();
    _publisher->start(DataEndpointRole::Producer);
    _process_thread = std::thread(&SpeedSensor::process, this);

}

void SpeedSensor::shutdown() {
    _running = false;
    _publisher->stop();
    if (_process_thread.joinable()) _process_thread.join();
}

// NOT BEING USED ANYMORE.
void SpeedSensor::process() {

}


void SpeedSensor::handleMessage(const Message& msg) {
    // Sensores geralmente não processam mensagens recebidas
}


float SpeedSensor::read() {
    for (int i = 50; i < 101; i++) {
        last_reading += i + 0.2f;}
        std::cout << "[" << _port << "] DEBUG ======= SENSOR DE VELOCIDADE leitura simulada: " << last_reading << " km/h." << std::endl;
    return last_reading;
}

bool SpeedSensor::calibrate() {
    std::cout << "[" << _port << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}
