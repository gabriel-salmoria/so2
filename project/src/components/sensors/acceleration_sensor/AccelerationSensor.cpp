#include "AccelerationSensor.hpp"
#include "api/packets.hpp"

#include <iostream>
#include <random>
#include <chrono>

AccelerationSensor::AccelerationSensor(int id, Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(id, comm, 0.1f), _running(false) {} // Taxa de amostragem de 1 Hz

AccelerationSensor::~AccelerationSensor() {
    if (_running) shutdown();
}

void AccelerationSensor::initialize() {
    _running = true;
    calibrate();
    _process_thread = std::thread(&AccelerationSensor::process, this);
}

void AccelerationSensor::shutdown() {
    _running = false;
    if (_process_thread.joinable()) _process_thread.join();
}

void AccelerationSensor::process() {
    std::this_thread::sleep_for(std::chrono::seconds(1));
    while (_running) {
        float new_Acceleration = read();
        long long timestamp = now_ms();

        std::cout << "[" << _id << "] AccelerationSensor leu: " << new_Acceleration << " km/h."
        " Timestamp: " << timestamp << std::endl;

        AccelerationDataPacket packet;
        packet.sensor_id = _id;
        packet.Acceleration_ms2 = new_Acceleration;
        packet.timestamp = timestamp;

        Message msg(&packet, sizeof(packet));
        _communicator->send(&msg);

        // Dorme pelo intervalo definido pelo sampling_rate
        long sleep_duration_ms = static_cast<long>(1000.0f / sampling_rate);
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_duration_ms));
    }
}

void AccelerationSensor::handleMessage(const Message& msg) {
    // Sensores geralmente não processam mensagens recebidas
}

float AccelerationSensor::read() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_real_distribution<> distrib(0, 10.0);
    last_reading = distrib(gen);
    return last_reading;
}

bool AccelerationSensor::calibrate() {
    std::cout << "[" << _id << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}
