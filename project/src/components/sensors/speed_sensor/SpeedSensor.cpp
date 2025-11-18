#include "SpeedSensor.hpp"
#include <iostream>
#include <chrono>
#include <random>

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


void SpeedSensor::process() {
    while (_running) {
        float current_value = read();

        _publisher->publish(current_value);


        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}


float SpeedSensor::read() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> distrib(50.0, 100.0);
    last_reading = distrib(gen);
    return last_reading;
}

bool SpeedSensor::calibrate() {
    std::cout << "[" << _port << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}