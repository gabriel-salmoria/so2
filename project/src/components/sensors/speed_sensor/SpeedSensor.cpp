#include "SpeedSensor.hpp"
#include <iostream>
#include <chrono>

SpeedSensor::SpeedSensor(Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(comm, 0.1f), _running(false), _gen(std::random_device{}()), _distrib(50.0, 100.0){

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

void SpeedSensor::process() {
    
    std::this_thread::sleep_for(std::chrono::milliseconds(500)); // Espera inicial

    // Define o período desejado (1ms, para bater com a "deadline" do DataEndpoint)
    const auto period = std::chrono::milliseconds(1);
    
    // Pega o tempo atual como ponto de partida
    auto next_wakeup = std::chrono::steady_clock::now();

    while (_running)
    {
        // 1. Calcula o próximo ponto exato de ativação
        next_wakeup += period;

        // 2. Lê e publica o novo valor
        float new_speed = read();
        _publisher->publish(new_speed);
        
        // 3. Dorme ATÉ o próximo ponto de ativação para não atualizar o dado freneticamente
        std::this_thread::sleep_until(next_wakeup);
    }
}


void SpeedSensor::handleMessage(const Message& msg) {
    // Sensores geralmente não processam mensagens recebidas
}


float SpeedSensor::read() {

    last_reading = _distrib(_gen);
    return last_reading;
}

bool SpeedSensor::calibrate() {
    std::cout << "[" << _port << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}
