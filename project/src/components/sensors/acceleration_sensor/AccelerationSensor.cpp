#include "AccelerationSensor.hpp"

#include <iostream>
#include <chrono>
#include <random>

AccelerationSensor::AccelerationSensor(Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(comm, 0.1f), _running(false) {
    
    _publisher = std::make_unique<DataEndpoint<float>>(
        _communicator,
        ACCELERATION_INFO
    );
}

AccelerationSensor::~AccelerationSensor() {
    if (_running) shutdown();
}

void AccelerationSensor::initialize() {
    _running = true;
    calibrate();
    
    // Inicia o DataEndpoint em modo Produtor
    _publisher->start(DataEndpointRole::Producer);
    
    _process_thread = std::thread(&AccelerationSensor::process, this);
}

void AccelerationSensor::shutdown() {
    _running = false;

    // Sinaliza para o publisher parar
    if (_publisher) {
        _publisher->stop();
    }
    
    if (_process_thread.joinable()) _process_thread.join();
}

void AccelerationSensor::process() {
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    while (_running) {
        float new_Acceleration = read();
        
        long long timestamp = now_us();
        std::cout << "[" << _port << "] AccelerationSensor leu: " << new_Acceleration << " km/h."
        " Timestamp: " << timestamp << std::endl;

        _publisher->publish_direct(new_Acceleration, false);

        long sleep_duration_ms = static_cast<long>(500.0);
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_duration_ms));
    }
}


float AccelerationSensor::read() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> distrib(0, 10.0);
    last_reading = distrib(gen);
    return last_reading;
}

bool AccelerationSensor::calibrate() {
    std::cout << "[" << _port << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}