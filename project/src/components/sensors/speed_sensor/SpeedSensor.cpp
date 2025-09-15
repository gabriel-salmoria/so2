#include "SpeedSensor.hpp"
#include "api/packets.hpp"
#include <iostream>
#include <random>
#include <chrono>

SpeedSensor::SpeedSensor(int id, Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(id, comm, 0.1f), _running(false) {} // Taxa de amostragem de 1 Hz

SpeedSensor::~SpeedSensor() {
    if (_running) shutdown();
}

void SpeedSensor::initialize() {
    _running = true;
    calibrate();
    _process_thread = std::thread(&SpeedSensor::process, this);
}

void SpeedSensor::shutdown() {
    _running = false;
    if (_process_thread.joinable()) _process_thread.join();
}

void SpeedSensor::process() {
    std::this_thread::sleep_for(std::chrono::seconds(1));
    while (_running) {
        float new_speed = read();
        long long timestamp = now_ms();
        std::cout << "[" << _id << "] SpeedSensor leu: " << new_speed << " km/h."
        << " Timestamp: " << timestamp << std::endl;

        SpeedDataPacket packet;
        packet.sensor_id = _id;
        packet.speed_kmh = new_speed;
        packet.timestamp = timestamp;

        Message msg(&packet, sizeof(packet));
        _communicator->send(&msg);

        // Dorme pelo intervalo definido pelo sampling_rate
        long sleep_duration_ms = static_cast<long>(1000.0f / sampling_rate);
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
    std::cout << "[" << _id << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}
