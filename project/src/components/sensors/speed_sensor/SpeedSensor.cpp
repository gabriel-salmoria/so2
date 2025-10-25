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
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    while (_running) {
        float new_speed = read();
        long long timestamp = now_us();
        std::cout << "[" << _port << "] SpeedSensor leu: " << new_speed << " km/h."
        << " Timestamp: " << timestamp << std::endl;
        
        _publisher->publish(new_speed);
        

        // Dorme pelo intervalo definido pelo sampling_rate
        long sleep_duration_ms = static_cast<long>(500.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_duration_ms));
    }
}


void SpeedSensor::handleMessage(const Message& msg) {
    // Sensores geralmente não processam mensagens recebidas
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
