#include "AccelerationSensor.hpp"
#include "helpers/packets.hpp"

#include <iostream>
#include <chrono>
#include <random>

AccelerationSensor::AccelerationSensor(Communicator<RT_CSVP>* comm)
    : Sensor<RT_CSVP>(comm, 0.1f), _running(false) {} // Taxa de amostragem de 1 Hz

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
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    while (_running) {
        float new_Acceleration = read();
        long long timestamp = now_us();

        std::cout << "[" << _port << "] AccelerationSensor leu: " << new_Acceleration << " km/h."
        " Timestamp: " << timestamp << std::endl;


        MessagePacket packet;
        for (int i = 0; i < 6; i++) {
            packet.sender_mac[i] = 0;
            packet.receiver_mac[i] = 0;
        }

        packet.sender_port = _port;
        packet.receiver_port = 0;

        packet.data_type = ACCELERATION_INFO;
        packet.data.f = new_Acceleration;



        _communicator->send(&packet, sizeof(packet));

        // Dorme pelo intervalo definido pelo sampling_rate
        long sleep_duration_ms = static_cast<long>(500.0);
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_duration_ms));
    }
}

void AccelerationSensor::handleMessage(const MessagePacket& msg) {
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
    std::cout << "[" << _port << "] Sensor de Velocidade calibrado." << std::endl;
    return true;
}
